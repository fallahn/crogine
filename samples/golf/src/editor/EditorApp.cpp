/*-----------------------------------------------------------------------

Matt Marchant 2022 - 2026
http://trederia.blogspot.com

Super Video Golf - zlib licence.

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

#include "BillboardState.hpp"
#include "BushState.hpp"
#include "CourseState.hpp"
#include "EditorApp.hpp"
#include "HoleState.hpp"
#include "SkyboxState.hpp"
#include "../Colordome-32.hpp"
#include "../icon.hpp"
#include "../ImTheme.hpp"
#include "../StateIDs.hpp"
#include "../golf/CommonConsts.hpp"

#include <crogine/core/Clock.hpp>

namespace
{
#include "../golf/shaders/ShaderIncludes.inl"
}

EditorApp::EditorApp()
    : cro::App  (SDL_WINDOW_RESIZABLE),
    m_stateStack        ({*this, getWindow()}),
    m_gizmoPreviousState(false)
{
    setApplicationStrings("Trederia", "golf_editor");
}

//public
void EditorApp::handleEvent(const cro::Event& evt)
{
    if (evt.type == SDL_EVENT_KEY_UP)
    {
        switch (evt.key.key)
        {
        default: break;
#ifdef CRO_DEBUG_
        case SDLK_ESCAPE:
        case SDLK_AC_BACK:
            App::quit();
#endif
            break;
        }
    }
    
    m_stateStack.handleEvent(evt);
}

void EditorApp::handleMessage(const cro::Message& msg)
{
    switch (msg.id)
    {
    default: break;
    case cro::Message::ConsoleMessage:
    {
        const auto& data = msg.getData<cro::Message::ConsoleEvent>();
        if (data.type == cro::Message::ConsoleEvent::LinePrinted)
        {
            switch (data.level)
            {
            default:
            case cro::Message::ConsoleEvent::Info:
                m_projectData->projectSettings.messageColour = { 0.f,1.f,0.f,1.f };
                break;
            case cro::Message::ConsoleEvent::Warning:
                m_projectData->projectSettings.messageColour = { 1.f,0.5f,0.f,1.f };
                break;
            case cro::Message::ConsoleEvent::Error:
                m_projectData->projectSettings.messageColour = { 1.f,0.f,0.f,1.f };
                break;
            }
        }
    }
    break;
    }

    m_stateStack.handleMessage(msg);
}

void EditorApp::simulate(float dt)
{
    m_projectData->projectSettings.messageColour.w = 1.f;
    m_projectData->projectSettings.messageColour.x = std::min(m_projectData->projectSettings.messageColour.x + dt, 1.f);
    m_projectData->projectSettings.messageColour.y = std::min(m_projectData->projectSettings.messageColour.y + dt, 1.f);
    m_projectData->projectSettings.messageColour.z = std::min(m_projectData->projectSettings.messageColour.z + dt, 1.f);

    //tracks begin / end events for gizmo so we can track things like undo stack
    if (!m_gizmoPreviousState && ImGuizmo::IsUsing())
    {
        postMessage<cro::Message::UIEvent>(cro::Message::UIMessage)->type = cro::Message::UIEvent::GizmoBegin;
        m_gizmoPreviousState = true;
    }
    else if (m_gizmoPreviousState && !ImGuizmo::IsUsing())
    {
        postMessage<cro::Message::UIEvent>(cro::Message::UIMessage)->type = cro::Message::UIEvent::GizmoEnd;
        m_gizmoPreviousState = false;
    }

    m_stateStack.simulate(dt);
}

void EditorApp::preRender()
{
    m_stateStack.preRender();
}

void EditorApp::render()
{
    m_stateStack.render();
}

bool EditorApp::initialise()
{
    getWindow().setIcon(icon);

    //check mount directories
    cro::ConfigFile mntCfg;
    if (mntCfg.loadFromFile("assets/mount.cfg"))
    {
        for (const auto& obj : mntCfg.getObjects())
        {
            if (obj.getName() == "resource")
            {
                std::filesystem::path file;
                std::filesystem::path path;

                for (const auto& prop : obj.getProperties())
                {
                    const auto& name = prop.getName();
                    if (name == "file")
                    {
                        file = prop.getValue<std::filesystem::path>();
                    }
                    else if (name == "mount_point")
                    {
                        path = prop.getValue<std::filesystem::path>();
                    }
                }

                if (!file.empty())
                {
                    cro::IOResource::addPath(path / file, path);
                }
            }
        }
    }
    else
    {
        //mount the filesystem directly
        const auto p = std::filesystem::current_path() / "assets";
        cro::IOResource::addPath(p, std::filesystem::path());
    }

    //TODO set a more appropriate theme - but bear in mind that
    //this func also sets things like fonts.
    applyImGuiStyle(m_sharedData);

    const auto borderColour = CD32::Colours[CD32::TanDarkest].getVec4() * 0.8f;
    ImGuiStyle& style = ImGui::GetStyle();
    style.FrameRounding = 1.f;
    style.ScrollbarRounding = 1.f;
    style.WindowRounding = 1.f;
    style.Colors[ImGuiCol_Border] = ImVec4(borderColour.r, borderColour.g, borderColour.b, 1.f);
    
    //ImGui::GetIO().FontDefault = ImGui::GetIO().Fonts->AddFontFromFileTTF("assets/golf/fonts/HP_100LX.ttf", 12.f);


    //applyEgaStyle();

    cro::AudioMixer::setLabel("Menu Music", MixerChannel::Music);
    cro::AudioMixer::setLabel("Effects", MixerChannel::Effects);
    cro::AudioMixer::setLabel("Menu", MixerChannel::Menu);
    cro::AudioMixer::setLabel("Voices", MixerChannel::Voice);
    cro::AudioMixer::setLabel("Vehicles", MixerChannel::Vehicles);
    cro::AudioMixer::setLabel("Environment", MixerChannel::Environment);
    cro::AudioMixer::setLabel("Game Music", MixerChannel::UserMusic);
    cro::AudioMixer::setLabel("Text To Speech", MixerChannel::TextToSpeech);

    m_sharedMaterials = std::make_unique<SharedMaterialData>();
    m_projectData = std::make_unique<SharedProjectData>();

    m_stateStack.registerState<BillboardState>(StateID::EditorBillboard, *m_projectData);
    m_stateStack.registerState<BushState>(StateID::EditorBush, m_sharedData, *m_projectData);
    m_stateStack.registerState<CourseState>(StateID::EditorCourse, *m_sharedMaterials, *m_projectData);
    m_stateStack.registerState<HoleState>(StateID::EditorHole, *m_sharedMaterials, *m_projectData);
    m_stateStack.registerState<SkyboxState>(StateID::EditorSkybox, *m_sharedMaterials, *m_projectData);



    m_stateStack.pushState(StateID::EditorCourse);

    return true;
}

void EditorApp::finalise()
{
    m_stateStack.clearStates();
    m_stateStack.simulate(0.f);

    m_projectData.reset();
    m_sharedMaterials.reset();
    m_sharedData.sharedResources.reset();
}