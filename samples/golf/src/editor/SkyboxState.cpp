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

#include "CameraControllerSystem.hpp"
#include "SharedMaterialData.hpp"
#include "SharedProjectData.hpp"
#include "SkyboxModelSystem.hpp"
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
#include <crogine/ecs/systems/SkeletalAnimator.hpp>
#include <crogine/ecs/systems/SpriteSystem2D.hpp>

#include <crogine/graphics/CircleMeshBuilder.hpp>

#include <crogine/util/Constants.hpp>
#include <crogine/util/Maths.hpp>

SkyboxState::SkyboxState(cro::StateStack& stack, cro::State::Context context, SharedMaterialData& sm, SharedProjectData& ps)
    : cro::State            (stack, context),
    m_sharedMaterials       (sm),
    m_dayScene              (context.appInstance.getMessageBus()),
    m_nightScene            (context.appInstance.getMessageBus()),
    m_thumbnailScene        (context.appInstance.getMessageBus()),
    m_uiScene               (context.appInstance.getMessageBus()),
    m_scenes                ({&m_dayScene, &m_nightScene}),
    m_sceneIndex            (0),
    m_resources             (sm.sharedResources),
    m_projectSettings       (ps.projectSettings),
    m_helpWindow            (ps.helpWindow),
    m_editorSettings        (ps.editorSettings),
    m_gizmoMode             (ImGuizmo::OPERATION::TRANSLATE),
    m_gizmoTransform        (1.f),
    m_gizmoScale            (1.f),
    m_importNodeIndex       (0),
    m_showImportModel       (false),
    m_showModelContextMenu  (false),
    m_showScaleContextMenu  (false),
    m_waitFrameMenu         (false)
{
    cro::App::getWindow().setTitle("Super Video Golf - Skybox Editor (" + ps.projectSettings.name + ")");
    cro::App::getInstance().setClearColour(ps.editorSettings.backgroundColour);

    for (auto i = 0u; i < m_skyProperties.size(); ++i)
    {
        m_skyProperties[i].requestedCamera = ps.editorSettings.skyboxCameraIndices[i];
    }

    context.mainWindow.loadResources([this]() {
        addSystems();
        loadAssets();
        createScene();
        createUI();

        //hacky delay to select the first model
        auto entity = m_dayScene.createEntity();
        entity.addComponent<cro::Callback>().active = true;
        entity.getComponent<cro::Callback>().function =
            [this](cro::Entity e, float)
            {
                selectModel(0);

                e.getComponent<cro::Callback>().active = false;
                m_dayScene.destroyEntity(e);
            };
    });

    //m_editorSettings.skyboxZoom = 1.f;
    m_gltfImporter.setSkipSecondUV(true);
}

