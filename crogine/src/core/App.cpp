/*-----------------------------------------------------------------------

Matt Marchant 2017 - 2026
http://trederia.blogspot.com

crogine - Zlib license.

This software is provided 'as-is', without any express or
implied warranty.In no event will the authors be held
liable for any damages arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute
it freely, subject to the following restrictions :

1. The origin of this software must not be misrepresented;
you must not claim that you wrote the original software.
If you use this software in a product, an acknowledgment
in the product documentation would be appreciated but
is not required.

2. Altered source versions must be plainly marked as such,
and must not be misrepresented as being the original software.

3. This notice may not be removed or altered from any
source distribution.

-----------------------------------------------------------------------*/

#ifndef __APPLE__
#include <crogine/detail/StackDump.hpp>
#include <signal.h>
static void winAbort(int)
{
    cro::StackDump::dump(cro::StackDump::ABRT);
}

static void winSeg(int)
{
    cro::StackDump::dump(cro::StackDump::SEG);
}

static void winIll(int)
{
    cro::StackDump::dump(cro::StackDump::ILL);
}

static void winFPE(int)
{
    cro::StackDump::dump(cro::StackDump::FPE);
}

#endif

#include <crogine/core/App.hpp>
#include <crogine/core/Log.hpp>
#include <crogine/core/Window.hpp>
#include <crogine/core/Console.hpp>
#include <crogine/core/ConfigFile.hpp>
#include <crogine/core/SysTime.hpp>
#include <crogine/core/HiResTimer.hpp>
#include <crogine/detail/Assert.hpp>
#include <crogine/detail/IOStream.hpp>
#include <crogine/detail/PoolLog.hpp>
#include <crogine/audio/AudioMixer.hpp>
#include <crogine/gui/Gui.hpp>
#include <crogine/util/String.hpp>

#include <SDL3/SDL.h>
#include <SDL3/SDL_joystick.h>
#include <SDL3/SDL_filesystem.h>

#include <future>

#include "../detail/GLCheck.hpp"
#include "../detail/SDLImageRead.hpp"
#include "../detail/fa-regular-400.hpp" //icon font for ImGui
#include "../detail/IconsFontAwesome6.h"
#include "../detail/physfs/physfs.h"
#include "../imgui/imgui_impl_opengl3.h"
#include "../imgui/imgui_impl_sdl.h"

//this is only implemented with visual studio
//on windows - update the CMake file if this is
//needed on other platforms...
#if defined CLIP_SCREENSHOT
#include "../detail/clipboard/clip.h"
#endif

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../detail/stb_image_write.h"


#include "../audio/AudioRenderer.hpp"

#include <algorithm>
#include <iomanip>
#include <sstream>

#ifdef CRO_DEBUG_
//#define DEBUG_NO_CONTROLLER
#endif // CRO_DEBUG_

//#define DEBUG_NO_CONTROLLER

using namespace cro;

cro::App* App::m_instance = nullptr;

namespace
{    
    //storing the dt as float is far more
    //accurate than converting to a Time and
    //back as the underlying SDL timer only
    //supports milliseconds
    constexpr float FrameTime = 1.f / 60.f;
    float timeSinceLastUpdate = 0.f;

#include "../detail/DefaultIcon.inl"

    const std::filesystem::path cfgName("cfg.cfg");

    void setImguiStyle(ImGuiStyle* dst)
    {
        ImGuiStyle& st = dst ? *dst : ImGui::GetStyle();
        st.FrameBorderSize = 1.0f;
        st.FramePadding = ImVec2(4.0f, 4.0f);
        st.ItemSpacing = ImVec2(8.0f, 4.0f);
        st.WindowBorderSize = 1.0f;
        st.TabBorderSize = 1.0f;
        st.WindowRounding = 1.0f;
        st.ChildRounding = 1.0f;
        st.FrameRounding = 1.0f;
        st.ScrollbarRounding = 1.0f;
        st.GrabRounding = 1.0f;
        st.TabRounding = 1.0f;

        // Setup style
        ImVec4* colors = st.Colors;
        colors[ImGuiCol_Text] = ImVec4(0.90f, 0.90f, 1.00f, 0.95f);
        colors[ImGuiCol_TextDisabled] = ImVec4(0.40f, 0.40f, 0.50f, 1.00f);
        colors[ImGuiCol_WindowBg] = ImVec4(0.13f, 0.12f, 0.22f, 0.78f);
        colors[ImGuiCol_ChildBg] = ImVec4(0.95f, 0.95f, 1.00f, 0.00f);
        colors[ImGuiCol_PopupBg] = ImVec4(0.05f, 0.05f, 0.10f, 0.94f);
        colors[ImGuiCol_Border] = ImVec4(0.50f, 0.50f, 0.59f, 0.46f);
        colors[ImGuiCol_BorderShadow] = ImVec4(0.00f, 0.00f, 0.00f, 0.10f);
        colors[ImGuiCol_FrameBg] = ImVec4(0.00f, 0.00f, 0.00f, 0.25f);
        colors[ImGuiCol_FrameBgHovered] = ImVec4(0.22f, 0.22f, 0.26f, 0.40f);
        colors[ImGuiCol_FrameBgActive] = ImVec4(0.16f, 0.16f, 0.19f, 0.53f);
        colors[ImGuiCol_TitleBg] = ImVec4(0.00f, 0.00f, 0.04f, 1.00f);
        colors[ImGuiCol_TitleBgActive] = ImVec4(0.00f, 0.00f, 0.05f, 1.00f);
        colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.00f, 0.00f, 0.02f, 0.51f);
        colors[ImGuiCol_MenuBarBg] = ImVec4(0.12f, 0.12f, 0.14f, 1.00f);
        colors[ImGuiCol_ScrollbarBg] = ImVec4(0.02f, 0.02f, 0.03f, 0.53f);
        colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.31f, 0.31f, 0.33f, 1.00f);
        colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.41f, 0.41f, 0.43f, 1.00f);
        colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.48f, 0.48f, 0.50f, 1.00f);
        colors[ImGuiCol_CheckMark] = ImVec4(0.79f, 0.79f, 0.79f, 1.00f);
        colors[ImGuiCol_SliderGrab] = ImVec4(0.48f, 0.47f, 0.47f, 0.91f);
        colors[ImGuiCol_SliderGrabActive] = ImVec4(0.56f, 0.55f, 0.55f, 0.62f);
        colors[ImGuiCol_Button] = ImVec4(0.42f, 0.42f, 0.50f, 0.63f);
        colors[ImGuiCol_ButtonHovered] = ImVec4(0.60f, 0.60f, 0.68f, 0.63f);
        colors[ImGuiCol_ButtonActive] = ImVec4(0.20f, 0.20f, 0.26f, 0.63f);
        colors[ImGuiCol_Header] = ImVec4(0.54f, 0.54f, 0.68f, 0.58f);
        colors[ImGuiCol_HeaderHovered] = ImVec4(0.64f, 0.65f, 0.70f, 0.80f);
        colors[ImGuiCol_HeaderActive] = ImVec4(0.25f, 0.25f, 0.28f, 0.80f);
        colors[ImGuiCol_Separator] = ImVec4(0.58f, 0.58f, 0.62f, 0.50f);
        colors[ImGuiCol_SeparatorHovered] = ImVec4(0.81f, 0.81f, 0.81f, 0.64f);
        colors[ImGuiCol_SeparatorActive] = ImVec4(0.81f, 0.81f, 0.81f, 0.64f);
        colors[ImGuiCol_ResizeGrip] = ImVec4(0.87f, 0.87f, 0.87f, 0.53f);
        colors[ImGuiCol_ResizeGripHovered] = ImVec4(0.87f, 0.87f, 0.87f, 0.74f);
        colors[ImGuiCol_ResizeGripActive] = ImVec4(0.87f, 0.87f, 0.87f, 0.74f);
        colors[ImGuiCol_Tab] = ImVec4(0.01f, 0.01f, 0.03f, 0.86f);
        colors[ImGuiCol_TabHovered] = ImVec4(0.29f, 0.29f, 0.33f, 1.00f);
        colors[ImGuiCol_TabActive] = ImVec4(0.31f, 0.31f, 0.35f, 1.00f);
        colors[ImGuiCol_TabUnfocused] = ImVec4(0.02f, 0.02f, 0.04f, 1.00f);
        colors[ImGuiCol_TabUnfocusedActive] = ImVec4(0.19f, 0.19f, 0.21f, 1.00f);
        //colors[ImGuiCol_DockingPreview] = ImVec4(0.38f, 0.48f, 0.60f, 1.00f);
        //colors[ImGuiCol_DockingEmptyBg] = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
        colors[ImGuiCol_PlotLines] = ImVec4(0.61f, 0.61f, 0.61f, 1.00f);
        colors[ImGuiCol_PlotLinesHovered] = ImVec4(0.68f, 0.68f, 0.68f, 1.00f);
        colors[ImGuiCol_PlotHistogram] = ImVec4(0.90f, 0.77f, 0.33f, 1.00f);
        colors[ImGuiCol_PlotHistogramHovered] = ImVec4(0.87f, 0.55f, 0.08f, 1.00f);
        colors[ImGuiCol_TextSelectedBg] = ImVec4(0.47f, 0.60f, 0.76f, 0.47f);
        colors[ImGuiCol_DragDropTarget] = ImVec4(0.58f, 0.58f, 0.58f, 0.90f);
        colors[ImGuiCol_NavHighlight] = ImVec4(0.60f, 0.60f, 0.60f, 1.00f);
        colors[ImGuiCol_NavWindowingHighlight] = ImVec4(1.00f, 1.00f, 1.00f, 0.70f);
        colors[ImGuiCol_NavWindowingDimBg] = ImVec4(0.20f, 0.20f, 0.24f, 0.20f);
        colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.20f, 0.20f, 0.24f, 0.35f);
    }

