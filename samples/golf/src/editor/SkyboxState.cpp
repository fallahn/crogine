/*-----------------------------------------------------------------------

Matt Marchant 2026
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

#include "SkyboxState.hpp"
#include "SharedMaterialData.hpp"
#include "EditorUtils.hpp"

#include <crogine/gui/Gui.hpp>

#include <crogine/ecs/components/Camera.hpp>
#include <crogine/ecs/components/Transform.hpp>
#include <crogine/ecs/components/Callback.hpp>
#include <crogine/ecs/components/Drawable2D.hpp>
#include <crogine/ecs/components/Sprite.hpp>

#include <crogine/ecs/systems/CameraSystem.hpp>
#include <crogine/ecs/systems/CallbackSystem.hpp>
#include <crogine/ecs/systems/ModelRenderer.hpp>
#include <crogine/ecs/systems/SpriteSystem2D.hpp>
#include <crogine/ecs/systems/RenderSystem2D.hpp>

#include <crogine/util/Constants.hpp>

SkyboxState::SkyboxState(cro::StateStack& stack, cro::State::Context context, SharedMaterialData& sm, const ProjectSettings& ps)
    : cro::State        (stack, context),
    m_sharedMaterials   (sm),
    m_gameScene         (context.appInstance.getMessageBus()),
    //m_uiScene           (context.appInstance.getMessageBus()),
    m_resources         (sm.sharedResources),
    m_projectSettings   (ps)
{
    context.mainWindow.loadResources([this]() {
        addSystems();
        loadAssets();
        createScene();
        createUI();
    });
}

//public
bool SkyboxState::handleEvent(const cro::Event& evt)
{
    //handle hotkey/shortcuts here
    if (evt.type == SDL_EVENT_KEY_DOWN)
    {
        if (evt.key.mod & SDL_KMOD_CTRL)
        {
            switch (evt.key.key)
            {
            default: break;
            case SDLK_S:
                //saveFiles();
                break;
            case SDLK_W:
                //confirmAndSave();
                requestStackPop();
                break;
            }
        }
        /*else if (evt.key.mod & SDL_KMOD_SHIFT)
        {
            switch (evt.key.key)
            {
            default:break;
            case SDLK_LEFT:
                resizeBillboard(glm::vec2(-1.f, 0.f));
                break;
            case SDLK_RIGHT:
                resizeBillboard(glm::vec2(1.f, 0.f));
                break;
            case SDLK_UP:
                resizeBillboard(glm::vec2(0.f, 1.f));
                break;
            case SDLK_DOWN:
                resizeBillboard(glm::vec2(0.f, -1.f));
                break;
            }
        }
        else
        {
            switch (evt.key.key)
            {
            default:break;
            case SDLK_LEFT:
                nudgeBillboard(glm::vec2(-1.f, 0.f));
                break;
            case SDLK_RIGHT:
                nudgeBillboard(glm::vec2(1.f, 0.f));
                break;
            case SDLK_UP:
                nudgeBillboard(glm::vec2(0.f, 1.f));
                break;
            case SDLK_DOWN:
                nudgeBillboard(glm::vec2(0.f, -1.f));
                break;
            }
        }*/
    }

    if (ImGui::GetIO().WantCaptureMouse || ImGui::GetIO().WantCaptureKeyboard)
    {
        return true;
    }

    switch (evt.type)
    {
    default: break;
    case SDL_EVENT_QUIT:
        //confirmAndSave();
        

        //hand this to the base state to
        //confirm saving first
        return true;
    }

    m_gameScene.forwardEvent(evt);
    //m_uiScene.forwardEvent(evt);
    return true;
}

void SkyboxState::handleMessage(const cro::Message& msg)
{
    m_gameScene.forwardMessage(msg);
    //m_uiScene.forwardMessage(msg);
}

bool SkyboxState::simulate(float dt)
{
    m_gameScene.simulate(dt);
    //m_uiScene.simulate(dt);
    return true;
}

void SkyboxState::preRender()
{
    m_gameScene.preRender();
}

void SkyboxState::render()
{
    m_gameScene.render();
    //m_uiScene.render();
}

//private
void SkyboxState::addSystems()
{
    auto& mb = getContext().appInstance.getMessageBus();
    m_gameScene.addSystem<cro::CallbackSystem>(mb);
    m_gameScene.addSystem<cro::CameraSystem>(mb);
    m_gameScene.addSystem<cro::ModelRenderer>(mb);

    //m_uiScene.addSystem<cro::SpriteSystem2D>(mb);
    //m_uiScene.addSystem<cro::CameraSystem>(mb);
    //m_uiScene.addSystem<cro::RenderSystem2D>(mb);
}

void SkyboxState::loadAssets()
{
}

void SkyboxState::createScene()
{
    auto resize = [](cro::Camera& cam)
    {
        glm::vec2 size(cro::App::getWindow().getSize());
        cam.viewport = { 0.f, 0.f, 1.f, 1.f };
        cam.setPerspective(70.f * cro::Util::Const::degToRad, size.x / size.y, 0.1f, 10.f);
    };

    auto& cam = m_gameScene.getActiveCamera().getComponent<cro::Camera>();
    cam.resizeCallback = resize;
    resize(cam);

    m_gameScene.getActiveCamera().getComponent<cro::Transform>().setPosition({ 0.f, 0.8f, 2.f });
}

void SkyboxState::createUI()
{
    //auto resize = [](cro::Camera& cam)
    //{
    //    glm::vec2 size(cro::App::getWindow().getSize());
    //    cam.viewport = {0.f, 0.f, 1.f, 1.f};
    //    cam.setOrthographic(0.f, size.x, 0.f, size.y, -0.1f, 10.f);
    //};

    //auto& cam = m_uiScene.getActiveCamera().getComponent<cro::Camera>();
    //cam.resizeCallback = resize;
    //resize(cam);

    registerWindow([this]()
        {
            drawMenuBar();
            drawInfoBar(m_projectSettings.messageColour);
        });
}