//public
bool SkyboxState::handleEvent(const cro::Event& evt)
{
    //make sure to do this if we drifted the cursor over UI
    if (evt.type == SDL_EVENT_MOUSE_BUTTON_UP)
    {
        if (evt.button.button == SDL_BUTTON_RIGHT)
        {
            //send it to the system so that it can cancel any active input
            m_scenes[m_sceneIndex]->getSystem<CameraControllerSystem>()->handleEvent(evt);
            m_skyProperties[m_sceneIndex].cameras[CameraIndex::ThreeDee].getComponent<CameraController>().active = false;
            
            //only do this if the mouse is captured else we get the cursor hopping to the
            //centre of the screen on random right clicks
            if (cro::App::getWindow().getMouseCaptured())
            {
                cro::App::getWindow().setMouseCaptured(false);
            }
        }
    }

    if (m_skyProperties[m_sceneIndex].cameras[CameraIndex::ThreeDee].getComponent<CameraController>().active)
    {
        m_scenes[m_sceneIndex]->getSystem<CameraControllerSystem>()->handleEvent(evt);
        return true;
    }
    else
    {
        //handle hotkey/shortcuts here (but only if camera not active)
        if (evt.type == SDL_EVENT_KEY_DOWN)
        {
            if (evt.key.mod & SDL_KMOD_CTRL)
            {
                switch (evt.key.key)
                {
                default: break;
                case SDLK_S:
                    saveSkyboxFiles();
                    break;
                case SDLK_W:
                    if (confirmAndSave())
                    {
                        requestStackPop();
                    }
                    break;
                case SDLK_H:
                    m_helpWindow.show(HelpWindow::TabIndex::SkyboxEditor);
                    break;
                case SDLK_R:
                    //reset the transform of the selected model
                    resetCurrentTransform();
                    break;
                case SDLK_C:
                    if (evt.key.mod & SDL_KMOD_SHIFT)
                    {
                        m_editorSettings.drawCameraSettings = !m_editorSettings.drawCameraSettings;
                    }
                    else
                    {
                        copyTransform();
                    }
                    break;
                case SDLK_V:
                    if ((evt.key.mod & SDL_KMOD_SHIFT) == 0)
                    {
                        pasteTransform();
                    }
                    break;
                case SDLK_Z:
                    undo();
                    break;
                case SDLK_I:
                    m_showImportModel = true;
                    break;
                case SDLK_D:
                    duplicateSkyboxModel((evt.key.mod & SDL_KMOD_SHIFT) != 0);
                    break;
                }
            }
            else
            {
                switch (evt.key.key)
                {
                default: break;
                case SDLK_N:
                    if (evt.key.mod & SDL_KMOD_SHIFT)
                    {
                        m_skyProperties[(m_sceneIndex + 1) % 2].requestedTab = ImGuiTabItemFlags_SetSelected;
                    }
                    break;
                case SDLK_TAB:
                    if (evt.key.mod & SDL_KMOD_SHIFT)
                    {
                        m_skyProperties[m_sceneIndex].requestedCamera = (m_editorSettings.skyboxCameraIndices[m_sceneIndex] + (CameraIndex::Count - 1)) % CameraIndex::Count;
                    }
                    else
                    {
                        m_skyProperties[m_sceneIndex].requestedCamera = (m_editorSettings.skyboxCameraIndices[m_sceneIndex] + 1) % CameraIndex::Count;
                    }
                    return false;
                case SDLK_T:
                    m_gizmoMode = ImGuizmo::OPERATION::TRANSLATE;
                    break;
                case SDLK_R:
                    m_gizmoMode = ImGuizmo::OPERATION::ROTATE_Y;
                    break;
                case SDLK_S:
                    //m_gizmoMode = ImGuizmo::OPERATION::SCALE;
                    //scaling with imguizmo is broken - see https://github.com/CedricGuillemet/ImGuizmo/issues
                    m_showScaleContextMenu = true;
                    m_waitFrameMenu = true;

                    break;
                case SDLK_DELETE:
                {
                    auto& entities = m_scenes[m_sceneIndex]->getSystem<SkyboxModelSystem>()->getEntities();
                    if (!entities.empty())
                    {
                        removeModel(entities);
                    }
                }
                    break;
                }
            }
        }
        else if (evt.type == SDL_EVENT_MOUSE_MOTION)
        {
            //hmm we want to test when the button down event occurs
            //so that we only start this if we didn't press the button
            //when the cursor was over the UI
            if (evt.motion.state & SDL_BUTTON_MMASK)
            {
                panCamera(evt.motion);
            }
        }
        /*else if (evt.type == SDL_EVENT_MOUSE_WHEEL)
        {
           //this is done after we check for ImGui blocking input, below 
        }*/
    }


    if (ImGui::GetIO().WantCaptureMouse || ImGui::GetIO().WantCaptureKeyboard)
    {
        return false;
    }

    switch (evt.type)
    {
    default: break;
    case SDL_EVENT_QUIT:
        confirmAndSave();        

        //hand this to the base state to
        //confirm saving project first
        return true;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (evt.button.button == SDL_BUTTON_RIGHT
            && m_editorSettings.skyboxCameraIndices[m_sceneIndex] == CameraIndex::ThreeDee)
        {
            m_scenes[m_sceneIndex]->getActiveCamera().getComponent<CameraController>().active = true;
            cro::App::getWindow().setMouseCaptured(true);
        }
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        zoomCamera(evt.wheel.y);
        break;
    }

    m_scenes[m_sceneIndex]->forwardEvent(evt);
    m_uiScene.forwardEvent(evt);
    return false;
}

void SkyboxState::handleMessage(const cro::Message& msg)
{
    switch (msg.id)
    {
    default: break;
    case cro::Message::UIMessage:
    {
        const auto& data = msg.getData<cro::Message::UIEvent>();
        if (data.type == cro::Message::UIEvent::GizmoBegin)
        {
            pushTransform();
        }
    }
        break;
    case MessageID::ModelMessage:
    {
        const auto& data = msg.getData<ModelBrowserEvent>();
        if (data.type == ModelBrowserEvent::Edit)
        {
            //TODO open edit window
            LogI << "Open edit window" << std::endl;
        }
        else if (data.type == ModelBrowserEvent::Delete)
        {
            removeFileFromDisk(data.info->path);
        }
    }
        break;
    }

    //always handle messages in case we need to resize the camera for example
    m_scenes[0]->forwardMessage(msg);
    m_scenes[1]->forwardMessage(msg);
    m_uiScene.forwardMessage(msg);
}

bool SkyboxState::simulate(float dt)
{
    static WindData windData;
    windData.elapsedTime += dt;
    windData.direction[0] = 1.f;
    windData.direction[1] = 0.6f;

    m_sharedMaterials.windBuffer.setData(windData);

    ResolutionData rd;
    rd.bufferResolution = glm::vec2(m_sharedMaterials.sceneBuffer.getSize());
    m_sharedMaterials.resolutionBuffer.setData(rd);

    m_scenes[m_sceneIndex]->simulate(dt);
    m_uiScene.simulate(dt);
    return true;
}

