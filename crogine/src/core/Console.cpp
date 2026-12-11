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

#include <crogine/core/App.hpp>
#include <crogine/core/Console.hpp>
#include <crogine/core/FileSystem.hpp>
#include <crogine/core/Log.hpp>
#include <crogine/core/SysTime.hpp>
#include <crogine/detail/Assert.hpp>
#include <crogine/audio/AudioMixer.hpp>
#include <crogine/gui/detail/imgui.h>

#include <list>
#include <unordered_map>
#include <algorithm>
#include <array>
#include <fstream>

using namespace cro;

namespace
{
    using ConsoleTab = std::tuple<std::string, std::function<void()>, const GuiClient*>;
    std::vector<ConsoleTab> m_consoleTabs;

    using StatFunc = std::pair<std::function<void()>, const GuiClient*>;
    std::vector<StatFunc> m_statFuncs;

    int currentResolution = 0;
    std::vector<Console::ResolutionData> resolutionData;
    
    std::int32_t tabIndex = -1;

    constexpr std::size_t MAX_INPUT_CHARS = 400;
    char input[MAX_INPUT_CHARS];
    std::list<std::pair<std::string, ImVec4>> buffer;
    const std::size_t MAX_BUFFER = 50;

    std::list<std::string> history;
    constexpr std::size_t MAX_HISTORY = 10;
    std::int32_t historyIndex = -1;

    bool visible = false;

    std::unordered_map<std::string, std::pair<Console::Command, const ConsoleClient*>> commands;

    ConfigFile convars;
    const std::filesystem::path convarName("convars.cfg");

    const ImVec4 WarningColour(1.f, 0.6f, 0.f, 1.f);
    const ImVec4 ErrorColour(1.f, 0.f, 0.f, 1.f);
    const ImVec4 DefaultColour(1.f, 1.f, 1.f, 1.f);

    bool isNewFrame = true;
    bool showDemoWindow = false;

    std::int32_t MaxFrames = 4;

    ImVector<const char*> Commands;
    std::int32_t Strnicmp(const char* s1, const char* s2, int n)
    {
        int d = 0;
        while (n > 0 && (d = toupper(*s2) - toupper(*s1)) == 0 && *s1)
        {
            s1++; s2++; n--;
        } 
        return d;
    }

    void ShowHelpMarker(const char* desc)
    {
        ImGui::SameLine();
        ImGui::TextDisabled("(?)");
        if (ImGui::IsItemHovered())
        {
            ImGui::BeginTooltip();
            ImGui::PushTextWrapPos(450.0f);
            ImGui::TextUnformatted(desc);
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        }
    }
}
int textEditCallback(ImGuiInputTextCallbackData* data);

float Console::m_avgUpdateTime = 0.f;
float Console::m_avgFrameTime = 0.f;
std::int32_t Console::m_displayedFrames = 0;
bool Console::m_showOverlay = false;
std::int32_t Console::m_overlayCorner = 0;
std::int32_t Console::m_overlayLevel = 0;

//public
const std::vector<Console::ResolutionData>& Console::getResolutionData()
{
    return resolutionData;
}

void Console::print(const std::string& line)
{
    if (line.empty()) return;

    std::string timestamp(/*"<" + */SysTime::timeString() + " ");
    Message::ConsoleEvent::Level level = Message::ConsoleEvent::Info;

    auto colour = DefaultColour;
    if (line.find("ERROR") != std::string::npos)
    {
        colour = ErrorColour;
        level = Message::ConsoleEvent::Error;
    }
    else if (line.find("WARNING") != std::string::npos)
    {
        colour = WarningColour;
        level = Message::ConsoleEvent::Warning;
    }

    buffer.push_back(std::make_pair(timestamp + line, colour));
    if (buffer.size() > MAX_BUFFER)
    {
        buffer.pop_front();
    }

    if (isNewFrame)
    {
        auto* msg = App::getInstance().getMessageBus().post<Message::ConsoleEvent>(Message::ConsoleMessage);
        msg->type = Message::ConsoleEvent::LinePrinted;
        msg->level = level;
        isNewFrame = false;
    }
}