#ifndef GL41
    void APIENTRY glDebugPrint(GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei length, const GLchar* msg, const void*)
    {
        std::stringstream ss;
        switch (source)
        {
        default:
            ss << "OpenGL: ";
            break;
        case GL_DEBUG_SOURCE_SHADER_COMPILER:
            ss << "Shader compiler: ";
            break;
        }

        switch (type)
        {
        default: break;
        case GL_DEBUG_TYPE_ERROR:
            ss << "Error - ";
            break;
        case GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR:
            ss << "Deprecated behaviour - ";
            break;
        case GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR:
            ss << "Undefined behaviour - ";
            break;
        case GL_DEBUG_TYPE_PERFORMANCE:
            ss << "Performance warning - ";
            break;
        }

        ss << msg;

        switch (severity)
        {
        default:
        case GL_DEBUG_SEVERITY_NOTIFICATION:
            //LogI << ss.str() << std::endl;
            break;
        case GL_DEBUG_SEVERITY_LOW:
            LogI << ss.str() << std::endl;
            break;
        case GL_DEBUG_SEVERITY_MEDIUM:
            LogW << ss.str() << std::endl;
            break;
        case GL_DEBUG_SEVERITY_HIGH:
            LogW << ss.str() << std::endl; //this should be an error but it causes confusion printing the file/line
            break;
        }
    }
#endif
}


App::App(std::uint32_t styleFlags)
    : m_windowStyleFlags(styleFlags),
    m_frameClock        (nullptr),
    m_running           (false),
    m_drawDebugWindows  (true),
    m_orgString         ("Trederia"),
    m_appString         ("CrogineApp")
{
    CRO_ASSERT(m_instance == nullptr, "App instance already exists!");

    //TODO this expects argv[0] - is this a problem?
    if (PHYSFS_init(nullptr) == 0)
    {
        LogE << "Failed to init PHYSFS, reason: " << PHYSFS_getErrorByCode(PHYSFS_getLastErrorCode()) << std::endl;
    }
    else
    {
        PHYSFS_permitSymbolicLinks(1);
    }

#ifndef CRO_DEBUG_
#ifndef __APPLE__ //mac actually gives a decent stack dump
    //register custom abort which prints the call stack
    signal(SIGABRT, &winAbort);
    signal(SIGSEGV, &winSeg);
    signal(SIGILL, &winIll);
    signal(SIGFPE, &winFPE);
#endif
#endif

#ifdef DEBUG_NO_CONTROLLER
    //urg sometimes some USB driver or something crashes and causes SDL_Init to hang
    //until the PC is restarted - this hacks around it while debugging (but disables controllers)
    //LogW << "Controller input is disabled" << std::endl;
#define INIT_FLAGS SDL_INIT_EVERYTHING & ~(SDL_INIT_HAPTIC | SDL_INIT_GAMEPAD | SDL_INIT_JOYSTICK)
#else
#define INIT_FLAGS SDL_INIT_AUDIO | SDL_INIT_VIDEO | SDL_INIT_JOYSTICK | SDL_INIT_HAPTIC | SDL_INIT_GAMEPAD | SDL_INIT_EVENTS |SDL_INIT_SENSOR
#endif

    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS5, "1");
    SDL_SetHint(SDL_HINT_ENABLE_SCREEN_KEYBOARD, "0"); //prevent showing keyboard on Steam Deck when ImGui invoked - we do this manually
#ifdef _WIN32
    //SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