void SkyboxState::preRender()
{
    m_scenes[m_sceneIndex]->preRender();

    m_sharedMaterials.scaleBuffer.bind();
    m_sharedMaterials.windBuffer.bind();
    m_sharedMaterials.resolutionBuffer.bind();

    //water reflections
    auto& cam = m_scenes[m_sceneIndex]->getActiveCamera().getComponent<cro::Camera>();
    auto oldVP = cam.viewport;

    cam.viewport = { 0.f,0.f,1.f,1.f };
    cam.setActivePass(cro::Camera::Pass::Reflection);

    cam.reflectionBuffer.clear(cro::Colour::Red);
    m_scenes[m_sceneIndex]->render();
    cam.reflectionBuffer.display();

    cam.setActivePass(cro::Camera::Pass::Final);
    cam.viewport = oldVP;

    //main scene to buffer
#ifndef __APPLE__
    glEnable(GL_LINE_SMOOTH);
    glLineWidth(1.5f);
#endif
    m_sharedMaterials.sceneBuffer.clear(cro::Colour::Blue);
    m_scenes[m_sceneIndex]->render();

    //normally this is done so we can render the main
    //scene over the skybox - however the lens flare
    //also tests against it so we clear it to prevent
    //incorrect results from the skybox
    glClear(GL_DEPTH_BUFFER_BIT);
    m_sharedMaterials.sceneBuffer.display();

    if (m_sceneIndex == 1)
    {
        //TODO update lighting data
        //TODO do we actually need to do this if there
        //are no volume lights in the scene?
    }
}

void SkyboxState::render()
{
    m_uiScene.render();
}

//private
void SkyboxState::addSystems()
{
    const cro::Box CameraBounds = { glm::vec3(-SkyboxExtents), glm::vec3(SkyboxExtents) };

    auto& mb = getContext().appInstance.getMessageBus();
    m_dayScene.addSystem<cro::CallbackSystem>(mb);
    m_dayScene.addSystem<cro::SkeletalAnimator>(mb);
    m_dayScene.addSystem<CameraControllerSystem>(mb, m_editorSettings, CameraBounds);
    m_dayScene.addSystem<cro::CameraSystem>(mb);
    m_dayScene.addSystem<cro::ModelRenderer>(mb);
    m_dayScene.addSystem<SkyboxModelSystem>(mb);

    m_nightScene.addSystem<cro::CallbackSystem>(mb);
    m_nightScene.addSystem<cro::SkeletalAnimator>(mb);
    m_nightScene.addSystem<CameraControllerSystem>(mb, m_editorSettings, CameraBounds);
    m_nightScene.addSystem<cro::CameraSystem>(mb);
    m_nightScene.addSystem<cro::ModelRenderer>(mb);
    m_nightScene.addSystem<SkyboxModelSystem>(mb);

    m_thumbnailScene.addSystem<cro::SkeletalAnimator>(mb);
    m_thumbnailScene.addSystem<cro::CameraSystem>(mb);
    m_thumbnailScene.addSystem<cro::ModelRenderer>(mb);

    m_uiScene.addSystem<cro::CallbackSystem>(mb);
    m_uiScene.addSystem<cro::SpriteSystem2D>(mb);
    m_uiScene.addSystem<cro::CameraSystem>(mb);
    m_uiScene.addSystem<cro::RenderSystem2D>(mb);
}

void SkyboxState::loadAssets()
{
    m_palette.loadFromFile("assets/workshop/colordome-32.ase");


    m_skyColours[0].top = cro::Colour::CornflowerBlue;
    m_skyColours[0].middle = cro::Colour::White;
    m_skyColours[0].bottom = SkyBottom;
    m_dayScene.enableSkybox();
    m_dayScene.setSkyboxColours(m_skyColours[0]);

    m_skyColours[1].top = SkyTopNight;
    m_skyColours[1].middle = CD32::Colours[CD32::BlueDark];
    m_skyColours[1].bottom = SkyBottom * SkyNight;
    m_nightScene.enableSkybox();
    m_nightScene.setSkyboxColours(m_skyColours[1]);

    m_nightScene.setStarsAmount(1.f);
}

