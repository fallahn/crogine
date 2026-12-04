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

#include <crogine/core/Window.hpp>
#include <crogine/core/Log.hpp>
#include <crogine/core/App.hpp>
#include <crogine/core/Cursor.hpp>
#include <crogine/core/Message.hpp>
#include <crogine/detail/SDLResource.hpp>

#include <SDL3/SDL.h>
#include <SDL3/SDL_video.h>

#include "../detail/GLCheck.hpp"
#include "DefaultLoadingScreen.hpp"

#include <algorithm>
#include <ranges>

using namespace cro;

namespace
{
    const std::int32_t RequestGLMajor = 4;
#ifdef GL41
    const std::int32_t RequestGLMinor = 1;
#else
    const std::int32_t RequestGLMinor = 6;
#endif
}

Window::Window()
    : m_window              (nullptr),
    m_gpuVendor             (GPUVendor::Unknown),
    m_displayID             (0),
    m_threadContext         (nullptr),
    m_mainContext           (nullptr),
    m_fullscreen            (false),
    m_exclusiveFullScreen   (false),
    m_multisamplingEnabled  (false),
    m_cursor                (nullptr),
    m_windowedSize          (800, 600)
{

}

Window::~Window()
{
    destroy();
}

//public
bool Window::create(std::uint32_t width, std::uint32_t height, const std::string& title, std::uint32_t styleFlags)
{
    if (!Detail::SDLResource::valid()) return false;
    
    destroy();

#ifdef PLATFORM_MOBILE
    fullscreen = true;
    borderless = true;
#endif //PLATFORM_MOBILE

    const int styleMask = SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_OPENGL | styleFlags;

    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);

    SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT, 1); //allows the loading thread to display images

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, RequestGLMajor);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, RequestGLMinor);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);

#ifdef CRO_DEBUG_
#ifndef GL41
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_DEBUG_FLAG);
#endif
#endif

    m_window = SDL_CreateWindow(title.c_str(), width, height, styleMask);

    if (!m_window)
    {
        const std::string err = std::string("SDL:") +  SDL_GetError();
        cro::Logger::log(err, Logger::Type::Error, Logger::Output::All);
        cro::FileSystem::showMessageBox("Error", err);
        return false;
    }
    else
    {
        m_threadContext = SDL_GL_CreateContext(m_window);
        m_mainContext = SDL_GL_CreateContext(m_window);
        //SDL_GL_MakeCurrent(m_window, m_mainContext);
        

        int maj, min;
        SDL_GL_GetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, &maj);
        SDL_GL_GetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, &min);

        if (maj != RequestGLMajor || min != RequestGLMinor)
        {
            Logger::log("Unable to create requested context version", Logger::Type::Error, Logger::Output::All);
            Logger::log("Returned version was: " + std::to_string(maj) + "." + std::to_string(min), Logger::Type::Error, cro::Logger::Output::All);

            std::stringstream ss;
            ss << "Hardware Support for OpenGL " << RequestGLMajor << "." << RequestGLMinor << " not found.";
            cro::FileSystem::showMessageBox("Error", ss.str());

            return false; //because our shaders will fail to compile.
        }
        LOG("Created OpenGL context version: " + std::to_string(maj) + "." + std::to_string(min), Logger::Type::Info);

        //place the window at the bottom of the stack
        RenderTarget::m_bufferStack[0] = this;
        setViewport({ 0, 0, static_cast<std::int32_t>(width), static_cast<std::int32_t>(height) });
        setView(FloatRect(getViewport()));

        //m_previousWindowSize = { width, height };
    }

    m_displayID = SDL_GetDisplayForWindow(m_window);
    return true;
}

void Window::setBorderVisible(bool v)
{
    if (v)
    {
        SDL_SetWindowBordered(m_window, true);
    }
    else
    {
        SDL_SetWindowBordered(m_window, false);
    }
}

bool Window::getBorderVisible() const
{
    return (SDL_GetWindowFlags(m_window) & SDL_WINDOW_BORDERLESS) == 0;
}