#endif
    if (!SDL_Init(INIT_FLAGS))
    {
        const std::string err = std::string("SDL:") + SDL_GetError();
        Logger::log("Failed init: " + err, Logger::Type::Error, cro::Logger::Output::All);
    }
    else
    {
        m_instance = this;

        //this didn't do what I thought it did as Deck uses Steam Input, always
        //plus SDL3 ought to cover this now anyway (including Steam Controller)
        //maps the steam deck rear buttons to the controller paddles
        //auto mapResult = SDL_AddGamepadMapping("03000000de2800000512000011010000,Steam Deck,platform:Linux,crc:17f6,a:b3,b:b4,x:b5,y:b6,back:b11,guide:b13,start:b12,leftstick:b14,rightstick:b15,leftshoulder:b7,rightshoulder:b8,dpup:b16,dpdown:b17,dpleft:b18,dpright:b19,misc1:b2,paddle1:b21,paddle2:b20,paddle3:b23,paddle4:b22,leftx:a0,lefty:a1,rightx:a2,righty:a3,lefttrigger:a9,righttrigger:a8");
        //auto mapResult = SDL_AddGamepadMapping("03000000de2800000512000011010000,Steam Deck,a:b3,b:b4,back:b11,dpdown:b17,dpleft:b18,dpright:b19,dpup:b16,guide:b13,leftshoulder:b7,leftstick:b14,lefttrigger:a9,leftx:a0,lefty:a1,misc1:b2,paddle1:b21,paddle2:b20,paddle3:b23,paddle4:b22,rightshoulder:b8,rightstick:b15,righttrigger:a8,rightx:a2,righty:a3,start:b12,x:b5,y:b6,platform:Linux");
        //auto mapResult = SDL_AddGamepadMapping("03000000de2800000512000010010000,Steam Deck,a:b3,b:b4,back:b11,dpdown:b17,dpleft:b18,dpright:b19,dpup:b16,guide:b13,leftshoulder:b7,leftstick:b14,lefttrigger:a9,leftx:a0,lefty:a1,rightshoulder:b8,rightstick:b15,righttrigger:a8,rightx:a2,righty:a3,start:b12,x:b5,y:b6,platform:Linux");
        //if (mapResult == -1)
        //{
        //    LogE << "SDL: Controller mapping failed - " << SDL_GetError() << std::endl;
        //}


        char* pp = SDL_GetPrefPath(m_orgString.c_str(), m_appString.c_str());
        m_prefPath = pp;
        SDL_free(pp);

        //urrrrrggh
        auto temp = m_prefPath / "imgui.ini";
        m_imguiIni = U8PATH_CAST(temp);
        //std::replace(m_prefPath.begin(), m_prefPath.end(), '\\', '/');

        if (!AudioRenderer::init())
        {
            Logger::log("Failed to initialise audio renderer", Logger::Type::Error);
        }

#ifdef WIN32
#ifdef CRO_DEBUG_
        //places the console window in the top right so it's a bit more visible when debugging
        HWND consoleWindow = GetConsoleWindow();
        SetWindowPos(consoleWindow, 0, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOZORDER);

        //https://stackoverflow.com/a/45622802
        //enables utf8 encoded strings in the console
        SetConsoleOutputCP(CP_UTF8);

        ////enable buffering to prevent VS from chopping up UTF-8 byte sequences
        //setvbuf(stdout, nullptr, _IOFBF, 1000);
#endif
#endif
    }
}

App::~App()
{
    AudioRenderer::shutdown();
    
    for (const auto [_, info] : m_gamepads)
    {
        SDL_CloseGamepad(info.gamepad);
    }
    
    //SDL cleanup
    SDL_Quit();
}