void SkyboxState::createScene()
{
    //wireframe models
    //bounding box for scene
    cro::ModelDefinition md(m_resources);
    if (md.loadFromFile("assets/editor/models/skybox_wireframe.cmt"))
    {
        for (auto i = 0u; i < m_scenes.size(); ++i)
        {
            auto entity = m_scenes[i]->createEntity();
            entity.addComponent<cro::Transform>().setScale(glm::vec3(SkyboxExtents));
            md.createModel(entity);
            m_wireframeModels[i][WireframeID::SkyBounds] = entity;

            entity = m_scenes[i]->createEntity();
            entity.addComponent<cro::Transform>().setScale(glm::vec3(0.f));
            md.createModel(entity);
            entity.getComponent<cro::Model>().setMaterialProperty(0, "u_colour", cro::Colour::Magenta);
            m_wireframeModels[i][WireframeID::ModelBounds] = entity;
        }
    }
    
    //lens flare position
    if (md.loadFromFile("assets/editor/models/debug_sphere_wireframe.cmt"))
    {
        for (auto i = 0u; i < m_scenes.size(); ++i)
        {
            auto entity = m_scenes[i]->createEntity();
            entity.addComponent<cro::Transform>().setScale(glm::vec3(0.5f));
            md.createModel(entity);
            entity.getComponent<cro::Model>().setMaterialProperty(0, "u_colour", cro::Colour::Magenta);
            //entity.getComponent<cro::Model>().getMaterialData(cro::Mesh::IndexData::Pass::Final, 0).blendMode = cro::Material::BlendMode::Additive;
            m_wireframeModels[i][WireframeID::LensFlare] = entity;
        }
    }


    //world centre
    /*if (md.loadFromFile("assets/editor/models/debug_orientation.cmt"))
    {
        for (auto i = 0u; i < m_scenes.size(); ++i)
        {
            auto entity = m_scenes[i]->createEntity();
            entity.addComponent<cro::Transform>().setScale(glm::vec3(0.5f));
            md.createModel(entity);
            m_wireframeModels[i][WireframeID::WorldCentre] = entity;
        }
    }*/


    //water planes
    const auto meshID = m_resources.meshes.loadMesh(cro::CircleMeshBuilder(15.f, 30));
    auto material = m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::Water]);
    material.setProperty("u_radius", 15.f);
    material.setProperty("u_tileMultiplier", 8.f);

    for (auto i = 0u; i < m_scenes.size(); ++i)
    {
        auto entity = m_scenes[i]->createEntity();
        entity.addComponent<cro::Transform>().setPosition({ 0.f, WaterLevel, 0.f });
        entity.getComponent<cro::Transform>().rotate(cro::Transform::X_AXIS, -cro::Util::Const::PI / 2.f);
        entity.addComponent<cro::Model>(m_resources.meshes.getMesh(meshID), material);
        m_skyProperties[i].water = entity;
    }

    //load the current project skybox if it exists
    loadSkyboxFiles();


    const auto resize = [this](cro::Camera& cam)
        {
            m_sharedMaterials.recreateSceneBuffer(true);

            const glm::vec2 size(m_sharedMaterials.sceneBuffer.getSize());
            cam.setPerspective(m_editorSettings.fov * cro::Util::Const::degToRad, size.x / size.y, 0.1f, 115.f);
            cam.viewport = { 0.f, 0.f, 1.f, 1.f };
        };

    const auto tx = m_editorSettings.skyboxCameraTransform;

    //3D camera
    auto& cam = m_dayScene.getActiveCamera().getComponent<cro::Camera>();
    cam.reflectionBuffer.create(512, 512);
    cam.resizeCallback = resize;
    resize(cam);

    m_dayScene.getActiveCamera().getComponent<cro::Transform>().setLocalTransform(tx);
    m_dayScene.getActiveCamera().addComponent<CameraController>().correctPitch(m_dayScene.getActiveCamera().getComponent<cro::Transform>().getRotation());
    m_skyProperties[0].cameras[CameraIndex::ThreeDee] = m_dayScene.getActiveCamera();

    auto sunEnt = m_dayScene.getSunlight();
    sunEnt.getComponent<cro::Transform>().setRotation(cro::Transform::Y_AXIS, -130.f * cro::Util::Const::degToRad);
    sunEnt.getComponent<cro::Transform>().rotate(cro::Transform::X_AXIS, -75.f * cro::Util::Const::degToRad);


    auto& cam2 = m_nightScene.getActiveCamera().getComponent<cro::Camera>();
    cam2.reflectionBuffer.create(512, 512);
    cam2.resizeCallback = resize;
    resize(cam2);

    m_nightScene.getActiveCamera().getComponent<cro::Transform>().setLocalTransform(tx);
    m_nightScene.getActiveCamera().addComponent<CameraController>().correctPitch(m_nightScene.getActiveCamera().getComponent<cro::Transform>().getRotation());
    m_skyProperties[1].cameras[CameraIndex::ThreeDee] = m_nightScene.getActiveCamera();


    sunEnt = m_nightScene.getSunlight();
    sunEnt.getComponent<cro::Transform>().setRotation(cro::Transform::Y_AXIS, -130.f * cro::Util::Const::degToRad);
    sunEnt.getComponent<cro::Transform>().rotate(cro::Transform::X_AXIS, -75.f * cro::Util::Const::degToRad);
    sunEnt.getComponent<cro::Sunlight>().setColour(SkyNight);




    //cameras for top down view
    const auto resizeOrtho =
        [this](cro::Camera& cam)
        {
            const auto winSize = glm::vec2(m_sharedMaterials.sceneBuffer.getSize()) / 2.f;
            const auto scale = SkyboxExtents * m_editorSettings.skyboxZoom;
            
            if (winSize.x > winSize.y)
            {
                const auto ratio = winSize.y / winSize.x;
                cam.setOrthographic(-scale, scale, -scale * ratio, scale * ratio, 0.01f, 20.f);
            }
            else
            {
                const auto ratio = winSize.x / winSize.y;
                cam.setOrthographic(-scale * ratio, scale * ratio, -scale, scale, 0.01f, 20.f);
            }

            cam.viewport = { 0.f, 0.f, 1.f, 1.f };
        };

    auto entity = m_dayScene.createEntity();
    entity.addComponent<cro::Transform>().setPosition({ 0.f, 10.f, 0.f });
    entity.getComponent<cro::Transform>().rotate(cro::Transform::X_AXIS, -90.f * cro::Util::Const::degToRad);
    entity.addComponent<CameraController>();
    auto& topCam1 = entity.addComponent<cro::Camera>();
    topCam1.active = false;
    topCam1.reflectionBuffer.create(1, 1); //TODO we don't really need this we can share it with the other camera
    topCam1.resizeCallback = resizeOrtho;
    resizeOrtho(topCam1);
    m_skyProperties[0].cameras[CameraIndex::Top] = entity;

    entity = m_nightScene.createEntity();
    entity.addComponent<cro::Transform>().setPosition({ 0.f, 10.f, 0.f });
    entity.getComponent<cro::Transform>().rotate(cro::Transform::X_AXIS, -90.f * cro::Util::Const::degToRad);
    entity.addComponent<CameraController>(); //TODO we don't want this - just here to stop crashing
    auto& topCam2 = entity.addComponent<cro::Camera>();
    topCam2.active = false;
    topCam2.reflectionBuffer.create(2, 2);
    topCam2.resizeCallback = resizeOrtho;
    resizeOrtho(topCam2);
    m_skyProperties[1].cameras[CameraIndex::Top] = entity;
}