void Console::show(std::int32_t tIndex)
{
    tabIndex = tIndex;
    visible = !visible;

    auto* msg = App::getInstance().getMessageBus().post<Message::ConsoleEvent>(Message::ConsoleMessage);
    msg->type = visible ? Message::ConsoleEvent::Opened : Message::ConsoleEvent::Closed;
}

void Console::doCommand(const std::string& str)
{
    //parse the command from the string
    std::string command(str);
    std::string params;
    //shave off parameters if they exist
    std::size_t pos = command.find_first_of(' ');
    if (pos != std::string::npos)
    {
        if (pos < command.size())
        {
            params = command.substr(pos + 1);
        }
        command.resize(pos);
    }

    //locate command and execute it passing in params
    auto cmd = commands.find(command);
    if (cmd != commands.end())
    {
        //store in history
        history.push_back(str);
        if (history.size() > MAX_HISTORY)
        {
            history.pop_front();
        }
        historyIndex = -1;
        
        print(str);

        cmd->second.first(params);
    }
    else
    {
        //check to see if we have a convar
        if (auto* convar = convars.findObjectWithName(command); convar)
        {
            if (!params.empty())
            {
                if (auto* value = convar->findProperty("value"); value)
                {
                    value->setValue(params);
                    
                    //raise a message pointing to convar so we can act on it if needed
                    auto* msg = App::getInstance().getMessageBus().post<Message::ConsoleEvent>(Message::ConsoleMessage);
                    msg->type = Message::ConsoleEvent::ConvarSet;
                    msg->convar = convar;
                    
                    print(command + " set to " + params);
                }
            }
            else
            {
                
                if (auto* help = convar->findProperty("help"); help)
                {
                    print(help->getValue<std::string>());
                }
            }
        }
        else
        {
            print(command + ": command not found!");
        }
    }

    input[0] = '\0';
}

void Console::addConvar(const std::string& name, const std::string& defaultValue, const std::string& helpStr)
{
    if (!convars.findObjectWithName(name))
    {
        auto* obj = convars.addObject(name);
        obj->addProperty("value").setValue(defaultValue);
        obj->addProperty("help").setValue(helpStr);
    }
}

void Console::printStat(const std::string& name, const std::string& value)
{

}

bool Console::isVisible()
{
    return visible;
}

const std::string& Console::getLastOutput()
{
    return buffer.back().first;
}

void Console::dumpBuffer(const std::string& str)
{
    std::string fileName = "console_dump";
    if (!str.empty())
    {
        fileName += str;
    }
    fileName += ".txt";

    std::string s;
    for (const auto& [b, _] : buffer)
    {
        s += b;
        if (s.back() != '\n')
        {
            s += '\n';
        }
    }

#ifdef _MSC_VER
    //FileSystem::showMessageBox("Console Output", "Something went wrong :(\nIf you'd like to help fix this crash please take a screen shot\nof this message and send it to the developer.\n\n" + s);
#endif

    std::ofstream ofile(App::getPreferencePath() / fileName);
    if (ofile.is_open() && ofile.good())
    {
        ofile << s;
    }
}

std::int32_t Console::getMaxFrames()
{
    return MaxFrames;
}

void Console::setMaxFrames(std::int32_t mf)
{
    MaxFrames = std::clamp(mf, 0, 20);
}

//private
void Console::addCommand(const std::string& name, const Command& command, const ConsoleClient* client = nullptr)
{
    CRO_ASSERT(!name.empty(), "Command cannot have an empty string");
    if (commands.count(name) != 0)
    {
        Logger::log("Command \"" + name + "\" exists! Command has been overwritten!", Logger::Type::Warning, Logger::Output::All);
        commands[name] = std::make_pair(command, client);
    }
    else
    {
        commands.insert(std::make_pair(name, std::make_pair(command, client)));
    }
}

void Console::removeCommands(const ConsoleClient* client)
{
    //make sure this isn't nullptr else most if not all commands will get removed..
    CRO_ASSERT(client, "You really don't want to do that");

    for (auto i = commands.begin(); i != commands.end();)
    {
        if (i->second.second == client)
        {
            i = commands.erase(i);
        }
        else
        {
            ++i;
        }
    }
}

void Console::newFrame()
{
    isNewFrame = true;
}