//public
void App::run(bool resetSettings)
{
    LogI << "Using SDL " << SDL_MAJOR_VERSION << "." << SDL_MINOR_VERSION << "." << SDL_MICRO_VERSION << std::endl;

    //hmm we have to *copy* this ?? (it also has to live as long as the app runs)
    std::vector<std::uint8_t> fontBuff(std::begin(FA_Regular400), std::end(FA_Regular400));

    auto settings = resetSettings ? WindowSettings() : loadSettings();
    glm::uvec2 size = settings.fullscreen ? glm::uvec2(settings.windowedSize) : glm::uvec2(settings.width, settings.height);

    if (m_window.create(size.x, size.y, "crogine game", m_windowStyleFlags))
    {
        //load opengl - TODO choose which loader to use based on
        //current platform, ie mobile or desktop
#ifdef PLATFORM_MOBILE
        if (!gladLoadGLES2Loader(SDL_GL_GetProcAddress))
#else
        if (!gladLoadGLLoader((GLADloadproc)SDL_GL_GetProcAddress))
#endif //PLATFORM_MOBILE
        {
            Logger::log("Failed loading OpenGL", Logger::Type::Error, Logger::Output::All);
            return;
        }

        m_window.setMultisamplingEnabled(glIsEnabled(GL_MULTISAMPLE));

        ImGui::CreateContext();
        ImGui::GetIO().IniFilename = m_imguiIni.c_str();
        setImguiStyle(&ImGui::GetStyle());
        //ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad | ImGuiConfigFlags_NavEnableKeyboard;
        ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;

        ImGui_ImplSDL3_InitForOpenGL(m_window.m_window, m_window.m_mainContext);
#ifdef PLATFORM_DESKTOP
#ifdef GL41
        ImGui_ImplOpenGL3_Init("#version 410 core");
#else
        ImGui_ImplOpenGL3_Init("#version 460 core");

#ifdef CRO_DEBUG_
        glDebugMessageCallback(glDebugPrint, nullptr);
        glEnable(GL_DEBUG_OUTPUT);
        glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
#endif
#endif
#else
        //load ES2 shaders on mobile
        ImGui_ImplOpenGL3_Init();
#endif


        ImFontConfig config;
        config.MergeMode = true;
        config.FontDataOwnedByAtlas = false; //held in vector above
        config.Flags &= ~ImFontFlags_ImplicitRefSize;
        config.FontLoaderFlags |= (1 << 8) | (1 << 9); //enables colour rendering /*ImGuiFreeTypeBuilderFlags_LoadColor | ImGuiFreeTypeBuilderFlags_LoadBitmap*/
        
        const ImWchar exclude[] = { cro::CodePointRange::EmojiLower[0], cro::CodePointRange::EmojiLower[1],
            cro::CodePointRange::EmojiMid[0], cro::CodePointRange::EmojiMid[1],
            cro::CodePointRange::EmojiUpper[0], cro::CodePointRange::EmojiUpper[1], 0};
        config.GlyphExcludeRanges = exclude;

        ImGui::GetIO().Fonts->AddFontDefault();
        ImGui::GetIO().Fonts->AddFontFromMemoryTTF(fontBuff.data(), static_cast<std::int32_t>(fontBuff.size()), 0.f, &config);

        m_window.setIcon(defaultIcon);
        m_window.setWindowedSize(settings.windowedSize);
        m_window.setExclusiveFullscreen(settings.exclusive);
        m_window.setFullscreen(settings.fullscreen);
        m_window.setVsyncEnabled(settings.vsync);
        m_window.setBorderVisible(settings.border);
        m_window.setMultisamplingEnabled(settings.useMultisampling);
        Console::init();

        //add any 'built in' convars
        Console::addConvar("drawDebugWindows",
            "true",
            "If true then any GuiClient windows registered with the isDebug flag will be drawn to the UI. Set with r_drawDebugWindows");

        m_drawDebugWindows = Console::getConvarValue<bool>("drawDebugWindows");

        //set the drawDebugWindows flag
        Console::addCommand("r_drawDebugWindows",
            [&](const std::string& param)
            {
                if (param == "0")
                {
                    Console::setConvarValue("drawDebugWindows", false);
                    Console::print("r_drawDebugWindows set to FALSE");
                    m_drawDebugWindows = false;
                }
                else if (param == "1")
                {
                    Console::setConvarValue("drawDebugWindows", true);
                    Console::print("r_drawDebugWindows set to TRUE");
                    m_drawDebugWindows = true;
                }
                else
                {
                    Console::print("Usage: r_drawDebugWindows <0|1>");
                }
            }, nullptr);

        Console::addCommand("list_audio_devices",
            [](const std::string&)
            {
                std::int32_t deviceCount = 0;
                auto* deviceIDs = SDL_GetAudioPlaybackDevices(&deviceCount);
                if (deviceCount)
                {
                    Console::print("Available Playback Devices:");
                    for (auto i = 0; i < deviceCount; ++i)
                    {
                        auto str = SDL_GetAudioDeviceName(deviceIDs[i]);
                        Console::print(str);
                    }
                }
                else
                {
                    Console::print("No Playback Devices Found");
                }

                deviceIDs = SDL_GetAudioRecordingDevices(&deviceCount);
                if (deviceCount)
                {
                    Console::print(" ");
                    Console::print("Available Recording Devices:");
                    for (auto i = 0; i < deviceCount; ++i)
                    {
                        auto str = SDL_GetAudioDeviceName(deviceIDs[i]);
                        Console::print(str);
                    }
                }
                else
                {
                    Console::print("No Recording Devices Found");
                }
            }, nullptr);

        Console::addCommand("set_window_size", [&](const std::string& size)
            {
                const auto dims = cro::Util::String::tokenize(size, ' ');
                if (dims.size() != 2)
                {
                    Console::print("Usage: set_window_size <x y>");
                }

                glm::uvec2 newSize(0);
                try
                {
                    newSize.x = std::stoul(dims[0]);
                }
                catch (...) { Console::print(dims[0] + ": invalid X value"); }

                try
                {
                    newSize.y = std::stoul(dims[1]);
                }catch (...) { Console::print(dims[1] + ": invalid Y value"); }

                if (newSize.x && newSize.y)
                {
                    m_window.setSize(newSize);
                }
            }, nullptr);

        //this doesn't do the same thing as the actual working frame limiter
        //Console::addCommand("r_framelimit", [&](const std::string& limit)
        //    {
        //        try
        //        {
        //            const auto limitVal = std::max(0.f, std::stof(limit.c_str()));
        //            m_window.setFramerateLimit(limitVal);
        //            Console::print("Frame limit set to " + std::to_string(limitVal));
        //        }
        //        catch (...)
        //        {
        //            if (!limit.empty())
        //            {
        //                Console::print(limit + ": invalid value.");
        //            }
        //            Console::print("Usage: r_frameLimit <max_frames>. Note setting this to zero removes all limit.");
        //            Console::print("Limit is only approximate, and only applies when v-sync is disabled.");
        //        }
        //    }, nullptr);
    }
    else
    {
        FileSystem::showMessageBox("Failed Creating Window", "See output.log for error details.");
        Logger::log("Failed creating main window", Logger::Type::Error, Logger::Output::All);
        return;
    }


    HiResTimer frameClock;
    m_frameClock = &frameClock;
    m_running = initialise();

    //HiResTimer limiterClock;
    //constexpr float frameLimit = 1.f / 240.f;

    if (!m_running)
    {
        Logger::log("App initialise() returned false.", Logger::Type::Error, Logger::Output::All);
    }
    m_osk = std::make_unique<OSK>();

    static constexpr std::int32_t MaxFrames = 4; //for every fixed update render no more than these frames
    std::int32_t framesRendered = 0;
    std::int32_t framesRenderedPerSecond = 0;
    float timeSinceLastFrameCount = 0.f;
    static constexpr float frameCountTime = 1.f;

    static constexpr std::int32_t MaxUpdates = 20;

    HiResTimer updateClock; //measures how long an update step took
    HiResTimer renderClock; //measures how long it took to render a frame

    while (m_running)
    {
        const auto elapsed = frameClock.restart();
        timeSinceLastUpdate += elapsed;
        timeSinceLastFrameCount += elapsed;

        //counts the number of frames actually rendered in a second
        while (timeSinceLastFrameCount > frameCountTime)
        {
            const std::int32_t rendered = static_cast<std::int32_t>(static_cast<float>(framesRenderedPerSecond) / timeSinceLastFrameCount);

            Console::updateFrameCount(rendered);
            framesRenderedPerSecond -= rendered;
            timeSinceLastFrameCount -= frameCountTime;
        }

        //main update loop
        std::int32_t updates = 0;
        while (timeSinceLastUpdate > FrameTime)
        {
            timeSinceLastUpdate -= FrameTime;
            updateClock.restart();

            Console::newFrame();

            handleEvents();
            handleMessages();

            m_osk->update();

            simulate(FrameTime);
            doImGui();

            framesRendered = 0;

#ifndef CRO_DEBUG_
            if (updates++ > MaxUpdates)
            {
                Logger::log("Max updates reached with frame time " + std::to_string(timeSinceLastUpdate) + " remaining: aborting!", Logger::Type::Warning, Logger::Output::All);
                simulate(timeSinceLastUpdate);
                timeSinceLastUpdate = 0;
            }
#endif

            Console::updateAverageUpdateTime(updateClock.restart());
        }


        //rendering
        if (m_window.getVsyncEnabled()
            || framesRendered++ < /*MaxFrames*/Console::getMaxFrames())
        {
            renderClock.restart();
            preRender();

            m_window.clear();
            render();
            if (auto* dd = ImGui::GetDrawData(); dd != nullptr)
            {
                ImGui_ImplOpenGL3_RenderDrawData(dd);
            }
            m_osk->render();
            m_window.display();

            Console::updateAverageRenderTime(renderClock.restart());
            framesRenderedPerSecond++;
        }
    }

    saveSettings();

    m_osk.reset();
    Console::finalise();
    m_messageBus.disable(); //prevents spamming a load of quit messages
    finalise();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    m_window.close();

    Detail::PoolLog::dump();
}

void App::setClearColour(Colour colour)
{
    m_clearColour = colour;
    glCheck(glClearColor(colour.getRed(), colour.getGreen(), colour.getBlue(), colour.getAlpha()));
}

const Colour& App::getClearColour() const
{
    return m_clearColour;
}

void App::quit()
{
    //properly quit the application
    if (m_instance)
    {
        //cro::StackDump::dump(cro::StackDump::ABRT);
        m_instance->m_running = false;
    }
}

Window& App::getWindow()
{
    CRO_ASSERT(m_instance, "No valid app instance");
    return m_instance->m_window;
}

const std::filesystem::path& App::getPreferencePath()
{
    CRO_ASSERT(m_instance, "No valid app instance");
    return m_instance->m_prefPath;
}

void App::resetFrameTime()
{
    CRO_ASSERT(m_frameClock, "App not initialised");
    m_frameClock->restart();
    timeSinceLastUpdate = 0.f;
}

App& App::getInstance()
{
    CRO_ASSERT(m_instance, "");
    return *m_instance;
}

bool App::isValid()
{
    return m_instance != nullptr;
}