void SkyboxState::createUI()
{
    refreshModelLists();

    registerWindow([this]()
        {
            drawMenuBar();
            drawInfoBar(m_projectSettings.messageColour);
            drawPropertiesPanel();
            drawCameraSelection();
            drawManipulator();
            drawModelBrowser(m_modelLists, &m_editorSettings.duplicateSkyboxModels);
            checkModelDragDrop();
            drawModelImporter();

            drawMouseControls(m_editorSettings);
            drawCameraControls(m_editorSettings, m_skyProperties[m_sceneIndex].cameras[CameraIndex::ThreeDee].getComponent<cro::Camera>());
            m_helpWindow.draw();

            drawContextMenus(); //TODO this might be worth moving to shared menu file
        });


    //scene for rendering the 3D scene buffer as a sprite and overlays such as lens flare
    auto entity = m_uiScene.createEntity();
    entity.addComponent<cro::Transform>().setPosition({ ProjectPanelWidth, getBrowserHeight(static_cast<float>(cro::App::getWindow().getSize().y)), -0.5f});
    entity.addComponent<cro::Drawable2D>().setShader(&m_resources.shaders.get(ShaderID::Composite));
    entity.getComponent<cro::Drawable2D>().bindUniform("u_depthTexture", m_sharedMaterials.sceneBuffer.getDepthTexture());
    entity.getComponent<cro::Drawable2D>().bindUniform("u_lightTexture", cro::TextureID(m_sharedMaterials.lightMap.getTexture()));
    entity.getComponent<cro::Drawable2D>().bindUniform("u_blurTexture", cro::TextureID(m_sharedMaterials.lightBlurTexture.getTexture()));
    entity.getComponent<cro::Drawable2D>().bindUniform("u_maskTexture", m_sharedMaterials.sceneBuffer.getTexture(MRTIndex::Normal));
    entity.addComponent<cro::Sprite>(m_sharedMaterials.sceneBuffer.getTexture());

    m_renderTargetNode = entity;

    //lens flare
    for (auto i = 0u; i < m_scenes.size(); ++i)
    {
        auto& t = m_resources.textures.get("assets/golf/images/lens_flare.png");
        t.setRepeated(false);

        auto* shader = &m_resources.shaders.get(ShaderID::LensFlare);

        entity = m_uiScene.createEntity();
        entity.addComponent<cro::Transform>().setPosition({ 0.f, 0.f, 0.01f });
        entity.addComponent<cro::Drawable2D>().setPrimitiveType(GL_TRIANGLES);
        entity.getComponent<cro::Drawable2D>().setBlendMode(cro::Material::BlendMode::Additive);
        entity.getComponent<cro::Drawable2D>().setTexture(&t);
        entity.getComponent<cro::Drawable2D>().setShader(shader);
        entity.addComponent<cro::Callback>().active = true;
        entity.getComponent<cro::Callback>().setUserData<LensFlareData>().visible = m_skyProperties[i].enableLensFlare;
        entity.getComponent<cro::Callback>().getUserData<LensFlareData>().position = m_skyProperties[i].lensFlarePosition;
        LensFlareCallback cb = LensFlareCallback(*m_scenes[i], shader->getGLHandle(), shader->getUniformID("u_sourcePosition"));

        entity.getComponent<cro::Callback>().function = cb;

        entity.getComponent<cro::Drawable2D>().bindUniform("u_depthTexture", m_sharedMaterials.sceneBuffer.getDepthTexture());
        m_skyProperties[i].lensFlare = entity;
        m_renderTargetNode.getComponent<cro::Transform>().addChild(entity.getComponent<cro::Transform>());
    }


    auto resize = [this](cro::Camera& cam) mutable
        {
            const auto windowSize = glm::vec2(cro::App::getWindow().getSize());
            cam.setOrthographic(0.f, windowSize.x, 0.f, windowSize.y, -2.f, 2.f);
            cam.viewport = { 0.f, 0.f, 1.f, 1.f };

            //the 3D scene recreates the MRT buffer as it is called before this
            //one and also needs to know the calculated size for the render output

            //don't forget to do this!!
            const auto targetSize = glm::vec2(m_sharedMaterials.sceneBuffer.getSize());
            m_renderTargetNode.getComponent<cro::Sprite>().setTextureRect({ glm::vec2(0.f), targetSize });
            for (auto& p : m_skyProperties)
            {
                p.lensFlare.getComponent<cro::Callback>().getUserData<LensFlareData>().targetSize = targetSize;
            }

            m_renderTargetNode.getComponent<cro::Transform>().setPosition({ ProjectPanelWidth, getBrowserHeight(static_cast<float>(cro::App::getWindow().getSize().y)), -0.5f });
        };
    auto& cam = m_uiScene.getActiveCamera().getComponent<cro::Camera>();
    resize(cam);
    cam.resizeCallback = resize;
}