void Console::draw()
{
#ifdef CRO_DEBUG_
    if (showDemoWindow)
    {
        ImGui::ShowDemoWindow();
    }
#endif

    if (visible)
    {
        ImGui::SetNextWindowSizeConstraints({ 640, 480 }, { 1024.f, 768.f });
        if (ImGui::Begin("Console", &visible, ImGuiWindowFlags_NoScrollbar))
        {
            if (ImGui::BeginTabBar("Tabs"))
            {
                std::int32_t currIndex = 0;
                std::int32_t tabFlags = (currIndex == tabIndex) ? ImGuiTabItemFlags_SetSelected : 0;

                //console
                if (ImGui::BeginTabItem("Console", nullptr, tabFlags))
                {
                    ImGui::BeginChild("ScrollingRegion", ImVec2(0, -ImGui::GetFrameHeightWithSpacing()), false/*, ImGuiWindowFlags_HorizontalScrollbar*/);
                    static bool scrollToEnd = false;

                    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4, 1));
                    for (const auto& [str, colour] : buffer)
                    {
                        ImGui::PushStyleColor(ImGuiCol_Text, colour);
                        ImGui::TextWrapped("%s", str.c_str());
                        ImGui::PopStyleColor();
                    }
                    ImGui::PopStyleVar();

                    if (scrollToEnd ||
                        ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
                    {
                        ImGui::SetScrollHereY(1.0f);
                        scrollToEnd = false;
                    }
                    ImGui::EndChild();

                    ImGui::Separator();

                    ImGui::PushItemWidth(620.f);

                    bool focus = false;
                    if ((focus = ImGui::InputText(" ", input, MAX_INPUT_CHARS,
                        ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackCompletion | ImGuiInputTextFlags_CallbackHistory,
                        &textEditCallback)))
                    {
                        scrollToEnd = true;
                        doCommand(input);
                    }

                    ImGui::PopItemWidth();

                    ImGui::SetItemDefaultFocus();
                    if (focus || ImGui::IsItemHovered()
                        || (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)
                            && !ImGui::IsAnyItemActive() && !ImGui::IsMouseClicked(0)))
                    {
                        ImGui::SetKeyboardFocusHere(-1);
                    }

                    ImGui::EndTabItem();
                }

                currIndex++;
                tabFlags = (currIndex == tabIndex) ? ImGuiTabItemFlags_SetSelected : 0;

                //video options
                if (ImGui::BeginTabItem("Video", nullptr, tabFlags))
                {
                    if (ImGui::BeginCombo("Resolution", resolutionData[currentResolution].label.c_str()))
                    {
                        for (auto n = 0u; n < resolutionData.size(); ++n)
                        {
                            const bool selected = (currentResolution == n);
                            if (ImGui::Selectable(resolutionData[n].label.c_str(), selected))
                            {
                                currentResolution = n;
                            }

                            if (selected)
                            {
                                ImGui::SetItemDefaultFocus();
                            }
                        }
                        ImGui::EndCombo();
                    }

                    static bool fullScreen = App::getWindow().isFullscreen();
                    ImGui::Checkbox("Full Screen", &fullScreen);
                    ShowHelpMarker("Maximises the window when the window is set to resizable. Shortcut: F11 or Alt+Enter");

                    bool exclusive = App::getWindow().getExclusiveFullscreen();
                    if (ImGui::Checkbox("Exclusive Full Screen", &exclusive))
                    {
                        App::getWindow().setExclusiveFullscreen(exclusive);
                    }
                    ShowHelpMarker("Ignored when the window is set to resizable");

                    bool vsync = App::getWindow().getVsyncEnabled();
                    if (ImGui::Checkbox("Vsync", &vsync))
                    {
                        App::getWindow().setVsyncEnabled(vsync);
                    }

                    /*float frameLimit = 1.f / App::getWindow().getFramerateLimit();
                    if (ImGui::InputFloat("Frame Limit", &frameLimit))
                    {
                        frameLimit = std::clamp(frameLimit, 0.f, 1000.f);
                        App::getWindow().setFramerateLimit(frameLimit);
                    }*/
                    std::int32_t v = MaxFrames * 60;
                    const auto flags = vsync ? ImGuiInputTextFlags_ReadOnly : 0;
                    ImGui::SetNextItemWidth(120.f);
                    if (ImGui::InputInt("Frame Limit (Applied when VSync is disabled)", &v, 60, 120, flags))
                    {
                        v = std::clamp(v, 60, 1200);
                        MaxFrames = v / 60;
                    }

                    bool aa = App::getWindow().getMultisamplingEnabled();
                    if (ImGui::Checkbox("Multisampling", &aa))
                    {
                        App::getWindow().setMultisamplingEnabled(aa);
                    }
                    ImGui::SameLine();
                    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyle().Colors[ImGuiCol_TextDisabled]);
                    ImGui::Text("Note: not all platforms support this. Doesn't affect post processes or RenderTextures.");
                    ImGui::PopStyleColor();

                    if (ImGui::Button("Apply", { 50.f, 20.f }))
                    {
                        //apply settings
                        if (fullScreen != App::getWindow().isFullscreen())
                        {
                            App::getWindow().setFullscreen(fullScreen);
                        }
                        else
                        {
                            App::getWindow().setSize(resolutionData[currentResolution].size);
                        }
                    }
                    ImGui::EndTabItem();
                }

                currIndex++;
                tabFlags = (currIndex == tabIndex) ? ImGuiTabItemFlags_SetSelected : 0;

                //audio
                if (ImGui::BeginTabItem("Audio", nullptr, tabFlags))
                {
                    ImGui::Text("NOTE: only AudioSystem sounds are affected.");

                    static float maxVol = AudioMixer::getMasterVolume();
                    ImGui::SliderFloat("Master", &maxVol, 0.f, 1.f);
                    AudioMixer::setMasterVolume(maxVol);

                    static std::array<float, AudioMixer::MaxChannels> channelVol;
                    for (auto i = 0u; i < AudioMixer::MaxChannels; ++i)
                    {
                        channelVol[i] = AudioMixer::getVolume(i);
                        if (ImGui::SliderFloat(AudioMixer::getLabel(i).c_str(), &channelVol[i], 0.f, 1.f))
                        {
                            AudioMixer::setVolume(channelVol[i], i);
                        }
                    }
                    ImGui::EndTabItem();
                }

                currIndex++;
                tabFlags = (currIndex == tabIndex) ? ImGuiTabItemFlags_SetSelected : 0;

                //stats
                if (ImGui::BeginTabItem("Stats", nullptr, tabFlags))
                {
                    const auto fpsUncapped = 1.f / m_avgFrameTime;

                    static float minUncappedFps = std::numeric_limits<float>::max();
                    static float maxUncappedFps = 0.f;

                    if (fpsUncapped < minUncappedFps) minUncappedFps = fpsUncapped;
                    if (fpsUncapped > maxUncappedFps) maxUncappedFps = fpsUncapped;

                    static std::int32_t minCappedFps = std::numeric_limits<std::int32_t>::max();
                    static std::int32_t maxCappedFps = 0;

                    if (m_displayedFrames < minCappedFps) minCappedFps = m_displayedFrames;
                    if (m_displayedFrames > maxCappedFps) maxCappedFps = m_displayedFrames;

                    static constexpr float Timestep = 1.f / 60.f;
                    ImGui::Text("Average update time %.2fms (%.2f%% of timestep)", m_avgUpdateTime * 1000.f, (m_avgUpdateTime / Timestep) * 100.f);

                    //ImGui::Text("Application average %.3f ms/frame (%.1f FPS)", 1000.f / ImGui::GetIO().Framerate, ImGui::GetIO().Framerate);
                    ImGui::Text("Average render time: %.2f ms", m_avgFrameTime * 1000.f);
                    ImGui::Text("%.3f FPS (Uncapped) Min: %.3f Max: %.3f", fpsUncapped, minUncappedFps, maxUncappedFps);
                    ImGui::SameLine();
                    if (ImGui::Button("Reset##1"))
                    {
                        minUncappedFps = std::numeric_limits<float>::max();
                        maxUncappedFps = 0.f;
                    }

                    ImGui::Text("%d FPS (Capped) Min: %d Max: %d", m_displayedFrames, minCappedFps, maxCappedFps);
                    ImGui::SameLine();
                    if (ImGui::Button("Reset##2"))
                    {
                        minCappedFps = std::numeric_limits<std::int32_t>::max();
                        maxCappedFps = 0;
                    }
                    
                    ImGui::Checkbox("Show Stat Overlay (Ctrl+F1)", &m_showOverlay);
                    static const std::vector<std::string> Corners = { "Top Left", "Top Right", "Bottom Left", "Bottom Right" };
                    ImGui::SetNextItemWidth(120.f);
                    if (ImGui::BeginCombo("Position", Corners[m_overlayCorner].c_str()))
                    {
                        for (auto i = 0u; i < Corners.size(); ++i)
                        {
                            const bool selected = (i == static_cast<std::uint32_t>(m_overlayCorner));
                            if (ImGui::Selectable(Corners[i].c_str(), false))
                            {
                                m_overlayCorner = i;
                            }

                            if (selected)
                            {
                                ImGui::SetItemDefaultFocus();
                            }
                        }
                        ImGui::EndCombo();
                    }
                    static const std::vector<std::string> Levels = { "0","1","2" };
                    ImGui::SetNextItemWidth(120.f);
                    if (ImGui::BeginCombo("Detail Level (Ctrl+1 - 3)", Levels[m_overlayLevel].c_str()))
                    {
                        for (auto i = 0u; i < Levels.size(); ++i)
                        {
                            const bool selected = (i == static_cast<std::int32_t>(m_overlayLevel));
                            if (ImGui::Selectable(Levels[i].c_str(), false))
                            {
                                m_overlayLevel = i;
                            }

                            if (selected)
                            {
                                ImGui::SetItemDefaultFocus();
                            }
                        }
                        ImGui::EndCombo();
                    }
                    
                    ImGui::NewLine();

                    for (const auto& [f, _] : m_statFuncs)
                    {
                        f();
                    }
                    ImGui::EndTabItem();
                }

                //display registered tabs
                for (const auto& tab : m_consoleTabs)
                {
                    currIndex++;
                    tabFlags = (currIndex == tabIndex) ? ImGuiTabItemFlags_SetSelected : 0;

                    const auto& [name, func, c] = tab;
                    if (ImGui::BeginTabItem(name.c_str(), nullptr, tabFlags))
                    {
                        func();
                        ImGui::EndTabItem();
                    }
                }

                tabIndex = -1;
                ImGui::EndTabBar();
            }
        }

        ImGui::End();
    }
    else
    {
        //read current active values
        const auto& size = App::getWindow().getSize();
        for (auto i = 0u; i < resolutionData.size(); ++i)
        {
            if (resolutionData[i].size.x == size.x && resolutionData[i].size.y == size.y)
            {
                currentResolution = i;
                break;
            }
        }

        currentResolution = std::clamp(currentResolution, 0, static_cast<std::int32_t>(resolutionData.size() - 1));
        return;
    }

    //separate clause - this may have been changed by closing the window
    if (!visible)
    {
        App::getInstance().saveSettings();
        auto* msg = App::getInstance().getMessageBus().post<Message::ConsoleEvent>(Message::ConsoleMessage);
        msg->type = Message::ConsoleEvent::Closed;
    }
}