void App::saveScreenshot()
{
    //wait for any previous operation
    static std::future<void> writeResult;
    if (writeResult.valid())
    {
        writeResult.wait();
    }

    static constexpr std::uint32_t bpp = 3;

    //TODO this assumes we're calling this with the main buffer
    //active - if a texture buffer is currently active we should be
    //checking the size of that at the very least...
    auto size = m_window.getSize();
    static std::vector<GLubyte> buffer;
    buffer.resize(size.x * size.y * bpp);

    glCheck(glPixelStorei(GL_PACK_ALIGNMENT, 1));
    glCheck(glReadPixels(0, 0, size.x, size.y, GL_RGB, GL_UNSIGNED_BYTE, buffer.data()));

    postMessage<Message::SystemEvent>(Message::SystemMessage)->type = Message::SystemEvent::ScreenshotTaken;


    writeResult = std::async(std::launch::async, [size]()
    {
        //flip row order
        stbi_flip_vertically_on_write(1);

        auto d = SysTime::now();
        std::stringstream ss;
        ss << std::setw(2) << std::setfill('0') << d.year() << "/"
            << std::setw(2) << std::setfill('0') << d.months() << "/"
            << d.days();


        std::string filename = "screenshot_" + ss.str() + "_" + SysTime::timeString() + ".png";
        std::replace(filename.begin(), filename.end(), '/', '_');
        std::replace(filename.begin(), filename.end(), ':', '_');

        auto outPath = getPreferencePath() / "screenshots";
        //std::replace(outPath.begin(), outPath.end(), '\\', '/');

        if (!FileSystem::directoryExists(outPath))
        {
            FileSystem::createDirectory(outPath);
        }

        filename = U8PATH_CAST((outPath / filename));

        IOStream out;
        out.open(outPath / filename, "w");
        if (out)
        {
            stbi_write_png_to_func(image_write_func, out.filePtr(), size.x, size.y, bpp, buffer.data(), size.x * bpp);
            LogI << "Saved " << filename << std::endl;

#if defined CLIP_SCREENSHOT
            //apparently we *must* have an alpha channel when writing to clipboard (plus we need flipping...)
            //but hey we're in a separate thread here so we can afford the time it takes to do this.
            std::vector<uint8_t> flipBuffer;
            buffer.reserve(size.x * size.y * 4);

            auto y = static_cast<std::int32_t>(size.y - 1);
            for (; y >= 0; --y)
            {
                for (auto x = 0u; x < size.x; ++x)
                {
                    auto index = (y * (size.x * bpp)) + (x * bpp);
                    flipBuffer.push_back(buffer[index]);
                    flipBuffer.push_back(buffer[index+1]);
                    flipBuffer.push_back(buffer[index+2]);
                    flipBuffer.push_back(0xff);
                }
            }

            clip::image_spec spec;
            spec.width = size.x;
            spec.height = size.y;
            spec.bits_per_pixel = 8 * 4;
            spec.bytes_per_row = spec.width * 4;
            spec.red_mask = 0xff;
            spec.green_mask = 0xff00;
            spec.blue_mask = 0xff0000;
            spec.alpha_mask = 0xff000000;
            spec.red_shift = 0;
            spec.green_shift = 8;
            spec.blue_shift = 16;
            spec.alpha_shift = 24;
            clip::image img(flipBuffer.data(), spec);
            clip::set_image(img);

            LogI << "Copied screenshot to clipboard" << std::endl;
#endif
        }
        else
        {
            LogE << "SDL: Writing screenshot failed - " << SDL_GetError() << std::endl;
        }
    });
}

//protected
void App::setApplicationStrings(const std::string& organisation, const std::string& appName)
{
    CRO_ASSERT(!organisation.empty(), "String cannot be empty");
    CRO_ASSERT(!appName.empty(), "String cannot be empty");
    m_orgString = organisation;
    m_appString = appName;

    //remember to update the pref path
    char* pp = SDL_GetPrefPath(m_orgString.c_str(), m_appString.c_str());
    m_prefPath = pp;
    SDL_free(pp);
    //std::replace(m_prefPath.begin(), m_prefPath.end(), '\\', '/');

    auto temp = m_prefPath / "imgui.ini";
    m_imguiIni = U8PATH_CAST(temp);
    if (ImGui::GetCurrentContext())
    {
        ImGui::GetIO().IniFilename = m_imguiIni.c_str();
    }
}