bool SkyboxState::confirmAndSave()
{
    m_editorSettings.skyboxCameraTransform = m_scenes[m_sceneIndex]->getActiveCamera().getComponent<cro::Transform>().getLocalTransform();
    const auto result = cro::FileSystem::showMessageBox("Confirm", "Save the skybox first?", cro::FileSystem::ButtonType::YesNoCancel);
    if (result == cro::DialogueResult::Yes)
    {
        saveSkyboxFiles();
    }
    return result != cro::DialogueResult::Cancel;
}

void SkyboxState::loadSkyboxFiles()
{
    const auto loadFiles = [this](const std::filesystem::path& path, std::int32_t index)
        {
            if (cro::FileSystem::fileExists(path))
            {
                SkyboxMaterials t;
                t.isEditorPreview = true;
                t.nightTime = index != 0;

                t.horizon = m_sharedMaterials.materialIDs[MaterialID::Horizon];
                t.horizonSun = m_sharedMaterials.materialIDs[MaterialID::HorizonSun];
                t.glass = m_sharedMaterials.materialIDs[MaterialID::Glass];
                t.skinned = m_sharedMaterials.materialIDs[MaterialID::CelTexturedSkinned];

                auto cloudEnt = loadSkybox(path, *m_scenes[index], m_resources, t);

                m_skyColours[index] = m_scenes[index]->getSkyboxColours();
                m_skyProperties[index].showWater = t.showWater;
                m_skyProperties[index].loadClouds = cloudEnt.isValid();


                m_skyProperties[index].water.getComponent<cro::Model>().setHidden(!t.showWater);

                if (cloudEnt.isValid())
                {
                    //track the cloud ent so we can show / hide it and update its material
                    m_skyProperties[index].clouds = cloudEnt;
                }
                else
                {
                    //create a hidden entity in case we decide to add clouds
                    cro::ModelDefinition md(m_resources);
                    if (md.loadFromFile(std::filesystem::path("assets/golf/models/skybox/cloud_ring.cmt")))
                    {
                        auto entity = m_scenes[index]->createEntity();
                        entity.addComponent<cro::Transform>();
                        md.createModel(entity);
                        entity.getComponent<cro::Model>().setHidden(true);

                        const float speed = cro::Util::Const::degToRad / 4.f;
                        entity.addComponent<cro::Callback>().active = true;
                        entity.getComponent<cro::Callback>().setUserData<float>(1.f);
                        entity.getComponent<cro::Callback>().function =
                            [speed](cro::Entity e, float dt)
                            {
                                auto currSpeed = speed * e.getComponent<cro::Callback>().getUserData<float>();
                                e.getComponent<cro::Transform>().rotate(cro::Transform::Y_AXIS, currSpeed * dt);
                            };
                        m_skyProperties[index].clouds = entity;
                    }
                }

                //may have failed to load model off disk...
                if (m_skyProperties[index].clouds.hasComponent<cro::Model>())
                {
                    auto material = m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::CloudRing]);
                    material.setProperty("u_skyColourTop", m_skyColours[index].top);
                    material.setProperty("u_skyColourBottom", m_skyColours[index].middle);
                    m_skyProperties[index].clouds.getComponent<cro::Model>().setMaterial(0, material);
                }

                if (glm::length2(t.sunPos) == 0)
                {
                    //this is invalid
                    m_skyProperties[index].enableLensFlare = false;
                    m_skyProperties[index].lensFlarePosition = -cro::Transform::Z_AXIS * SkyboxExtents;
                }
                else
                {
                    m_skyProperties[index].enableLensFlare = true;
                    m_skyProperties[index].lensFlarePosition = glm::normalize(t.sunPos);

                    const auto orientation = cro::Util::Maths::axisRotation(-cro::Transform::Z_AXIS, m_skyProperties[index].lensFlarePosition);
                    m_skyProperties[index].lensFlareOrientation = glm::eulerAngles(orientation);
                    m_skyProperties[index].lensFlarePosition *= SkyboxExtents;
                }
                m_wireframeModels[index][WireframeID::LensFlare].getComponent<cro::Model>().setHidden(!m_skyProperties[index].enableLensFlare);
                m_wireframeModels[index][WireframeID::LensFlare].getComponent<cro::Transform>().setPosition(m_skyProperties[index].lensFlarePosition);

                /*m_scenes[index]->simulate(0.f);
                auto& entities = m_scenes[index]->getSystem<SkyboxModelSystem>()->getEntities();
                for (auto e : entities)
                {
                    e.getComponent<cro::Model>().setMaterialProperty(0, "u_editorColour", cro::Colour::Black);
                }*/
            }
        };

    auto path = m_projectSettings.workingDirectory / "golf/skyboxes" / m_projectSettings.id / (m_projectSettings.name + ".sbf");
    loadFiles(path, 0);

    path = m_projectSettings.workingDirectory / "golf/skyboxes" / m_projectSettings.id / (m_projectSettings.name + "_n.sbf");
    loadFiles(path, 1);
}