void Console::addStats(const std::function<void()>& f, const GuiClient* c)
{
    m_statFuncs.emplace_back(std::make_pair(f, c));
}

void Console::removeStats(const GuiClient* c)
{
    if (m_statFuncs.empty())
    {
        return;
    }

    m_statFuncs.erase(std::remove_if(m_statFuncs.begin(), m_statFuncs.end(),
        [c](const StatFunc& s)
        {
            return s.second == c;
        }), m_statFuncs.end());
}

void Console::addConsoleTab(const std::string& name, const std::function<void()>& f, const GuiClient* c)
{
    m_consoleTabs.emplace_back(std::make_tuple(name, f, c));
}

void Console::removeConsoleTab(const GuiClient* c)
{
    if (m_consoleTabs.empty()) return;

    m_consoleTabs.erase(std::remove_if(std::begin(m_consoleTabs),
        std::end(m_consoleTabs),
        [c](const ConsoleTab& tab)
        {
            const auto& [name, f, p] = tab;
            return c == p;
        }), std::end(m_consoleTabs));
}

void Console::init()
{
    //testing auto-complete
    Commands.push_back("HELP");
    Commands.push_back("HISTORY");
    Commands.push_back("CLEAR");
    Commands.push_back("CLASSIFY");

    refreshResolutionList();

    //------default commands------//
    //list all available commands to the console
    addCommand("help",
        [](const std::string&)
    {
        std::vector<std::string> cmdNames;

        Console::print("Available Commands:");
        for (const auto& [c, _] : commands)
        {
            cmdNames.push_back(c);
        }
        std::sort(cmdNames.begin(), cmdNames.end());
        for (const auto& n : cmdNames)
        {
            Console::print(n);
        }
        Console::print("-------------------");

        cmdNames.clear();
        Console::print("Available Variables:");
        const auto& objects = convars.getObjects();
        for (const auto& o : objects)
        {
            std::string str = o.getName();
            const auto& properties = o.getProperties();
            for (const auto& p : properties)
            {
                if (p.getName() == "help")
                {
                    str += " - " + p.getValue<std::string>();
                }
            }
            cmdNames.push_back(str);
        }
        std::sort(cmdNames.begin(), cmdNames.end());
        for (const auto& n : cmdNames)
        {
            Console::print(n);
        }
    });

    //search for a command
    addCommand("find",
        [](const std::string& param)
    {
        if (param.empty())
        {
            Console::print("Usage: find <command> where <command> is the name or part of the name of a command to find");
        }
        else
        {           
            auto term = param;
            std::size_t p = term.find_first_of(" ");
            if (p != std::string::npos)
            {
                term = term.substr(0, p);
            }
            auto searchterm = term;
            auto len = term.size();

            std::vector<std::string> results;
            while (len > 0)
            {
                for (const auto& c : commands)
                {
                    if (c.first.find(term) != std::string::npos
                        && std::find(results.begin(), results.end(), c.first) == results.end())
                    {
                        results.push_back(c.first);
                    }
                }
                term = term.substr(0, len--);
            }

            if (!results.empty())
            {
                Console::print("Results for: " + searchterm);
                for (const auto& str : results)
                {
                    Console::print(str);
                }
            }
            else
            {
                Console::print("No results for: " + searchterm);
            }
        }
    });

#ifdef CRO_DEBUG_
    //shows the imgui debug window
    addCommand("r_drawDemoWindow",
        [](const std::string& param) 
        {
            if (param == "0")
            {
                showDemoWindow = false;
            }
            else if (param == "1")
            {
                showDemoWindow = true;
            }
            else
            {
                print("Usage: r_drawDemoWindow <0|1>. Toggles visibility of ImGui demo window.");
            }
        });
#endif

    //opens the screenshot directory
    addCommand("show_screenshots",
        [](const std::string&)
        {
            const auto outPath = cro::App::getInstance().getPreferencePath() / "screenshots";
            //std::replace(outPath.begin(), outPath.end(), '\\', '/');

            if (!cro::FileSystem::directoryExists(outPath))
            {
                cro::FileSystem::createDirectory(outPath);
            }

            cro::Util::String::parseURL(U8PATH_CAST(outPath));
        });

    //quits
    addCommand("quit",
        [](const std::string&)
    {
        App::quit();
    });

    //loads any convars which may have been saved
    convars.loadFromFile(App::getPreferencePath() / convarName, false);
    //TODO execute callback for each to make sure values are applied (? can always add a command which executes something while updating value)
}