//private
void App::handleEvents()
{
    const auto toggleFullScreen = [&]()
        {
            auto fs = m_window.isFullscreen();
            fs = !fs;
            m_window.setFullscreen(fs);

            //hack to hide console if it's open as the full screen
            //checkbox won't be updated
            if (Console::isVisible())
            {
                Console::show();
            }
            saveSettings();
        };

    static std::array<Message::TouchpadEvent, GameController::MaxControllers> swipeEvents = {};

    Event evt;
    while (m_window.pollEvent(evt))
    {
        ImGui_ImplSDL3_ProcessEvent(&evt);

        if (m_osk->handleEvent(evt))
        {
            //let the on screen keyboard consume the event
            continue;
        }

        handleEvent(evt);

        switch (evt.type)
        {
        default: break;
        case SDL_EVENT_AUDIO_DEVICE_ADDED:
            //index of the device
        {
            //auto str = SDL_GetAudioDeviceName(evt.adevice.which, evt.adevice.iscapture);
            //LogI << str << " was connected " << std::endl;
            if (evt.adevice.recording)
            {
                AudioRenderer::onRecordConnect();
            }
            else
            {
                AudioRenderer::onPlaybackConnect();
            }
            postMessage<Message::SystemEvent>(Message::SystemMessage)->type = Message::SystemEvent::AudioDeviceChanged;
        }
            break;
        case SDL_EVENT_AUDIO_DEVICE_REMOVED:
            //SDL ID of device
        {
            if (evt.adevice.recording)
            {
                AudioRenderer::onRecordDisconnect();
            }
            else
            {
                AudioRenderer::onPlaybackDisconnect();
            }
            postMessage<Message::SystemEvent>(Message::SystemMessage)->type = Message::SystemEvent::AudioDeviceChanged;

            //TODO how do we get something useful like the index/name of this device?
            //LogI << "Device " << evt.adevice.which << " was disconnected" << std::endl;
        }
            break;
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
            if (Console::isVisible()
                && (evt.gbutton.button == GameController::ButtonB || evt.gbutton.button == GameController::ButtonBack))
            {
                Console::show();
                if (!Console::isVisible())
                {
                    saveSettings();
                }
            }
            [[fallthrough]];
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
            GameController::m_lastControllerIndex = GameController::controllerID(evt.gbutton.which);
            if (evt.gbutton.button == SDL_GAMEPAD_BUTTON_TOUCHPAD)
            {
                //reset any swipes else they get trigger when letting go of this button
                swipeEvents[GameController::controllerID(evt.gbutton.which)].which = -1;
            }
            break;
        case SDL_EVENT_GAMEPAD_AXIS_MOTION:
            if (std::abs(evt.gaxis.value) > GameController::RightThumbDeadZone)
            {
                GameController::m_lastControllerIndex = GameController::controllerID(evt.gaxis.which);
            }
            break;
        case SDL_EVENT_KEY_UP:
            switch (evt.key.scancode)
            {
            default: break;
            case SDL_SCANCODE_F1:
                if (evt.key.mod & SDL_KMOD_CTRL)
                {
                    Console::m_showOverlay = !Console::m_showOverlay;
                    saveSettings();
                }
                break;
            case SDL_SCANCODE_1:
                if (evt.key.mod & SDL_KMOD_CTRL)
                {
                    Console::m_overlayLevel = 0;
                    saveSettings();
                }
                break;
            case SDL_SCANCODE_2:
                if (evt.key.mod & SDL_KMOD_CTRL)
                {
                    Console::m_overlayLevel = 1;
                    saveSettings();
                }
                break;
            case SDL_SCANCODE_3:
                if (evt.key.mod & SDL_KMOD_CTRL)
                {
                    Console::m_overlayLevel = 2;
                    saveSettings();
                }
                break;
            case SDL_SCANCODE_GRAVE:
                Console::show();
                if (!Console::isVisible())
                {
                    saveSettings();
                }
                //return;
                break;
            }
                
            switch (evt.key.key)
            {
            default: break;
            case SDLK_F1:
                if ((evt.key.mod & SDL_KMOD_CTRL) == 0)
                {
                    Console::show();
                    if (!Console::isVisible())
                    {
                        saveSettings();
                    }
                }
                break;
#ifdef __APPLE__
            case SDLK_Q:
                if (evt.key.mod & SDL_KMOD_GUI)
#else
            case SDLK_F4:
                if (evt.key.mod & SDL_KMOD_ALT)
#endif
                {
                    quit();
                }
                break;
#ifdef __APPLE__
            case SDLK_F:
                if (evt.key.mod & (SDL_KMOD_GUI | SDL_KMOD_CTRL))
#else
            case SDLK_RETURN:
                if (evt.key.mod & SDL_KMOD_ALT)
#endif
                {
                    toggleFullScreen();
                }
                break;
            case SDLK_F5:
                saveScreenshot();
                break;
            case SDLK_F11:
                //ctrl f11 enables steam recording...
                if ((evt.key.mod & SDL_KMOD_CTRL) == 0)
                {
                    toggleFullScreen();
                }
                break;
            }
            break;
        case SDL_EVENT_QUIT:
            quit();
            break;
            
        case SDL_EVENT_WINDOW_SHOWN:
        case SDL_EVENT_WINDOW_HIDDEN:
        case SDL_EVENT_WINDOW_EXPOSED:
        case SDL_EVENT_WINDOW_MOVED:
        case SDL_EVENT_WINDOW_RESIZED:
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        case SDL_EVENT_WINDOW_METAL_VIEW_RESIZED:
        case SDL_EVENT_WINDOW_MINIMIZED:
        case SDL_EVENT_WINDOW_MAXIMIZED:
        case SDL_EVENT_WINDOW_RESTORED:
        case SDL_EVENT_WINDOW_MOUSE_ENTER:
        case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
        case SDL_EVENT_WINDOW_FOCUS_LOST:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        case SDL_EVENT_WINDOW_HIT_TEST:
        case SDL_EVENT_WINDOW_ICCPROF_CHANGED:
        case SDL_EVENT_WINDOW_DISPLAY_CHANGED:
        case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
        case SDL_EVENT_WINDOW_SAFE_AREA_CHANGED:
        case SDL_EVENT_WINDOW_OCCLUDED:
        case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
        case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
        case SDL_EVENT_WINDOW_DESTROYED:            
        {
            auto* msg = m_messageBus.post<Message::WindowEvent>(Message::Type::WindowMessage);
            msg->event = evt.type;
            msg->windowID = evt.window.windowID;
            msg->data0 = evt.window.data1;
            msg->data1 = evt.window.data2;
        }
        //prevents spamming the next frame with a giant DT
        if (evt.type == SDL_EVENT_WINDOW_FOCUS_GAINED)
        {
            resetFrameTime();
        }

            break;
        case SDL_EVENT_GAMEPAD_ADDED:
        {
            GamepadInfo info;
            if (info.gamepad = SDL_OpenGamepad(evt.gdevice.which);
                info.gamepad != nullptr)
            {
                //stash this as part of the info to save repeatedly processing it
                std::string n = SDL_GetGamepadName(info.gamepad);
                info.printableName = cro::String::fromUtf8(n.begin(), n.end());

                m_gamepads.insert(std::make_pair(evt.gdevice.which, info));
                //DLogI("Added gamepad with ID {}", evt.gdevice.which);

                SDL_SetGamepadPlayerIndex(info.gamepad, static_cast<std::int32_t>(m_sortedGamepads.size()));
                m_sortedGamepads.push_back(info.gamepad);
                refreshGamepads(nullptr);
            }
        }
            break;
        case SDL_EVENT_GAMEPAD_REMOVED:
        {
            if (m_gamepads.count(evt.gdevice.which) != 0)
            {
                refreshGamepads(m_gamepads[evt.gdevice.which].gamepad);
                SDL_CloseGamepad(m_gamepads[evt.gdevice.which].gamepad);
                m_gamepads.erase(evt.gdevice.which);
                //DLogI("Removed gamepad with ID {}", evt.gdevice.which);
            }
#ifdef CRO_DEBUG_
            else
            {
                LogW << "Removed event for gamepad " << evt.gdevice.which << " was raised, but no such controller was found.";
            }
#endif
        }
            break;
        case SDL_EVENT_GAMEPAD_TOUCHPAD_DOWN:
        {
            const auto type = SDL_GetGamepadTypeForID(evt.gtouchpad.which);
            if (type == SDL_GAMEPAD_TYPE_PS4 || type == SDL_GAMEPAD_TYPE_PS5)
            {
                const auto idx = cro::GameController::controllerID(evt.gtouchpad.which);
                swipeEvents[idx].distanceX = evt.gtouchpad.x;
                swipeEvents[idx].distanceY = evt.gtouchpad.y;
                swipeEvents[idx].duration = evt.gtouchpad.timestamp;
                swipeEvents[idx].which = evt.gtouchpad.which;
            }
        }
        break;
        case SDL_EVENT_GAMEPAD_TOUCHPAD_UP:
        {
            const auto type = SDL_GetGamepadTypeForID(evt.gtouchpad.which);
            if (type == SDL_GAMEPAD_TYPE_PS4 || type == SDL_GAMEPAD_TYPE_PS5)
            {
                const auto idx = cro::GameController::controllerID(evt.gtouchpad.which);
                
                //not that if controllers were rearraged or disconnected
                //this might be raised from a different joystick ID
                if (swipeEvents[idx].which == evt.gtouchpad.which)
                {
                    //we send this out over the message bus as it is checked immediately
                    //after events are polled and guarantees this happens the same frame
                    //as this event.
                    auto* swipe = postMessage<Message::TouchpadEvent>(Message::TouchpadMessage);
                    swipe->distanceX = evt.gtouchpad.x - swipeEvents[idx].distanceX;
                    swipe->distanceY = evt.gtouchpad.y - swipeEvents[idx].distanceY;
                    swipe->duration = evt.gtouchpad.timestamp - swipeEvents[idx].duration;
                    swipe->which = evt.gtouchpad.which;
                }
            }
        }
        break;
        }
    }
}

void App::handleMessages()
{
    while (!m_messageBus.empty())
    {
        const auto& msg = m_messageBus.poll();

        switch (msg.id)
        {
        case Message::SystemMessage:
        {
            const auto& data = msg.getData<Message::SystemEvent>();
            if (data.type == Message::SystemEvent::ResumedFromSuspend)
            {
                AudioRenderer::resume();
            }
            else if (data.type == Message::SystemEvent::ResolutionRefreshed)
            {
                Console::refreshResolutionList();
            }
        }
            break;
        case Message::OSKMessage:
        {
            //HAXX
            //force a refresh on display in case internal font was updated
            const auto& data = msg.getData<Message::OSKEvent>();
            if (data.type == Message::OSKEvent::Opened)
            {
                m_osk->updateVertices();
            }
        }
            break;
        default: break;
        }

        handleMessage(msg);
    }
}

