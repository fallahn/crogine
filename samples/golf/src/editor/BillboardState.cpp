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

#include "BillboardState.hpp"
#include "EditorUtils.hpp"
#include "SharedMaterialData.hpp"
#include "../golf/SharedStateData.hpp"

#include <crogine/ecs/components/Camera.hpp>
#include <crogine/ecs/components/Transform.hpp>
#include <crogine/ecs/components/Callback.hpp>
#include <crogine/ecs/components/Drawable2D.hpp>
#include <crogine/ecs/components/Sprite.hpp>

#include <crogine/ecs/systems/CameraSystem.hpp>
#include <crogine/ecs/systems/CallbackSystem.hpp>
#include <crogine/ecs/systems/SpriteSystem2D.hpp>
#include <crogine/ecs/systems/RenderSystem2D.hpp>

#include <crogine/util/Constants.hpp>

BillboardState::BillboardState(cro::StateStack& stack, cro::State::Context context, SharedMaterialData& sm, const ProjectSettings& ps)
    : cro::State        (stack, context),
    m_sharedMaterials   (sm),
    m_projectSettings   (ps),
    m_uiScene           (context.appInstance.getMessageBus()),
    m_resources         (sm.sharedResources)
{
    cro::App::getWindow().setTitle("Super Video Golf - Billboard Editor (" + ps.name + ")");

    context.mainWindow.loadResources([this]() {
        addSystems();
        loadAssets();
        createScene();
        createUI();
    });
}

//public
bool BillboardState::handleEvent(const cro::Event& evt)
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
                saveFiles();
                break;
            case SDLK_W:
                confirmAndSave();
                break;
            }
        }
        /*else if (evt.key.mod & SDL_KMOD_SHIFT)
        {

        }*/
    }

    if (ImGui::GetIO().WantCaptureMouse || ImGui::GetIO().WantCaptureKeyboard)
    {
        return true;
    }

    if (evt.type == SDL_EVENT_QUIT)
    {
        //handle this to the base state to
        //confirm saving first
        return true;
    }

    //if (evt.type == SDL_EVENT_KEY_DOWN)
    //{
    //    switch (evt.key.key)
    //    {
    //    default: break;
    //    case SDLK_BACKSPACE:
    //    case SDLK_ESCAPE:
    //        confirmAndSave();
    //        break;
    //    }
    //}

    m_uiScene.forwardEvent(evt);
    return false;
}

void BillboardState::handleMessage(const cro::Message& msg)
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
                m_messageColour = { 0.f,1.f,0.f,1.f };
                break;
            case cro::Message::ConsoleEvent::Warning:
                m_messageColour = { 1.f,0.5f,0.f,1.f };
                break;
            case cro::Message::ConsoleEvent::Error:
                m_messageColour = { 1.f,0.f,0.f,1.f };
                break;
            }
        }
    }
    break;
    }

    m_uiScene.forwardMessage(msg);
}

bool BillboardState::simulate(float dt)
{
    //TODO refactor this to stop duplication across so many states
    m_messageColour.w = 1.f;
    m_messageColour.x = std::min(m_messageColour.x + dt, 1.f);
    m_messageColour.y = std::min(m_messageColour.y + dt, 1.f);
    m_messageColour.z = std::min(m_messageColour.z + dt, 1.f);

    m_uiScene.simulate(dt);
    return false;
}

void BillboardState::preRender()
{
    //m_uiScene.preRender();
}

void BillboardState::render()
{
    m_uiScene.render();
}

//private
void BillboardState::addSystems()
{
    auto& mb = getContext().appInstance.getMessageBus();

    m_uiScene.addSystem<cro::SpriteSystem2D>(mb);
    m_uiScene.addSystem<cro::CameraSystem>(mb);
    m_uiScene.addSystem<cro::RenderSystem2D>(mb);
}

void BillboardState::loadAssets()
{
    //TODO we probablt don't want shared resources
    //else replacing the texture won't work without flushing.
    std::filesystem::path path = m_projectSettings.workingDirectory / "golf/sprites" / m_projectSettings.id;
    path.replace_extension(".spt");

    if (!m_spriteSheet.loadFromFile(path, m_resources.textures))
    {
        createDefaultSprites(m_spriteSheet);
    }

    path = m_projectSettings.workingDirectory / "golf/sprites" / (m_projectSettings.id + "_low");
    path.replace_extension(".spt");

    if (!m_spriteSheetLow.loadFromFile(path, m_resources.textures))
    {
        createDefaultSprites(m_spriteSheetLow);
    }
}

void BillboardState::createScene()
{

    auto resize = [](cro::Camera& cam)
    {
        glm::vec2 size(cro::App::getWindow().getSize());
        cam.viewport = {0.f, 0.f, 1.f, 1.f};
        cam.setOrthographic(0.f, size.x, 0.f, size.y, -0.1f, 10.f);
    };

    auto& cam = m_uiScene.getActiveCamera().getComponent<cro::Camera>();
    cam.resizeCallback = resize;
    resize(cam);
}

void BillboardState::createUI()
{
    registerWindow([this]()
        {
            drawMenuBar();
            drawInfoBar(m_messageColour);
            drawSidePanel();
        });
}
void BillboardState::createDefaultSprites(cro::SpriteSheet& target)
{

}

void BillboardState::confirmAndSave()
{
    if (cro::FileSystem::showMessageBox("Confirm", "Do you wish to save the current billboards?", cro::FileSystem::ButtonType::YesNo))
    {
        saveFiles();
    }
    requestStackPop();
}

void BillboardState::saveFiles()
{

}