void Console::finalise()
{
    //TODO if we add anything else here make sure
    //to modify setConvarValue as it calls this to
    //update the file with new values.
    convars.saveToFile(App::getPreferencePath() / convarName);
}

void Console::refreshResolutionList()
{
    const auto& resolutions = App::getWindow().getAvailableResolutions();
    resolutionData.clear();

    for (auto r = resolutions.crbegin(); r != resolutions.crend(); ++r)
    {
        const std::string width = std::to_string(r->x);
        const std::string height = std::to_string(r->y);

        auto& res = resolutionData.emplace_back();
        res.label = width + " x " + height;
        res.size = *r;
    }
}

void Console::updateAverageUpdateTime(float ft)
{
    static constexpr float alpha = 0.2f;
    static constexpr float alphaInv = 1.f - alpha;
    m_avgUpdateTime = (alpha * ft) + alphaInv * m_avgUpdateTime;
    //m_avgUpdateTime = ft;
}

void Console::updateAverageRenderTime(float ft)
{
    static constexpr float alpha = 0.2f;
    static constexpr float alphaInv = 1.f - alpha;
    m_avgFrameTime = (alpha * ft) + alphaInv * m_avgFrameTime;
}

ConfigFile& Console::getConvars()
{
    return convars;
}

int textEditCallback(ImGuiInputTextCallbackData* data)
{
    //use this to scroll up and down through command history
    //TODO create an auto complete thinger

    switch (data->EventFlag)
    {
    default: break;
    case ImGuiInputTextFlags_CallbackCompletion:
    {
        //// Example of TEXT COMPLETION

        //// Locate beginning of current word
        //const char* word_end = data->Buf + data->CursorPos;
        //const char* word_start = word_end;
        //while (word_start > data->Buf)
        //{
        //    const char c = word_start[-1];
        //    if (c == ' ' || c == '\t' || c == ',' || c == ';')
        //        break;
        //    word_start--;
        //}

        //// Build a list of candidates
        //ImVector<const char*> candidates;
        //for (int i = 0; i < Commands.Size; i++)
        //{
        //    if (Strnicmp(Commands[i], word_start, (int)(word_end - word_start)) == 0)
        //    {
        //        candidates.push_back(Commands[i]);
        //    }
        //}

        //if (candidates.Size == 0)
        //{
        //    // No match
        //    //AddLog("No match for \"%.*s\"!\n", (int)(word_end - word_start), word_start);
        //}
        //else if (candidates.Size == 1)
        //{
        //    // Single match. Delete the beginning of the word and replace it entirely so we've got nice casing.
        //    data->DeleteChars((int)(word_start - data->Buf), (int)(word_end - word_start));
        //    data->InsertChars(data->CursorPos, candidates[0]);
        //    data->InsertChars(data->CursorPos, " ");
        //}
        //else
        //{
        //    // Multiple matches. Complete as much as we can..
        //    // So inputing "C"+Tab will complete to "CL" then display "CLEAR" and "CLASSIFY" as matches.
        //    int match_len = (int)(word_end - word_start);
        //    for (;;)
        //    {
        //        int c = 0;
        //        bool all_candidates_matches = true;
        //        for (int i = 0; i < candidates.Size && all_candidates_matches; i++)
        //            if (i == 0)
        //                c = toupper(candidates[i][match_len]);
        //            else if (c == 0 || c != toupper(candidates[i][match_len]))
        //                all_candidates_matches = false;
        //        if (!all_candidates_matches)
        //            break;
        //        match_len++;
        //    }

        //    if (match_len > 0)
        //    {
        //        data->DeleteChars((int)(word_start - data->Buf), (int)(word_end - word_start));
        //        data->InsertChars(data->CursorPos, candidates[0], candidates[0] + match_len);
        //    }

        //    // List matches
        //    /*AddLog("Possible matches:\n");
        //    for (int i = 0; i < candidates.Size; i++)
        //        AddLog("- %s\n", candidates[i]);*/
        //}

        break;
    }
    case ImGuiInputTextFlags_CallbackHistory:
    {
        const int prev_history_pos = historyIndex;
        if (data->EventKey == ImGuiKey_UpArrow)
        {
            if (historyIndex == -1)
            {
                historyIndex = static_cast<std::int32_t>(history.size()) - 1;
            }
            else if (historyIndex > 0)
            {
                historyIndex--;
            }
        }
        else if (data->EventKey == ImGuiKey_DownArrow)
        {
            if (historyIndex != -1)
            {
                if (++historyIndex >= history.size())
                {
                    historyIndex = -1;
                }
            }
        }

        //a better implementation would preserve the data on the current input line along with cursor position.
        if (prev_history_pos != historyIndex)
        {
            data->CursorPos = data->SelectionStart = data->SelectionEnd = data->BufTextLen =
                (int)snprintf(data->Buf, (size_t)data->BufSize, "%s", (historyIndex >= 0) ? std::next(history.begin(), historyIndex)->c_str() : "");
            data->BufDirty = true;
        }
    }
    break;
    }

    return 0;
}