void App::refreshGamepads(const SDL_Gamepad* toRemove)
{
    if (toRemove)
    {
        m_sortedGamepads.erase(std::remove_if(m_sortedGamepads.begin(), m_sortedGamepads.end(),
            [toRemove](const SDL_Gamepad* gp)
            {
                return gp == toRemove;
            }), m_sortedGamepads.end());
    }

    //std::sort(m_sortedGamepads.begin(), m_sortedGamepads.end(),
    //    [](SDL_Gamepad* a, SDL_Gamepad* b)
    //    {
    //        return SDL_GetGamepadPlayerIndex(a) < SDL_GetGamepadPlayerIndex(b);
    //    });

    for (auto i = 0; i < static_cast<std::int32_t>(m_sortedGamepads.size()); ++i)
    {
        SDL_SetGamepadPlayerIndex(m_sortedGamepads[i], i);
    }
}

void App::doImGui()
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame(/*m_window.m_window*/);
    ImGui::NewFrame();
    ImGuizmo::BeginFrame();

    //show other windows (console etc)
    Console::draw();
    
    //renders the FPS overlay
    if (Console::getOverlayVisible())
    {
        static constexpr float FPSHeight = 32.f;
        const auto winSize = glm::vec2(m_window.getSize());
        ImVec2 position = { 0.f, 0.f };
        ImVec2 size = { winSize.x, FPSHeight };

        const auto corner = Console::getOverlayCorner();
        const auto level = Console::getOverlayLevel();
        if (level == 0)
        {
            size.x = 50.f;
        }

        switch (corner)
        {
        default:
        case 0:
            //TL
            break;
        case 1:
            //TR
            position.x = winSize.x - size.x;
            break;
        case 2:
            //BL
            position.y = winSize.y - size.y;
            break;
        case 3:
            //BR
            position.x = winSize.x - size.x;
            position.y = winSize.y - size.y;
            break;
        }

        //this is called at UpdateRate times per second
        //so this is a hacky way of counting the time...
        static std::int32_t counter = 0;
        static float frameTime = 0.f;
        static float uncapped = 0.f;
        static float updateTime = 0.f;

        counter++;
        if (counter > 30)
        {
            counter -= 30;

            updateTime = Console::getAvgUpdateTime();
            frameTime = Console::getAvgFrameTime();
            uncapped = 1.f / frameTime;
        }
        const auto capped = Console::getRenderedFrameCount();
        const auto colour = capped < 60 ?
            (capped < 30 ? ImVec4(1.f, 0.f, 0.f, 1.f) : ImVec4(1.f, 0.5f, 0.f, 1.f)) : ImVec4(0.f, 1.f, 0.f, 1.f);
        
        const auto renderLvl1 = [&]()
            {
                ImGui::Text("Avg Time (GPU):");
                ImGui::SameLine();

                ImGui::PushStyleColor(ImGuiCol_Text, colour);
                ImGui::Text("%.3fms", frameTime * 1000.f);
                ImGui::SameLine();
                ImGui::PopStyleColor();

                ImGui::Text("Uncapped FPS:");
                ImGui::SameLine();

                ImGui::PushStyleColor(ImGuiCol_Text, colour);
                ImGui::Text("%.3f", uncapped);
                ImGui::SameLine();
                ImGui::PopStyleColor();

                ImGui::Text("Capped FPS:");
                ImGui::SameLine();

                ImGui::PushStyleColor(ImGuiCol_Text, colour);
                ImGui::Text("%d", capped);
                ImGui::SameLine();
                ImGui::PopStyleColor();
            };

        ImGui::SetNextWindowPos(position);
        ImGui::SetNextWindowSize(size);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, { 0.f, 0.f, 0.f, 0.4f });
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {14.f, 8.f});
        ImGui::Begin("FPS Counter", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBringToFrontOnFocus);
        switch (level)
        {
        default:
        case 0:
            ImGui::PushStyleColor(ImGuiCol_Text, colour);
            ImGui::Text("%d", capped);
            ImGui::PopStyleColor();
            break;
        case 1:
            if (corner == 1 || corner == 3)
            {
                static constexpr float padding = 480.f;
                if (const auto width = winSize.x - padding; width > 10.f)
                {
                    ImGui::BeginChild("##padding", { width, 0.f });
                    ImGui::EndChild();
                    ImGui::SameLine();
                }
            }
            renderLvl1();
            
            break;
        case 2:
        {
            if (corner == 1 || corner == 3)
            {
                static constexpr float padding = 810.f;
                if (const auto width = winSize.x - padding; width > 10.f)
                {
                    ImGui::BeginChild("##padding", { width, 0.f });
                    ImGui::EndChild();
                    ImGui::SameLine();
                }
            }

            //const auto updateTime = Console::getAvgUpdateTime();
            const auto updatePc = (updateTime / FrameTime) * 100.f;

            ImVec4 c = { 0.f, 1.f, 0.f, 1.f };
            if (updatePc > 90.f)
            {
                c = { 1.f, 0.f, 0.f, 1.f };
            }
            else if (updatePc > 60.f)
            {
                c = { 1.f, 0.5f, 0.f, 1.f };
            }
            ImGui::Text("Update (CPU):");
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Text, c);
            ImGui::Text("%.3fms (%.2f%% of timestep)", updateTime * 1000.f, updatePc);
            ImGui::SameLine();
            ImGui::PopStyleColor();

            renderLvl1();
        }
            break;
        }
        ImGui::End();
        ImGui::PopStyleVar(3); //border size, rounding, padding
        ImGui::PopStyleColor(); //window BG
    }

    for (const auto& f : m_guiWindows)
    {
        f.first();
    }
    if (m_drawDebugWindows)
    {
        for (const auto& f : m_debugWindows)
        {
            f.first();
        }
    }

    //this just causes imgui to create its drawlists
    //the actual rendering is done in the render loop
    //using ImGui_ImplOpenGL3_RenderDrawData()
    ImGui::Render();
}

void App::addStats(const std::function<void()>& f, const GuiClient* c)
{
    //errr why are we forwarding this to the console when it's a
    //static func ew could be calling directly from GuiClient??
    Console::addStats(f, c);
}

void App::removeStats(const GuiClient* c)
{
    Console::removeStats(c);
}

void App::addConsoleTab(const std::string& name, const std::function<void()>& func, const GuiClient* c)
{
    Console::addConsoleTab(name, func, c);
}

void App::removeConsoleTab(const GuiClient* c)
{
    Console::removeConsoleTab(c);
}

void App::addWindow(const std::function<void()>& func, const GuiClient* c, bool isDebug)
{
    CRO_ASSERT(m_instance, "App not properly instanciated!");

    if (isDebug)
    {
        m_instance->m_debugWindows.push_back(std::make_pair(func, c));
    }
    else
    {
        m_instance->m_guiWindows.push_back(std::make_pair(func, c));
    }
}

void App::removeWindows(const GuiClient* c)
{
    CRO_ASSERT(m_instance, "App not properly instanciated!");

    m_instance->m_guiWindows.erase(
        std::remove_if(std::begin(m_instance->m_guiWindows), std::end(m_instance->m_guiWindows),
            [c](const std::pair<std::function<void()>, const GuiClient*>& pair)
    {
        return pair.second == c;
    }), std::end(m_instance->m_guiWindows));


    m_instance->m_debugWindows.erase(
        std::remove_if(std::begin(m_instance->m_debugWindows), std::end(m_instance->m_debugWindows),
            [c](const std::pair<std::function<void()>, const GuiClient*>& pair)
            {
                return pair.second == c;
            }), std::end(m_instance->m_debugWindows));
}

