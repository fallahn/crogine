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

#include "EditorUtils.hpp"
#include "SharedMaterialData.hpp"
#include "SharedProjectData.hpp"
#include "SkyboxState.hpp"

#include <crogine/gui/Gui.hpp>

#include <crogine/ecs/components/Callback.hpp>
#include <crogine/ecs/components/Camera.hpp>
#include <crogine/ecs/components/Drawable2D.hpp>
#include <crogine/ecs/components/Sprite.hpp>
#include <crogine/ecs/components/Transform.hpp>

#include <crogine/ecs/systems/CallbackSystem.hpp>
#include <crogine/ecs/systems/CameraSystem.hpp>
#include <crogine/ecs/systems/ModelRenderer.hpp>
#include <crogine/ecs/systems/RenderSystem2D.hpp>
#include <crogine/ecs/systems/SpriteSystem2D.hpp>

#include <crogine/util/Constants.hpp>

SkyboxState::SkyboxState(cro::StateStack& stack, cro::State::Context context, SharedMaterialData& sm, SharedProjectData& ps)
    : cro::State        (stack, context),
    m_sharedMaterials   (sm),
    m_gameScene         (context.appInstance.getMessageBus()),
    m_resources         (sm.sharedResources),
    m_projectSettings   (ps.projectSettings),
    m_helpWindow        (ps.helpWindow),
    m_skyMid            (cro::Colour::White),
    m_skyTop            (cro::Colour::CornflowerBlue)
{
    cro::App::getWindow().setTitle("Super Video Golf - Skybox Editor (" + ps.projectSettings.name + ")");
    cro::App::getInstance().setClearColour(cro::Colour::CornflowerBlue);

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
                saveSkyboxFile();
                break;
            case SDLK_W:
                confirmAndSave();
                requestStackPop();
                break;
            case SDLK_H:
                m_helpWindow.show(HelpWindow::TabIndex::SkyboxEditor);
                break;
            }
        }
    }

    if (ImGui::GetIO().WantCaptureMouse || ImGui::GetIO().WantCaptureKeyboard)
    {
        return true;
    }

    switch (evt.type)
    {
    default: break;
    case SDL_EVENT_QUIT:
        confirmAndSave();        

        //hand this to the base state to
        //confirm saving project first
        return true;
    }

    m_gameScene.forwardEvent(evt);
    return true;
}

void SkyboxState::handleMessage(const cro::Message& msg)
{
    m_gameScene.forwardMessage(msg);
}

bool SkyboxState::simulate(float dt)
{
    m_gameScene.simulate(dt);
    return true;
}

void SkyboxState::preRender()
{
    m_gameScene.preRender();
}

void SkyboxState::render()
{
    m_gameScene.render();
}

//private
void SkyboxState::addSystems()
{
    auto& mb = getContext().appInstance.getMessageBus();
    m_gameScene.addSystem<cro::CallbackSystem>(mb);
    m_gameScene.addSystem<cro::CameraSystem>(mb);
    m_gameScene.addSystem<cro::ModelRenderer>(mb);

}

void SkyboxState::loadAssets()
{
    m_palette.loadFromFile("assets/workshop/colordome-32.ase");

    m_gameScene.enableSkybox();
    m_gameScene.setSkyboxColours(SkyBottom, m_skyMid, m_skyTop);
}

void SkyboxState::createScene()
{
    cro::ModelDefinition md(m_resources);
    if (md.loadFromFile("assets/editor/models/skybox_wireframe.cmt"))
    {
        auto entity = m_gameScene.createEntity();
        entity.setLabel("no_export");
        entity.addComponent<cro::Transform>();
        md.createModel(entity);
    }



    //load the current project skybox if it exists
    loadSkyboxFile();


    auto resize = [](cro::Camera& cam)
    {
        const glm::vec2 size(cro::App::getWindow().getSize());
        const auto viewX = size.x - ProjectPanelWidth;
        cam.setPerspective(/*m_editorSettings.fov*/70.f * cro::Util::Const::degToRad, viewX / size.y, 0.1f, 30.f);
        cam.viewport = { (ProjectPanelWidth / size.x), 0.f, 1.f - (ProjectPanelWidth / size.x), 1.f };

        LogI << FILE_LINE << ": add configurable FOV" << std::endl;
    };

    auto& cam = m_gameScene.getActiveCamera().getComponent<cro::Camera>();
    cam.resizeCallback = resize;
    resize(cam);

    m_gameScene.getActiveCamera().getComponent<cro::Transform>().setPosition({ 0.f, 0.8f, 2.f });
}

void SkyboxState::createUI()
{
    registerWindow([this]()
        {
            drawMenuBar();
            drawInfoBar(m_projectSettings.messageColour);
            drawPropertiesPanel();
            m_helpWindow.draw();
        });
}

void SkyboxState::confirmAndSave()
{
    if (cro::FileSystem::showMessageBox("Confirm", "Save the skybox first?", cro::FileSystem::ButtonType::YesNo))
    {
        saveSkyboxFile();
    }
}

void SkyboxState::loadSkyboxFile()
{
    const auto path = m_projectSettings.workingDirectory / "golf/skyboxes" / m_projectSettings.id / (m_projectSettings.name + ".sbf");
    if (cro::FileSystem::fileExists(path))
    {
        SkyboxMaterials t;//not actually used
        loadSkybox(path, m_gameScene, m_resources, t);
        const auto& colours = m_gameScene.getSkyboxColours();
        m_skyMid = colours.middle;
        m_skyTop = colours.top;
    }
}

void SkyboxState::saveSkyboxFile()
{
    const auto path = m_projectSettings.workingDirectory / "golf/skyboxes" / m_projectSettings.id / (m_projectSettings.name + ".sbf");
    //if (!path.empty())
    {
        cro::ConfigFile cfg;
        cfg.addProperty("sky_top").setValue(m_skyTop);
        cfg.addProperty("sky_bottom").setValue(m_skyMid);

        //TODO add path to cloud sprite sheet

        const std::filesystem::path modelPath = "assets/golf/models/skybox/";
        const auto& ents = m_gameScene.getSystem<cro::ModelRenderer>()->getEntities();
        for (auto e : ents)
        {
            if (e.getLabel() != "no_export")
            {
                const glm::vec3 pos = e.getComponent<cro::Transform>().getPosition();
                const float rotation = glm::eulerAngles(e.getComponent<cro::Transform>().getRotation()).y * cro::Util::Const::radToDeg;
                const glm::vec3 scale = e.getComponent<cro::Transform>().getScale();

                auto* prop = cfg.addObject("prop");
                prop->addProperty("model").setValue((modelPath / e.getLabel()));
                prop->addProperty("position").setValue(pos);
                prop->addProperty("rotation").setValue(rotation);
                prop->addProperty("scale").setValue(scale);
            }
        }

        cfg.saveToFile(path);
    }
}

void SkyboxState::addSkyboxModel()
{
    const auto path = cro::FileSystem::openFileDialogue("", "cmt");
    if (!path.empty())
    {
        cro::ModelDefinition md(m_resources);
        if (md.loadFromFile(path))
        {
            auto entity = m_gameScene.createEntity();
            entity.addComponent<cro::Transform>();
            entity.setLabel(U8PATH_CAST(path.filename())); //this is important! we need this to export the model to the sbf file!!
            md.createModel(entity);
        }
    }
}