void SkyboxState::saveSkyboxFiles()
{
    const auto writeFile = 
        [this](const std::filesystem::path& path, const std::vector<cro::Entity>& ents, std::int32_t index)
        {
            cro::ConfigFile cfg;
            cfg.addProperty("sky_top").setValue(m_skyColours[index].top);
            cfg.addProperty("sky_bottom").setValue(m_skyColours[index].middle);
            cfg.addProperty("stars").setValue(m_scenes[index]->getStarsAmount());

            cfg.addProperty("sun_colour").setValue(m_scenes[index]->getSunlight().getComponent<cro::Sunlight>().getColour());
            cfg.addProperty("water").setValue(m_skyProperties[index].showWater);
            cfg.addProperty("clouds").setValue(m_skyProperties[index].loadClouds);

            if (m_skyProperties[index].enableLensFlare)
            {
                cfg.addProperty("sun_pos").setValue(m_skyProperties[index].lensFlarePosition);
            }

            for (auto e : ents)
            {
                //if (!e.getLabel().empty())
                {
                    const auto& properties = e.getComponent<SkyboxModel>();

                    const glm::vec3 pos = e.getComponent<cro::Transform>().getPosition();
                    const float rotation = properties.rotation > 0.01f ? (properties.rotation + 360.f) : //auto-rotate
                        (glm::eulerAngles(e.getComponent<cro::Transform>().getRotation()).y * cro::Util::Const::radToDeg);
                    const glm::vec3 scale = e.getComponent<cro::Transform>().getScale();

                    auto* prop = cfg.addObject("prop");
                    prop->addProperty("model").setValue((properties.path / properties.name));
                    prop->addProperty("position").setValue(pos);
                    prop->addProperty("rotation").setValue(rotation);
                    prop->addProperty("scale").setValue(scale);

                    //add "skylight" property which dictates whether or not the model should darken at night.
                    prop->addProperty("skylight").setValue(properties.skylight);
                }
            }

            cfg.saveToFile(path);
        };

    auto path = m_projectSettings.workingDirectory / "golf/skyboxes" / m_projectSettings.id / (m_projectSettings.name + ".sbf");
    writeFile(path, m_dayScene.getSystem</*cro::ModelRenderer*/SkyboxModelSystem>()->getEntities(), 0);

    path = m_projectSettings.workingDirectory / "golf/skyboxes" / m_projectSettings.id / (m_projectSettings.name + "_n.sbf");
    writeFile(path, m_nightScene.getSystem</*cro::ModelRenderer*/SkyboxModelSystem>()->getEntities(), 1);
}

void SkyboxState::panCamera(const SDL_MouseMotionEvent& evt)
{
    if (m_editorSettings.skyboxCameraIndices[m_sceneIndex] == CameraIndex::Top)
    {
        auto camEnt = m_skyProperties[m_sceneIndex].cameras[CameraIndex::Top];
        auto movement = mouseToWorldSpace(glm::vec2(evt.xrel, evt.yrel), camEnt, m_sharedMaterials.sceneBuffer.getSize());

        camEnt.getComponent<cro::Transform>().move(glm::vec3(-movement.x, 0.f, -movement.y));
    }
}

void SkyboxState::zoomCamera(float amt)
{
    if (m_editorSettings.skyboxCameraIndices[m_sceneIndex] == CameraIndex::Top)
    {
        auto camEnt = m_skyProperties[m_sceneIndex].cameras[CameraIndex::Top];
        const auto camPos = camEnt.getComponent<cro::Transform>().getPosition();

        const auto mousePos = mouseToOrthoCoords(camEnt, m_sharedMaterials.sceneBuffer.getSize(), m_renderTargetNode.getComponent<cro::Transform>().getPosition());
        
        auto scale = m_editorSettings.skyboxZoom;
        auto relPos = mousePos - camPos;
        relPos /= scale;

        scale = std::max(0.125f, std::min(2.f, scale - (amt * (scale * 0.1f))));
        m_editorSettings.skyboxZoom = scale;
        
        
        relPos *= scale;
        camEnt.getComponent<cro::Transform>().setPosition(mousePos - relPos);


        auto& cam = camEnt.getComponent<cro::Camera>();
        cam.resizeCallback(cam);
    }
    else if (m_editorSettings.skyboxCameraIndices[m_sceneIndex] == CameraIndex::ThreeDee)
    {
        m_editorSettings.fov -= (amt * 2.5f);
        m_editorSettings.fov = std::clamp(m_editorSettings.fov, MinPreviewFOV, MaxPreviewFOV);
        
        auto& cam = m_skyProperties[m_sceneIndex].cameras[CameraIndex::ThreeDee].getComponent<cro::Camera>();
        cam.resizeCallback(cam);
    }
}