App::WindowSettings App::loadSettings() const
{
    const SDL_DisplayID* ids = SDL_GetDisplays(nullptr);
    if (ids == nullptr)
    {
        LogE << "I don't know how you're seeing this as there are no displays connected" << std::endl;
        return {};
    }

    const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(ids[0]);
    if (!mode)
    {
        LogE << "Failed getting display mode: " << SDL_GetError() << std::endl;
        return {};
    }

    WindowSettings settings;
    ConfigFile cfg;
    if (cfg.loadFromFile(m_prefPath / cfgName, false))
    {
        const auto& properties = cfg.getProperties();
        for (const auto& prop : properties)
        {
            if (prop.getName() == "width")
            {
                settings.width = std::clamp(prop.getValue<std::int32_t>(), std::min(640, mode->w - 1), mode->w);
            }
            else if (prop.getName() == "height")
            {
                settings.height = std::clamp(prop.getValue<std::int32_t>(), std::min(480, mode->h - 1), mode->h);
            }
            else if (prop.getName() == "fullscreen")
            {
                settings.fullscreen = prop.getValue<bool>();
            }
            else if (prop.getName() == "exclusive")
            {
                settings.exclusive = prop.getValue<bool>();
            }
            else if (prop.getName() == "vsync")
            {
                settings.vsync = prop.getValue<bool>();
            }
            else if (prop.getName() == "border")
            {
                settings.border = prop.getValue<bool>();
            }
            else if (prop.getName() == "multisample")
            {
                settings.useMultisampling = prop.getValue<bool>();
            }
            else if (prop.getName() == "window_size")
            {
                const float modeWidth = static_cast<float>(mode->w);
                const float modeHeight = static_cast<float>(mode->h);

                settings.windowedSize = prop.getValue<glm::vec2>();
                settings.windowedSize.x = std::clamp(settings.windowedSize.x, std::min(640.f, modeWidth - 1.f), modeWidth);
                settings.windowedSize.y = std::clamp(settings.windowedSize.y, std::min(480.f, modeHeight - 1.f), modeHeight);
            }
            else if (prop.getName() == "full_size")
            {
                const float modeWidth = static_cast<float>(mode->w);
                const float modeHeight = static_cast<float>(mode->h);

                settings.fullscreenSize = prop.getValue<glm::vec2>();
                settings.fullscreenSize.x = std::clamp(settings.fullscreenSize.x, std::min(640.f, modeWidth - 1.f), modeWidth);
                settings.fullscreenSize.y = std::clamp(settings.fullscreenSize.y, std::min(480.f, modeHeight - 1.f), modeHeight);
            }
            else if (prop.getName() == "left_deadzone")
            {
                cro::GameController::LeftThumbDeadZone.setOffset(prop.getValue<std::int32_t>());
            }
            else if (prop.getName() == "right_deadzone")
            {
                cro::GameController::RightThumbDeadZone.setOffset(prop.getValue<std::int32_t>());
            }
            else if (prop.getName() == "trigger_deadzone")
            {
                cro::GameController::TriggerDeadZone.setOffset(prop.getValue<std::int32_t>());
            }
            else if (prop.getName() == "max_frames")
            {
                Console::setMaxFrames(prop.getValue<std::int32_t>());
            }
            else if (prop.getName() == "show_overlay")
            {
                Console::m_showOverlay = prop.getValue<bool>();
            }
            else if (prop.getName() == "overlay_corner")
            {
                Console::m_overlayCorner = std::clamp(prop.getValue<std::int32_t>(), 0, 3);
            }
            else if (prop.getName() == "overlay_level")
            {
                Console::m_overlayLevel = std::clamp(prop.getValue<std::int32_t>(), 0, 2);
            }
        }

        //load mixer settings
        const auto& objects = cfg.getObjects();
        auto aObj = std::find_if(objects.begin(), objects.end(),
            [](const ConfigObject& o)
            {
                return o.getName() == "audio";
            });

        if (aObj != objects.end())
        {
            const auto& objProperties = aObj->getProperties();
            for (const auto& p : objProperties)
            {
                if (p.getName() == "master")
                {
                    AudioMixer::setMasterVolume(p.getValue<float>());
                }
                else
                {
                    auto name = p.getName();
                    auto found = name.find("channel");
                    if (found != std::string::npos
                        && name.size() > found + 7)
                    {
                        auto ident = name.substr(found + 7);
                        try
                        {
                            auto channel = std::clamp(std::stoi(ident), 0, static_cast<std::int32_t>(AudioMixer::MaxChannels));
                            AudioMixer::setVolume(p.getValue<float>(), channel);
                        }
                        catch (...)
                        {
                            continue;
                        }
                    }
                }
            }
        }
    }

    return settings;
}

void App::saveSettings()
{
    auto size = m_window.getSize();

    ConfigFile saveSettings;
    saveSettings.addProperty("width").setValue(size.x);
    saveSettings.addProperty("height").setValue(size.y);
    saveSettings.addProperty("fullscreen").setValue(m_window.isFullscreen());
    saveSettings.addProperty("exclusive").setValue(m_window.getExclusiveFullscreen());
    saveSettings.addProperty("vsync").setValue(m_window.getVsyncEnabled());
    saveSettings.addProperty("border").setValue(m_window.getBorderVisible());
    saveSettings.addProperty("multisample").setValue(m_window.getMultisamplingEnabled());
    saveSettings.addProperty("window_size").setValue(m_window.getWindowedSize());
    saveSettings.addProperty("left_deadzone").setValue(cro::GameController::LeftThumbDeadZone.getOffset());
    saveSettings.addProperty("right_deadzone").setValue(cro::GameController::RightThumbDeadZone.getOffset());
    saveSettings.addProperty("trigger_deadzone").setValue(cro::GameController::TriggerDeadZone.getOffset());
    saveSettings.addProperty("max_frames").setValue(Console::getMaxFrames());
    saveSettings.addProperty("show_overlay").setValue(Console::getOverlayVisible());
    saveSettings.addProperty("overlay_corner").setValue(Console::getOverlayCorner());
    saveSettings.addProperty("overlay_level").setValue(Console::getOverlayLevel());

    auto* aObj = saveSettings.addObject("audio");
    aObj->addProperty("master").setValue(AudioMixer::getMasterVolume());
    for (auto i = 0u; i < AudioMixer::MaxChannels; ++i)
    {
        aObj->addProperty("channel" + std::to_string(i)).setValue(AudioMixer::getVolume(i));
    }

    saveSettings.saveToFile(m_prefPath / cfgName);
}

bool Detail::isPSLayout(SDL_Gamepad* gc)
{
    const std::array NameStrings =
    {
        std::string("ps1"),
        std::string("ps2"),
        std::string("ps3"),
        std::string("ps4"),
        std::string("ps5"),
        std::string("psx"),
        std::string("dualshock"),
        std::string("dualsense"),
        std::string("playstation"),
        std::string("sony"),
    };

    auto name = SDL_GetGamepadName(gc);
    if (name)
    {
        auto nameString = cro::Util::String::toLower(name);
        for (const auto& str : NameStrings)
        {
            if (nameString.find(str) != std::string::npos)
            {
                return true;
            }
        }
    }

    return false;
}