void Window::setVsyncEnabled(bool enabled)
{
    if (m_mainContext)
    {
        if (enabled)
        {
            //if (!SDL_GL_SetSwapInterval(-1))
            {
                //LogW << "Adapative VSync unavailable, trying fixed rate VSync..." << std::endl;
                if (!SDL_GL_SetSwapInterval(1))
                {
                    LogE << "SDL: Failed to enable VSync: " << SDL_GetError() << std::endl;
                }
            }
        }

        else if (!SDL_GL_SetSwapInterval(0))
        {
            LogE << "SDL: Failed to disable VSync: " << SDL_GetError() << std::endl;

            FileSystem::showMessageBox("OpenGL Error", "Failed setting v-sync.\nEnsure OpenGL is available and drivers are up to date.", FileSystem::OK, FileSystem::Error);
        }
    }
}

bool Window::getVsyncEnabled() const
{
    int i = 0;
    SDL_GL_GetSwapInterval(&i);
    return i != 0;
}

void Window::setMultisamplingEnabled(bool enabled)
{
    if (enabled != m_multisamplingEnabled)
    {
        if (enabled)
        {
            glCheck(glEnable(GL_MULTISAMPLE));
        }
        else
        {
            glCheck(glDisable(GL_MULTISAMPLE));
        }
        m_multisamplingEnabled = enabled;
    }
}

bool Window::getMultisamplingEnabled() const
{
    return m_multisamplingEnabled;
}

void Window::clear()
{
    //we don't need to call RenderTarget::setActive()
    //for the window as it is automatically set to be
    //the bottom most target in the stack - but we
    //need to track the fact that it's in use in case
    //drawing is suspended while another RenderTarget
    //is pushed on the stack
    if (!m_inUse)
    {
        m_inUse = true;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }
    auto vp = getViewport();
    glCheck(glViewport(vp.left, vp.bottom, vp.width, vp.height));

    //glClearColor(1.f, 0.f, 0.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void Window::display()
{
    SDL_GL_SwapWindow(m_window);
}

bool Window::pollEvent(Event& evt)
{
    const auto res = SDL_PollEvent(&evt);
    switch (evt.type)
    {
    default: break;
    case SDL_EVENT_WINDOW_MOVED:
        //check if the event moved this window to another
        //display and refresh the current resolution list
        if (evt.window.windowID == SDL_GetWindowID(m_window))
        {
            const auto displayID = SDL_GetDisplayForWindow(m_window);
            if (displayID != m_displayID)
            {
                refreshResolutions();
                m_displayID = SDL_GetDisplayForWindow(m_window);
            }
        }
        break;
    case SDL_EVENT_DISPLAY_ADDED:
    case SDL_EVENT_DISPLAY_REMOVED:
        //refresh the available resolutions
        //incase the window was forced onto
        //a new display
        if (m_window)
        {
            refreshResolutions();
            m_displayID = SDL_GetDisplayForWindow(m_window);
        }
        break;
    }

    return res;
}

void Window::close()
{
    destroy();
}

glm::uvec2 Window::getSize() const
{
    CRO_ASSERT(m_window, "window not created");
#ifdef PLATFORM_MOBILE
    return getScaledSize();
#else
    if (m_fullscreen)
    {
        //query the current mode
        const auto* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(m_window));
        if (mode)
        {
            return { mode->w, mode->h };
        }
        else
        {
            LogE << "Failed getting full screen size: " << SDL_GetError() << std::endl;
        }
    }

    std::int32_t x, y;
    SDL_GetWindowSize(m_window, &x, &y);
    return { x, y };
#endif //PLATFORM_MOBILE
}

glm::uvec2 Window::getScaledSize() const
{
    std::int32_t x, y;
    SDL_GetWindowSizeInPixels(m_window, &x, &y);

    return { x, y };
}

void Window::setSize(glm::uvec2 size)
{
    //size = { 3840u, 2160u };

    m_windowedSize = size;

    CRO_ASSERT(m_window, "window not created");


    SDL_SetWindowSize(m_window, size.x, size.y);
    SDL_SetWindowPosition(m_window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);

    //apply the new size if we're exclusive fs
    if (m_fullscreen && m_exclusiveFullScreen)
    {
        setFullscreen(true);
    }



    //size = getScaledSize(); //RenderTarget::getView is incorrect for simple drawables elsewise
    setViewport({ 0, 0, static_cast<std::int32_t>(size.x), static_cast<std::int32_t>(size.y) });
    setView(FloatRect(getViewport()));

    m_fullscreen = false;
}