void SkyboxState::resetCurrentTransform()
{
    const auto& entities = m_scenes[m_sceneIndex]->getSystem<SkyboxModelSystem>()->getEntities();
    if (!entities.empty())
    {
        auto entity = entities[m_skyProperties[m_sceneIndex].selectedModelIndex];

        switch (m_gizmoMode)
        {
        default: break;
        case ImGuizmo::OPERATION::ROTATE_Y:
            entity.getComponent<cro::Transform>().setRotation(cro::Transform::QUAT_IDENTITY);
            break;
        case ImGuizmo::OPERATION::TRANSLATE:
            entity.getComponent<cro::Transform>().setPosition(glm::vec3(0.f));
            break;
        }

        //updates the UI display
        selectModel(m_skyProperties[m_sceneIndex].selectedModelIndex);
    }
}

void SkyboxState::copyTransform()
{
    const auto& entities = m_scenes[m_sceneIndex]->getSystem<SkyboxModelSystem>()->getEntities();
    if (!entities.empty())
    {
        auto entity = entities[m_skyProperties[m_sceneIndex].selectedModelIndex];
        const auto& tx = entity.getComponent<cro::Transform>();
        m_transformClipboard.position = tx.getPosition();
        m_transformClipboard.rotation = tx.getRotation();
        m_transformClipboard.scale = tx.getScale();

        cro::Console::print("Copied transform from " + entity.getComponent<SkyboxModel>().name);
    }
}

void SkyboxState::pasteTransform()
{
    const auto& entities = m_scenes[m_sceneIndex]->getSystem<SkyboxModelSystem>()->getEntities();
    if (!entities.empty())
    {
        auto entity = entities[m_skyProperties[m_sceneIndex].selectedModelIndex];
        auto& tx = entity.getComponent<cro::Transform>();
        tx.setPosition(m_transformClipboard.position);
        tx.setRotation(m_transformClipboard.rotation);
        tx.setScale(m_transformClipboard.scale);

        //updates the UI display
        selectModel(m_skyProperties[m_sceneIndex].selectedModelIndex);

        cro::Console::print("Pasted transform to " + entity.getComponent<SkyboxModel>().name);
    }
}

void SkyboxState::pushTransform()
{
    const auto& entities = m_scenes[m_sceneIndex]->getSystem<SkyboxModelSystem>()->getEntities();
    if (!entities.empty())
    {
        auto entity = entities[m_skyProperties[m_sceneIndex].selectedModelIndex];

        MementoTransform tx;
        tx.entity = entity;
        tx.position = entity.getComponent<cro::Transform>().getPosition();
        tx.rotation = entity.getComponent<cro::Transform>().getRotation();
        tx.scale = entity.getComponent<cro::Transform>().getScale();
        tx.sceneIndex = m_sceneIndex;

        m_undoHistory.push({ MementoID::Transform, tx });
    }
}

void SkyboxState::undo()
{
    auto m = m_undoHistory.pull();
    switch (m.id)
    {
    default: return;
    case MementoID::Transform:
    {
        auto tx = std::any_cast<MementoTransform>(m.state);
        if (!tx.entity.destroyed() &&
            tx.entity.isValid())
        {
            tx.entity.getComponent<cro::Transform>().setPosition(tx.position);
            tx.entity.getComponent<cro::Transform>().setRotation(tx.rotation);
            tx.entity.getComponent<cro::Transform>().setScale(tx.scale);
            if (m_sceneIndex != tx.sceneIndex)
            {
                LogW << "Undo operation modified other skybox" << std::endl;
            }
            else
            {
                const auto& entities = m_scenes[tx.sceneIndex]->getSystem<SkyboxModelSystem>()->getEntities();
                const auto res = std::find(entities.cbegin(), entities.cend(), tx.entity);
                CRO_ASSERT(res != entities.cend(), "Something is REALLY wrong if this triggered");
                selectModel(static_cast<std::uint32_t>(std::distance(entities.cbegin(), res)));
            }
        }
    }
        break;
    }
}

void SkyboxState::removeModel(std::vector<cro::Entity>& entities)
{
    if (!entities.empty())
    {
        const auto& name = entities[m_skyProperties[m_sceneIndex].selectedModelIndex].getComponent<SkyboxModel>().name;
        if (cro::FileSystem::showMessageBox("Confirm", "Are you sure you want to remove " + name + "?", cro::FileSystem::YesNo) == cro::DialogueResult::Yes)
        {
            m_scenes[m_sceneIndex]->destroyEntity(entities[m_skyProperties[m_sceneIndex].selectedModelIndex]);
            if (m_skyProperties[m_sceneIndex].selectedModelIndex > 0u)
            {
                m_skyProperties[m_sceneIndex].selectedModelIndex--;
            }
            selectModel(m_skyProperties[m_sceneIndex].selectedModelIndex);
        }
    }
}