void Window::setFullscreen(bool fullscreen)
{
    if (SDL_GetWindowFlags(m_window) & SDL_WINDOW_RESIZABLE)
    {
        if (fullscreen)
        {
            SDL_MaximizeWindow(m_window);
        }
        else
        {
            SDL_RestoreWindow(m_window);
        }
        return;
    }

    if (fullscreen)
    {
#ifndef __APPLE__
        if (m_exclusiveFullScreen)
        {
            const auto displayID = SDL_GetDisplayForWindow(m_window);
            const SDL_DisplayMode* currentMode = SDL_GetCurrentDisplayMode(displayID);
            const auto windowSize = getSize();

            SDL_DisplayMode fsMode = {};
            SDL_GetClosestFullscreenDisplayMode(displayID, windowSize.x, windowSize.y, currentMode->refresh_rate, false, &fsMode);

            if (!SDL_SetWindowFullscreenMode(m_window, &fsMode))
            {
                LogE << "Failed setting full screen mode: " << SDL_GetError() << std::endl;
            }
            /*else
            {
                LogI << "Set FS mode " << fsMode.w << ", " << fsMode.h << std::endl;
            }*/
        }
        else
        {
            if (!SDL_SetWindowFullscreenMode(m_window, nullptr))
            {
                LogE << "Failed setting full screen mode: " << SDL_GetError() << std::endl;
            }
        }
        SDL_SyncWindow(m_window);

#endif
    }

    CRO_ASSERT(m_window, "window not created");
    if (SDL_SetWindowFullscreen(m_window, fullscreen))
    {
        m_fullscreen = fullscreen;
        if (!fullscreen)
        {
            //apply the windowed size afterwards
            //this should just use whatever the previous full screen size was
            const auto mode = SDL_GetWindowFullscreenMode(m_window);
            if (mode)
            {
                SDL_SetWindowSize(m_window, std::max(mode->w, 640), std::max(mode->h, 480));
            }
            else
            {
                //this wasn't in exclusive mode so...
                SDL_SetWindowSize(m_window, m_windowedSize.x, m_windowedSize.y);
            }
            SDL_SetWindowPosition(m_window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        }

        auto* msg = App::postMessage<Message::SystemEvent>(Message::SystemMessage);
        msg->type = Message::SystemEvent::FullScreenToggled;
    }
    else
    {
        const std::string e = fullscreen ? "fullscreen - " : "windowed - ";
        LogE << "SDL: Failed setting window to " << e << SDL_GetError() << std::endl;
    }

    setViewport(getDefaultViewport());
    setView(FloatRect(getViewport()));
}

bool Window::isFullscreen() const
{
    if (SDL_GetWindowFlags(m_window) & SDL_WINDOW_RESIZABLE)
    {
        return (SDL_GetWindowFlags(m_window) & SDL_WINDOW_MAXIMIZED);
    }

    return m_fullscreen;;
}

void Window::setExclusiveFullscreen(bool exclusive)
{
    m_exclusiveFullScreen = exclusive;
}

void Window::setPosition(std::int32_t x, std::int32_t y)
{
    CRO_ASSERT(m_window, "window not created");
    if (x < 0) x = SDL_WINDOWPOS_CENTERED;
    if (y < 0) y = SDL_WINDOWPOS_CENTERED;
    SDL_SetWindowPosition(m_window, x, y);
}

glm::ivec2 Window::getPosition() const
{
    CRO_ASSERT(m_window, "window not created");

    glm::ivec2 ret(0);
    SDL_GetWindowPosition(m_window, &ret.x, &ret.y);
    return ret;
}

void Window::setIcon(const std::uint8_t* data)
{
    //let the bundle set the icon on mac
#ifndef __APPLE__
    CRO_ASSERT(m_window, "window not created");
    CRO_ASSERT(data, "");
    SDL_Surface* surface = SDL_CreateSurfaceFrom(16, 16, SDL_PIXELFORMAT_RGBA32, (void*)data, 16 * 4);
    if (surface)
    {
        SDL_SetWindowIcon(m_window, surface);
        SDL_DestroySurface(surface);
    }
    else
    {
        Logger::log("Failed creating icon from pixel data", Logger::Type::Error);
    }
#endif
}

const std::vector<glm::uvec2>& Window::getAvailableResolutions() const
{
    CRO_ASSERT(m_window, "window not created");
    if (m_resolutions.empty())
    {
        refreshResolutions();
    }
    return m_resolutions;
}

void Window::setTitle(const std::string& title)
{
    CRO_ASSERT(m_window, "window not created");
    SDL_SetWindowTitle(m_window, title.c_str());
}

namespace
{
    struct ThreadData final
    {
        SDL_Window* window = nullptr;
        SDL_GLContext context = nullptr;
        SDL_AtomicInt threadFlag = {};
        LoadingScreen* loadingScreen = nullptr;
    };

    int loadingDisplayFunc(void* data)
    {
        ThreadData* threadData = static_cast<ThreadData*>(data);
        SDL_GL_MakeCurrent(threadData->window, threadData->context);
        threadData->loadingScreen->launch();

        while (SDL_GetAtomicInt(&threadData->threadFlag) != 1)
        {
            threadData->loadingScreen->update();
            glCheck(glClear(GL_COLOR_BUFFER_BIT));
            threadData->loadingScreen->draw();
            SDL_GL_SwapWindow(threadData->window);
        }
        threadData->loadingScreen->quit();

        SDL_GL_MakeCurrent(threadData->window, nullptr);
        return 0;
    }
}

void Window::loadResources(const std::function<void()>& loader, bool threaded)
{
    if (!m_loadingScreen)
    {
        m_loadingScreen = std::make_unique<DefaultLoadingScreen>();
    }

#ifdef PLATFORM_DESKTOP
    //macs crash with loading screens
#ifdef __APPLE__
    //if (m_fullscreen)
    {
        /*m_loadingScreen->launch();
        m_loadingScreen->update();
        glCheck(glClear(GL_COLOR_BUFFER_BIT));
        m_loadingScreen->draw();
        SDL_GL_SwapWindow(m_window);*/

        glCheck(glClear(GL_COLOR_BUFFER_BIT));
        SDL_GL_SwapWindow(m_window);
        loader();
    }
#else
    //else
    {

        if (threaded)
        {
            //create thread
            ThreadData data;
            data.context = m_threadContext;
            data.window = m_window;
            data.threadFlag.value = 0;
            data.loadingScreen = m_loadingScreen.get();

            SDL_Thread* thread = SDL_CreateThread(loadingDisplayFunc, "Loading Thread", static_cast<void*>(&data));

            loader();
            glFinish(); //make sure to wait for gl stuff to finish before continuing

            SDL_AtomicIncRef(&data.threadFlag);

            std::int32_t result = 0;
            SDL_WaitThread(thread, &result);

            //SDL_GL_MakeCurrent(m_window, m_mainContext);
        }
        else
        {
            //display once and rely on the loader() func to update the loading screen
            m_loadingScreen->launch();
            m_loadingScreen->update();
            //glCheck(glClear(GL_COLOR_BUFFER_BIT));
            clear();
            m_loadingScreen->draw();
            display();
            //SDL_GL_SwapWindow(m_window);

            loader();

            m_loadingScreen->quit();
        }
    }
#endif
#else

    //android doesn't appear to like running the thread - so we'll display the loading screen once
    //before loading resources
    m_loadingScreen->launch();
    m_loadingScreen->update();
    glCheck(glClear(GL_COLOR_BUFFER_BIT));
    m_loadingScreen->draw();
    SDL_GL_SwapWindow(m_window);

    loader();

#endif //PLATFORM_DESKTOP

    App::getInstance().resetFrameTime();
}

void Window::setLoadingProgress(float progress)
{
    if (m_loadingScreen)
    {
        //glCheck(glClear(GL_COLOR_BUFFER_BIT));
        m_loadingScreen->setProgress(std::clamp(progress, 0.f, 1.f));
        //SDL_GL_SwapWindow(m_window);
    }
}

void Window::setMouseCaptured(bool captured)
{
    SDL_SetWindowRelativeMouseMode(m_window, captured);
    /*if (captured)
    {
        SDL_WarpMouseInWindow(m_window, 1, 1);
    }*/
    //auto centre = getSize() / 2u;
    //SDL_WarpMouseInWindow(m_window, centre.x, centre.y);

    //SDL_CaptureMouse(captured ? true : false);
}

bool Window::getMouseCaptured() const
{
    return SDL_GetWindowRelativeMouseMode(m_window);
}

void Window::setCursor(const Cursor* cursor)
{
    if (cursor == m_cursor)
    {
        return;
    }

    if (cursor && cursor->m_cursor == nullptr)
    {
        return;
    }

    if (m_cursor)
    {
        m_cursor->m_inUse = false;
    }

    m_cursor = cursor;

    if (m_cursor)
    {
        m_cursor->m_inUse = true;
        SDL_SetCursor(m_cursor->m_cursor);
    }
    else
    {
        SDL_SetCursor(nullptr);
    }
}

const Cursor* Window::getCursor() const
{
    return m_cursor;
}

void Window::setCursorVisible(bool visible)
{
    if (!visible)
    {
        if (!SDL_HideCursor())
        {
            LogE << "Failed hiding mouse cursoe: " << SDL_GetError() << std::endl;
        }
    }
    else
    {
        if (!SDL_ShowCursor())
        {
            LogE << "Failed showing mouse cursoe: " << SDL_GetError() << std::endl;
        }
    }
}

bool Window::getCursorVisible() const
{
    return SDL_CursorVisible();
}

void Window::setWindowedSize(glm::uvec2 size)
{
    //TODO we need to assert the windowed size exists in the available list?
    if (!m_fullscreen)
    {
        setSize(size);
    }
    else
    {
        m_windowedSize = size;
    }
}

glm::uvec2 Window::getWindowedSize() const
{
    return m_windowedSize;
}

GPUVendor Window::getGPUVendor() const
{
    if (m_gpuVendor == GPUVendor::Unknown)
    {
        //query vendor information
        const std::string vendor = Util::String::toLower(reinterpret_cast<const char*>(glGetString(GL_VENDOR)));
        if (vendor.find("amd") != std::string::npos)
        {
            m_gpuVendor = GPUVendor::AMD;
        }
        else if (vendor.find("nvidia") != std::string::npos)
        {
            m_gpuVendor = GPUVendor::NVidia;
        }
        else if (vendor.find("intel") != std::string::npos)
        {
            m_gpuVendor = GPUVendor::Intel;
        }
    }

    return m_gpuVendor;
}

//private
void Window::refreshResolutions() const
{
    m_resolutions.clear();

    std::int32_t modeCount = 0;
    const auto modes = SDL_GetFullscreenDisplayModes(SDL_GetDisplayForWindow(m_window), &modeCount);
    if (modeCount > 0)
    {
        for (auto i = 0; i < modeCount; ++i)
        {
            m_resolutions.emplace_back(modes[i]->w, modes[i]->h);
        }
        m_resolutions.erase(std::unique(std::begin(m_resolutions), std::end(m_resolutions)), std::end(m_resolutions));
    }
    else
    {
        const std::string err = SDL_GetError();
        Logger::log("failed retrieving available resolutions: " + err, Logger::Type::Error, Logger::Output::All);

        //don't leave this empty else we'll badly index it
        m_resolutions.emplace_back(1920u, 1080u);
        m_resolutions.emplace_back(1280u, 720u);
        m_resolutions.emplace_back(640u, 480u);
    }

    //let places such as the console know it needs to refresh its list (wlthough the console should read it directly...)
    App::postMessage<Message::SystemEvent>(Message::SystemMessage)->type = Message::SystemEvent::ResolutionRefreshed;
}

void Window::destroy()
{
    if (m_mainContext)
    {
        m_loadingScreen.reset(); //delete this while we still have a valid context!
        SDL_GL_DestroyContext(m_mainContext);
        m_mainContext = nullptr;
    }

    if(m_threadContext)
    {
        SDL_GL_DestroyContext(m_threadContext);
        m_threadContext = nullptr;
    }

    if (m_window)
    {
        SDL_DestroyWindow(m_window);
        m_window = nullptr;
    }
}