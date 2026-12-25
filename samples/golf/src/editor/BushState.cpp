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

#include "BushState.hpp"
#include "BushStateConsts.hpp"
#include "GrassProcessing.hpp"
#include "EditorUtils.hpp"
#include "SharedMaterialData.hpp"
#include "SharedProjectData.hpp"
#include "../golf/GameConsts.hpp"
#include "../golf/SharedStateData.hpp"

#include <crogine/audio/AudioMixer.hpp>
#include <crogine/core/ConfigFile.hpp>

#include <crogine/ecs/components/Callback.hpp>
#include <crogine/ecs/components/Camera.hpp>

#include <crogine/ecs/systems/CallbackSystem.hpp>
#include <crogine/ecs/systems/CameraSystem.hpp>
#include <crogine/ecs/systems/ModelRenderer.hpp>
#include <crogine/ecs/systems/ShadowMapRenderer.hpp>

#include <crogine/gui/Gui.hpp>
#include <crogine/util/Constants.hpp>

#include <crogine/detail/ModelBinary.hpp>
#include <crogine/detail/OpenGL.hpp>
#include <crogine/detail/glm/gtc/matrix_transform.hpp>

#include <Social.hpp>

namespace
{
#include "../golf/shaders/TreeShader.inl"
#include "../golf/shaders/ShadowMapping.inl"
#include "../golf/shaders/ShaderIncludes.inl"

}

#define PREVIEW_PATH m_projectSettings.workingDirectory / "editor/treesets/preview.png"

BushState::BushState(cro::StateStack& stack, cro::State::Context context, const SharedStateData& sd, SharedProjectData& ps)
    : cro::State                (stack, context),
    m_sharedData                (sd),
    m_projectSettings           (ps.projectSettings),
    m_helpWindow                (ps.helpWindow),
    m_editorSettings            (ps.editorSettings),
    m_gameScene                 (context.appInstance.getMessageBus()),
    m_windBuffer                ("WindValues"),
    m_resolutionBuffer          ("ScaledResolution"),
    m_scaleBuffer               ("PixelScale"),
    m_lastTreeset               ("untitled.tst"),
    m_bushMaterial              (-1),
    m_bushShadowMaterial        (-1),
    m_branchMaterial            (-1),
    m_rotation                  (0.f),
    m_windRotation              (0.f),
    m_billboardScaleMultiplier  (0.46f),
    m_previewScaleMultiplier    (1.f),
    m_recentreActive            (false),
    m_selectedCollisionObject   (0),
    m_gizmoMode                 (ImGuizmo::OPERATION::TRANSLATE),
    m_openDialogueState         (OpenDialogueState::None),
    m_pendingDialogueState      (OpenDialogueState::None),
    m_openFileBrowser           (ImGuiFileBrowserFlags_CloseOnEsc),
    m_saveDialogueState         (SaveDialogueState::None),
    m_saveFileBrowser           (ImGuiFileBrowserFlags_CloseOnEsc | ImGuiFileBrowserFlags_CreateNewDir | ImGuiFileBrowserFlags_ConfirmOnEnter | ImGuiFileBrowserFlags_EnterNewFilename)
{
    cro::App::getWindow().setTitle("Super Video Golf - Treeset Editor (" + ps.projectSettings.name + ")");
    cro::App::getInstance().setClearColour(ps.editorSettings.backgroundColour);

    context.mainWindow.loadResources([this]() {
        addSystems();
        loadAssets();
        createScene();
    });

    std::fill(m_windowIndices.begin(), m_windowIndices.end(), 0);

    registerWindow(std::bind(&BushState::drawUI, this));
    registerWindows();

    m_palette.loadFromFile("assets/workshop/colordome-32.ase");

    if (cro::Console::isVisible())
    {
        cro::Console::show();
    }

    //Social::setStatus(Social::InfoID::Menu, { "Treeset Editor" });
}

//public
bool BushState::handleEvent(const cro::Event& evt)
{
    if (evt.type == SDL_EVENT_KEY_DOWN)
    {
        //keyboard shortcuts
        if (evt.key.mod & SDL_KMOD_CTRL)
        {
            switch (evt.key.key)
            {
            default: break;
            case SDLK_I:
                menuImportModel();
                break;
            case SDLK_M:
                menuOpenModel();
                break;
            case SDLK_O:
                menuOpenPreset();
                break;
            case SDLK_S:
                menuSavePreset();
                break;
            case SDLK_W:
                menuQuit();
                break;
            case SDLK_B:
                menuBillboardWindow();
                break;
            case SDLK_H:
                m_helpWindow.show(HelpWindow::TabIndex::TreesetEditor);
                break;
            }
        }
    }

    if (ImGui::GetIO().WantCaptureKeyboard || ImGui::GetIO().WantCaptureMouse)
    {
        //This would be great for recording an undo operation
        //but it doesn't work :(
        /*if (evt.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
        {
            if (evt.button.button == SDL_BUTTON_LEFT)
            {
                if (ImGuizmo::IsUsing()) LogI << "Buns" << std::endl;

                LogI << "Flaps" << std::endl;
            }
        }*/
        return false;
    }

    if (evt.type == SDL_EVENT_QUIT)
    {
        //TODO we need a blocking yes/no dialogue which saves
        //the preset to whichever slot was laast opened if the user
        //requests it. Doesn't work if a model was opened though...

        //hand this to the base state to
        //confirm saving first
        return true;
    }

    if (evt.type == SDL_EVENT_KEY_UP)
    {
        if (evt.key.mod == 0)
        {
            switch (evt.key.key)
            {
            default: break;
            case SDLK_G:
                m_gizmoMode = ImGuizmo::OPERATION::TRANSLATE;
                break;
            case SDLK_S:
                m_gizmoMode = ImGuizmo::OPERATION::SCALE;
                break;
            case SDLK_R:
                m_gizmoMode = ImGuizmo::OPERATION::ROTATE;
                break;
            }
        }
    }
    else if (evt.type == SDL_EVENT_MOUSE_WHEEL)
    {
        auto& tx = m_gameScene.getActiveCamera().getComponent<cro::Transform>();
        const float amt = cro::Util::Maths::sgn(evt.wheel.y) * m_arcBall.offset * 0.5f;
        
        auto old = m_arcBall.offset;
        m_arcBall.offset = std::clamp(m_arcBall.offset - amt, MinCameraOffset, MaxCameraOffset);
        tx.move(tx.getForwardVector() * (old - m_arcBall.offset));
    }
    else if (evt.type == SDL_EVENT_MOUSE_MOTION)
    {
        if (evt.motion.state & SDL_BUTTON_MMASK)
        {
            if (cro::Keyboard::isKeyPressed(SDLK_LSHIFT)
                || cro::Keyboard::isKeyPressed(SDLK_RSHIFT))
            {
                //rotate root
                glm::vec4 rotation = glm::vec4(0.f);
                rotation.y -= static_cast<float>(evt.motion.xrel) / 80.f;
                rotation.x -= static_cast<float>(evt.motion.yrel) / 80.f;

                auto& tx = m_gameScene.getActiveCamera().getComponent<cro::Transform>();
                tx.move(tx.getForwardVector() * m_arcBall.offset);

                const auto invRotation = glm::inverse(tx.getRotation());
                const auto up = invRotation * cro::Transform::Y_AXIS;

                tx.rotate(up, rotation.y );
                tx.rotate(cro::Transform::X_AXIS, rotation.x);

                tx.move(-tx.getForwardVector() * m_arcBall.offset);
            }
            else
            {
                //drag cam - TODO this needs to adjust its speed
                //based on the camera distance to the arcball
                glm::vec4 movement = glm::vec4(
                    -static_cast<float>(evt.motion.xrel) / 50.f,
                    static_cast<float>(evt.motion.yrel) / 50.f, 0.f, 0.f);

                auto& tx = m_gameScene.getActiveCamera().getComponent<cro::Transform>();
                tx.move(tx.getForwardVector() * m_arcBall.offset);

                movement = tx.getLocalTransform() * movement;
                tx.move(glm::vec3(movement));

                tx.move(-tx.getForwardVector() * m_arcBall.offset);

                //adjust the offset based on what's under the view
                const auto worldPoint = m_gameScene.getActiveCamera().getComponent<cro::Camera>().pixelToCoords(glm::vec2(cro::App::getWindow().getSize() / 2u) + glm::vec2(PropertiesPanelWidth, 0.f));
                const float targOffset = glm::length(tx.getPosition() - worldPoint);
                if (std::abs(m_arcBall.offset - targOffset) < 10.f)
                {
                    m_arcBall.offset = std::clamp(targOffset, MinCameraOffset, MaxCameraOffset);
                }
            }
        }
    }

    else if (evt.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
    {
        if (evt.button.button == SDL_BUTTON_LEFT)
        {
            const auto target = m_gameScene.getActiveCamera().getComponent<cro::Camera>().pixelToCoords({ evt.button.x, evt.button.y });
            if ((cro::Keyboard::isKeyPressed(SDLK_LCTRL) || cro::Keyboard::isKeyPressed(SDLK_RCTRL)))
            {
                if (glm::length2(target) < 4000.f)
                {
                    recentreCamera(target);
                }
            }
            else if (!m_collisionObjects.empty())
            {
                //see if there's a collision object underneath the mouse cursor
                //by casting a ray from the camera position to the picked position
                const glm::vec3 camPos = m_gameScene.getActiveCamera().getComponent<cro::Transform>().getPosition();
                for (const auto& o : m_collisionObjects)
                {
                    const auto& tx = o.preview.getComponent<cro::Transform>();
                    const float dist = cro::Spatial::intersects(camPos, target, o.preview.getComponent<cro::Model>().getAABB(), tx.getWorldTransform());
                    LogI << dist << std::endl;
                }
            }
        }
    }

    m_gameScene.forwardEvent(evt);
    return false;
}

void BushState::handleMessage(const cro::Message& msg)
{
    m_gameScene.forwardMessage(msg);
}

bool BushState::simulate(float dt)
{
    //static constexpr float Speed = 4.f;
    //glm::vec3 movement(0.f);
    //if (cro::Keyboard::isKeyPressed(SDLK_W))
    //{
    //    movement.z -= dt * Speed;
    //}
    //if (cro::Keyboard::isKeyPressed(SDLK_S))
    //{
    //    movement.z += dt * Speed;
    //}
    //if (cro::Keyboard::isKeyPressed(SDLK_SPACE))
    //{
    //    movement.y += dt * Speed;
    //}
    //if (cro::Keyboard::isKeyPressed(SDLK_LCTRL))
    //{
    //    movement.y -= dt * Speed;
    //}
    //if (cro::Keyboard::isKeyPressed(SDLK_A))
    //{
    //    movement.x -= dt * Speed;
    //}
    //if (cro::Keyboard::isKeyPressed(SDLK_D))
    //{
    //    movement.x += dt * Speed;
    //}

    //if (auto len2 = glm::length2(movement); len2 > 1)
    //{
    //    movement /= std::sqrt(len2);
    //}
    //m_gameScene.getActiveCamera().getComponent<cro::Transform>().move(movement);


    m_windData.elapsedTime += dt;
    m_windBuffer.setData(m_windData);

    m_gameScene.simulate(dt);
    return true;
}

void BushState::preRender()
{
    m_windBuffer.bind();
    m_resolutionBuffer.bind();
    m_scaleBuffer.bind();

    m_gameScene.preRender();

    glEnable(GL_PROGRAM_POINT_SIZE);

    if (m_windows[m_windowIndices[WindowIndex::Billboard]].visible)
    {
        glUseProgram(m_shaderUniforms[BushShaderID::Bush].shaderID);
        glUniform1f(m_shaderUniforms[BushShaderID::Bush].size, m_billboardScaleMultiplier * m_treeset.leafSize);
        auto oldCam = m_gameScene.setActiveCamera(m_billboardCamera);
        m_billboardTexture.clear(cro::Colour::Transparent);
        m_gameScene.render();
        m_billboardTexture.display();

        m_gameScene.setActiveCamera(oldCam);
    }
}

void BushState::render()
{
    glEnable(GL_PROGRAM_POINT_SIZE);

    //we have to rebind this because drawing the scene binds other shaders :3
    glUseProgram(m_shaderUniforms[BushShaderID::Bush].shaderID);
    glUniform1f(m_shaderUniforms[BushShaderID::Bush].size, m_treeset.leafSize);
    m_gameScene.render();
}

//private
void BushState::addSystems()
{
    auto& mb = getContext().appInstance.getMessageBus();
    m_gameScene.addSystem<cro::CallbackSystem>(mb);
    m_gameScene.addSystem<cro::CameraSystem>(mb);
    m_gameScene.addSystem<cro::ShadowMapRenderer>(mb);
    m_gameScene.addSystem<cro::ModelRenderer>(mb);
}

void BushState::loadAssets()
{
    m_scaleBuffer.setData(1.f);

    //std::string hq = m_sharedData.treeQuality == SharedStateData::High ? "#define HQ\n" : "";

    for (const auto& [name, str] : IncludeMappings)
    {
        m_resources.shaders.addInclude(name, str);
    }
    static const std::string MapSizeString = "const vec2 MapSize = vec2(" + std::to_string(MapSize.x) + ".0, " + std::to_string(MapSize.y) + ".0); ";
    m_resources.shaders.addInclude("MAP_SIZE", MapSizeString.c_str());



    m_resources.shaders.loadFromString(BushShaderID::Bush, BushVertex, BushFragment, "#define INSTANCING\n#define HQ\n");
    auto* shader = &m_resources.shaders.get(BushShaderID::Bush);
    m_bushMaterial = m_resources.materials.add(*shader);

    m_windBuffer.addShader(*shader);
    m_resolutionBuffer.addShader(*shader);
    m_scaleBuffer.addShader(*shader);


    m_leafTexture.loadFromFile("assets/editor/treesets/default_leaf.png");
    m_leafTexture.setSmooth(false);
    m_textureSourcePath = std::filesystem::current_path() / "assets/editor/treesets";
    m_treeset.texturePath = "default_leaf.png";

    auto& noiseTex = m_resources.textures.get("assets/golf/images/wind.png");
    noiseTex.setRepeated(true);
    noiseTex.setSmooth(true);

    auto& material = m_resources.materials.get(m_bushMaterial);
    material.setProperty("u_diffuseMap", m_leafTexture);
    material.setProperty("u_noiseTexture", noiseTex);

    auto& shaderUniform = m_shaderUniforms[BushShaderID::Bush];
    shaderUniform.shaderID = shader->getGLHandle();
    shaderUniform.randomness = shader->getUniformID("u_randAmount");
    shaderUniform.size = shader->getUniformID("u_leafSize");
    shaderUniform.colour = shader->getUniformID("u_colour");
    shaderUniform.targetHeight = shader->getUniformID("u_targetHeight");
    shaderUniform.colourRotation = shader->getUniformID("u_rotation");


    /*m_resources.shaders.loadFromString(ShaderID::TreesetLeafShadow, ShadowVertex, ShadowFragment, "#define POINTS\n#define INSTANCING\n#define LEAF_SIZE\n#define ALPHA_CLIP\n#define FAR_DISTANCE 450.0\n");
    shader = &m_resources.shaders.get(ShaderID::TreesetLeafShadow);
    m_windBuffer.addShader(*shader);
    m_bushShadowMaterial = m_resources.materials.add(*shader);

    auto& shadowUniform = m_shaderUniforms[BushShaderID::BushShadow];
    shadowUniform.shaderID = shader->getGLHandle();
    shadowUniform.size = shader->getUniformID("u_leafSize");*/




    m_resources.shaders.loadFromString(BushShaderID::Branch, BranchVertex, BranchFragment, "#define INSTANCING\n#define ALPHA_CLIP\n");
    shader = &m_resources.shaders.get(BushShaderID::Branch);
    m_branchMaterial = m_resources.materials.add(*shader);
    m_resources.materials.get(m_branchMaterial).setProperty("u_noiseTexture", noiseTex);

    cro::Image img;
    img.create(2, 2, cro::Colour::Magenta);
    img.setPixel(0, 0, cro::Colour::Black);
    img.setPixel(1, 1, cro::Colour::Black);
    m_fallbackTexture.loadFromImage(img);
    m_resources.materials.get(m_branchMaterial).setProperty("u_diffuseMap", m_fallbackTexture);

    m_windBuffer.addShader(*shader);
    m_resolutionBuffer.addShader(*shader);
    m_scaleBuffer.addShader(*shader);

    struct Transform final
    {
        Transform(glm::vec3 t, glm::vec3 s, float r)
            : position(t), scale(s), rotation(r) {}
        glm::vec3 position = glm::vec3(0.f);
        glm::vec3 scale = glm::vec3(1.f);
        float rotation = 0.f;
    };

    const std::array transforms =
    {
        Transform(glm::vec3(1.f, 0.f, 4.f), glm::vec3(1.f), 1.f),
        Transform(glm::vec3(-1.f, 0.f, 4.f), glm::vec3(1.2f), 3.f),
        Transform(glm::vec3(0.f, 0.f, -1.5f), glm::vec3(0.85f), 4.5f),
        Transform(glm::vec3(2.f, 0.f, -2.f), glm::vec3(0.5f), 5.5f),
        Transform(glm::vec3(-2.f, 0.f, -2.f), glm::vec3(1.85f), 2.5f),
        Transform(glm::vec3(0.f, 0.f, 5.f), glm::vec3(1.1f), 4.f),
    };

    for (const auto& t : transforms)
    {
        auto& mat = m_instanceTransforms.emplace_back(1.f);
        mat = glm::translate(mat, t.position);
        mat = glm::rotate(mat, t.rotation, cro::Transform::Y_AXIS);
        mat = glm::scale(mat, t.scale);
    }



    //used to render billboards from models
    m_billboardTexture.create(BillboardTargetSize.x, BillboardTargetSize.y);

    //used to render thumbnails of hole models
    //m_thumbnailTexture.create(ThumbnailSize.x, ThumbnailSize.y);

    m_previewTexture.create(PreviewTargetSize.x, PreviewTargetSize.y);
    m_previewTexture.clear(cro::Colour::Magenta);
    m_previewTexture.display();

    if (cro::FileSystem::fileExists(PREVIEW_PATH))
    {
        m_previewAtlas.loadFromFile(PREVIEW_PATH);
        if (m_previewAtlas.getSize() != AtlasSize)
        {
            m_previewAtlas.create(AtlasSize.x, AtlasSize.y);
            LogW << "Atlas texture size incorrect... recreating preview texture" << std::endl;
        }
    }
    else
    {
        m_previewAtlas.create(AtlasSize.x, AtlasSize.y);
    }


    m_collisionDefs[CollisionObject::Sphere] = std::make_unique<cro::ModelDefinition>(m_resources);
    m_collisionDefs[CollisionObject::Sphere]->loadFromFile("assets/editor/models/debug_sphere_wireframe.cmt");

    m_collisionDefs[CollisionObject::Cylinder] = std::make_unique<cro::ModelDefinition>(m_resources);
    m_collisionDefs[CollisionObject::Cylinder]->loadFromFile("assets/editor/models/debug_cylinder_wireframe.cmt");
}

void BushState::createScene()
{
    //totally unnecessary fade out for audio :)
    auto entity = m_gameScene.createEntity();
    entity.addComponent<cro::Callback>().active = true;
    entity.getComponent<cro::Callback>().setUserData<float>(1.f);
    entity.getComponent<cro::Callback>().function =
        [&](cro::Entity e, float dt)
    {
        auto& currTime = e.getComponent<cro::Callback>().getUserData<float>();
        currTime = std::max(0.f, currTime - (dt * 2.f));

        cro::AudioMixer::setPrefadeVolume(currTime, MixerChannel::Vehicles);

        if (currTime == 0)
        {
            e.getComponent<cro::Callback>().active = false;
            m_gameScene.destroyEntity(e);
        }
    };


    //placeholder to help visialise player size
    cro::ModelDefinition md(m_resources);
    if (md.loadFromFile("assets/editor/models/humanoid.cmt"))
    {
        entity = m_gameScene.createEntity();
        entity.addComponent<cro::Transform>();
        md.createModel(entity);

        float offset = entity.getComponent<cro::Model>().getMeshData().boundingBox[0].y;
        entity.getComponent<cro::Transform>().setOrigin({ 0.f, offset, 0.f });
        entity.getComponent<cro::Model>().setRenderFlags(~(RenderFlagsBillboard | RenderFlagsThumbnail));
    }

    if (md.loadFromFile("assets/models/ground_plane.cmt"))
    {
        entity = m_gameScene.createEntity();
        entity.addComponent<cro::Transform>().rotate(cro::Transform::X_AXIS, -90.f * cro::Util::Const::degToRad);
        md.createModel(entity);
        entity.getComponent<cro::Model>().setRenderFlags(~(RenderFlagsBillboard | RenderFlagsThumbnail));
    }


    auto camEnt = m_gameScene.getActiveCamera();
    updateView(camEnt.getComponent<cro::Camera>());
    camEnt.getComponent<cro::Camera>().resizeCallback = std::bind(&BushState::updateView, this, std::placeholders::_1);
    camEnt.getComponent<cro::Camera>().shadowMapBuffer.create(1024, 1024);
    camEnt.getComponent<cro::Camera>().setRenderFlags(cro::Camera::Pass::Final, ~RenderFlagsThumbnail);
    camEnt.getComponent<cro::Camera>().setMaxShadowDistance(20.f);
    camEnt.getComponent<cro::Camera>().setShadowExpansion(10.f);
    camEnt.getComponent<cro::Camera>().setBlurPassCount(1);
    camEnt.getComponent<cro::Transform>().setPosition({ 0.f, 0.5f, 6.f });


    auto sun = m_gameScene.getSunlight();
    sun.getComponent<cro::Transform>().rotate(cro::Transform::Y_AXIS, 35.f * cro::Util::Const::degToRad);
    sun.getComponent<cro::Transform>().rotate(cro::Transform::X_AXIS, -35.f * cro::Util::Const::degToRad);


    //ortho cam for billboard view
    glm::vec2 camSize = glm::vec2(BillboardTargetSize) / PixelsPerMetre;
    m_billboardCamera = m_gameScene.createEntity();
    m_billboardCamera.addComponent<cro::Transform>().setPosition({0.f, 0.f, 3.f});
    m_billboardCamera.addComponent<cro::Camera>().setOrthographic(-(camSize.x) / 2.f, camSize.x / 2.f, 0.f, camSize.y, 0.1f, 16.f);
    m_billboardCamera.getComponent<cro::Camera>().setRenderFlags(cro::Camera::Pass::Final, RenderFlagsBillboard);


    //ortho cam for creating thumbnails
    //m_thumbnailCamera = m_gameScene.createEntity();
    //m_thumbnailCamera.addComponent<cro::Transform>().setPosition({ 0.f, 40.f, 0.f });
    //m_thumbnailCamera.getComponent<cro::Transform>().rotate(cro::Transform::X_AXIS, -90.f * cro::Util::Const::degToRad);
    //m_thumbnailCamera.addComponent<cro::Camera>().setOrthographic(0.f, MapSizeFloat.x, 0.f, MapSizeFloat.y, -0.1f, 50.f);
    //m_thumbnailCamera.getComponent<cro::Camera>().viewport = { 0.f, 0.f, 1.f, 1.f };
    //m_thumbnailCamera.getComponent<cro::Camera>().setRenderFlags(cro::Camera::Pass::Final, RenderFlagsThumbnail);

    //creates previews of models for the UI
    m_previewCamera = m_gameScene.createEntity();
    m_previewCamera.addComponent<cro::Transform>().setPosition({ 0.f, 0.f, 3.f });
    m_previewCamera.addComponent<cro::Camera>().setRenderFlags(cro::Camera::Pass::Final, RenderFlagsBillboard);
}

void BushState::updatePreview()
{
    if (m_models[1].isValid())
    {
        glUseProgram(m_shaderUniforms[BushShaderID::Bush].shaderID);
        glUniform1f(m_shaderUniforms[BushShaderID::Bush].size, m_treeset.leafSize * m_previewScaleMultiplier);
        
        auto oldCam = m_gameScene.setActiveCamera(m_previewCamera);
        m_previewTexture.clear(cro::Colour(0.f, 0.f, 0.f, 0.2f));
        m_gameScene.render();
        m_previewTexture.display();
        m_gameScene.setActiveCamera(oldCam);

        const auto x = m_editorMode.activeSlot * PreviewTargetSize.x;
        const auto y = m_editorMode.mode * PreviewTargetSize.y;
        m_previewAtlas.update(m_previewTexture.getTexture(), x, y);

        m_previewAtlas.saveToFile(PREVIEW_PATH);
    }
}

void BushState::updateView(cro::Camera& cam3D)
{
    const glm::vec2 size(cro::App::getWindow().getSize());

    //90 deg in x (glm expects fov in y)
    //set this far distance to be similar to the game so we get the same sort of depth buffer
    cam3D.setPerspective(50.6f * cro::Util::Const::degToRad, (size.x - PropertiesPanelWidth) / size.y, 0.1f, 40.f); 
    cam3D.viewport.left = PropertiesPanelWidth / size.x;
    cam3D.viewport.bottom = 0.f;
    cam3D.viewport.width = 1.f - cam3D.viewport.left;
    cam3D.viewport.height = 1.f;

    //set the correct renderable height in the shader
    //auto targetHeight = static_cast<float>(cro::App::getWindow().getSize().y) * size.y;
    glUseProgram(m_shaderUniforms[BushShaderID::Bush].shaderID);
    glUniform1f(m_shaderUniforms[BushShaderID::Bush].targetHeight, /*targetHeight*/size.y);

    ResolutionData rd;
    rd.resolution = cro::App::getWindow().getSize();
    rd.nearFadeDistance = 0.2f;
    m_resolutionBuffer.setData(rd);

    //resize the background quad
    //m_backgroundQuad.setScale(cro::App::getWindow().getSize() / glm::uvec2(m_backgroundQuad.getSize()));
}

void BushState::recentreCamera(glm::vec3 target)
{
    if (!m_recentreActive)
    {
        m_recentreActive = true;
        auto& tx = m_gameScene.getActiveCamera().getComponent<cro::Transform>();
        const auto startPos = tx.getPosition();
        const auto endPos = target - (tx.getForwardVector() * DefaultCameraOffset);

        auto entity = m_gameScene.createEntity();
        entity.addComponent<cro::Callback>().active = true;
        entity.getComponent<cro::Callback>().setUserData<float>(0.f);
        entity.getComponent<cro::Callback>().function =
            [this, startPos, endPos](cro::Entity e, float dt)
            {
                auto& progress = e.getComponent<cro::Callback>().getUserData<float>();
                progress = std::min(1.f, progress + (dt * 10.f));

                auto& tx = m_gameScene.getActiveCamera().getComponent<cro::Transform>();
                tx.setPosition(glm::mix(startPos, endPos, progress));

                if (progress == 1)
                {
                    m_arcBall.offset = DefaultCameraOffset;
                    tx.setPosition(endPos);
                    m_recentreActive = false;
                    e.getComponent<cro::Callback>().active = false;
                    m_gameScene.destroyEntity(e);
                }
            };
    }
}

void BushState::registerWindows()
{
    /*auto& menuBar = m_windows.emplace_back();
    menuBar.visible = true;
    menuBar.draw = std::bind(&BushState::drawMenuBar, this, std::placeholders::_1);*/

    //we need to track these indices so we can use the menu bar etc to toggle visiblity
    m_windowIndices[WindowIndex::Properties] = static_cast<std::int32_t>(m_windows.size());
    auto& properties = m_windows.emplace_back();
    properties.visible = true;
    properties.draw = std::bind(&BushState::drawProperties, this, std::placeholders::_1);

    m_windowIndices[WindowIndex::Billboard] = static_cast<std::int32_t>(m_windows.size());
    auto& billboard = m_windows.emplace_back();
    billboard.draw = std::bind(&BushState::drawBillboard, this, std::placeholders::_1);

    /*m_windowIndices[WindowIndex::Thumbnails] = static_cast<std::int32_t>(m_windows.size());
    auto& thumbnail = m_windows.emplace_back();
    thumbnail.draw = std::bind(&BushState::drawThumbnail, this, std::placeholders::_1);*/

    m_windowIndices[WindowIndex::Help] = static_cast<std::int32_t>(m_windows.size());
    auto& help = m_windows.emplace_back();
    help.draw = std::bind(&BushState::drawHelp, this, std::placeholders::_1);

    m_windowIndices[WindowIndex::ImportModel] = static_cast<std::int32_t>(m_windows.size());
    m_windows.emplace_back().draw = std::bind(&BushState::drawImportModal, this, std::placeholders::_1);

    m_windowIndices[WindowIndex::OpenModel] = static_cast<std::int32_t>(m_windows.size());
    m_windows.emplace_back().draw = std::bind(&BushState::drawOpenModal, this, std::placeholders::_1);

    m_windowIndices[WindowIndex::SavePreset] = static_cast<std::int32_t>(m_windows.size());
    m_windows.emplace_back().draw = std::bind(&BushState::drawSaveModal, this, std::placeholders::_1);

    m_windowIndices[WindowIndex::OpenPreset] = static_cast<std::int32_t>(m_windows.size());
    m_windows.emplace_back().draw = std::bind(&BushState::drawPresetModal, this, std::placeholders::_1);

    loadWindowStates();
}

void BushState::drawUI()
{
    drawMenuBar();
    drawInfoBar(m_projectSettings.messageColour);

    for (auto& window : m_windows)
    {
        if (window.visible)
        {
            window.draw(&window.visible);
        }
    }


    ImGuiIO& io = ImGui::GetIO();
    ImGuizmo::SetRect(PropertiesPanelWidth, 0.f, io.DisplaySize.x - PropertiesPanelWidth, io.DisplaySize.y);

    drawCollisionManipulator();
    //drawViewMainpulator();

    drawBackgroundColour(m_editorSettings.backgroundColour, &m_editorSettings.drawBackgroundPicker);
}

void BushState::exportModel(std::int32_t targetSlot, const cro::GltfImport::ImportResult& modelData)
{
    cro::Detail::ModelBinary::HeaderV2 header;
    header.meshOffset = sizeof(header); //hmm this seems like it ought to be a constant value...
    header.primitiveType = modelData.primitiveType;

    std::vector<std::uint32_t> indexSizes;
    std::vector<std::uint32_t> indexData;
    for (const auto& i : modelData.indices)
    {
        indexSizes.push_back(static_cast<std::uint32_t>(i.size()));
        indexData.insert(indexData.end(), i.begin(), i.end());
    }


    cro::Detail::ModelBinary::MeshHeader meshHeader;
    meshHeader.flags = modelData.attributeFlags;
    meshHeader.indexArrayCount = static_cast<std::uint16_t>(indexSizes.size());
    meshHeader.indexArrayOffset = header.meshOffset
        + static_cast<std::uint32_t>(sizeof(meshHeader)
            + (indexSizes.size() * sizeof(std::uint32_t))
            + (modelData.vertexData.size() * sizeof(float)));

    cro::Detail::ModelBinary::BinaryDataCollection data;
    data.header = &header;
    data.meshHeader = &meshHeader;
    data.vertexData = modelData.vertexData;
    data.indexData = indexData;
    data.indexSizes = indexSizes;

    const auto targetStr = std::to_string(targetSlot);
    auto path = m_projectSettings.workingDirectory / "golf/treesets" / m_projectSettings.id / (targetStr + ".cmb");
    if (cro::Detail::ModelBinary::write(path, data))
    {
        cro::ConfigFile cfg("model");
        cfg.setId(targetStr);
        cfg.addProperty("mesh").setValue(path.filename());
        cfg.addProperty("cast_shadows").setValue(true);

        for (auto i = 0u; i < indexSizes.size(); ++i)
        {
            auto* obj = cfg.addObject("material");
            obj->setId("Unlit");
            obj->addProperty("name").setValue("Untitled");
            obj->addProperty("colour").setValue(glm::vec4(1.f));
            obj->addProperty("depth_test").setValue(true);
            obj->addProperty("vertex_coloured").setValue(true);
            obj->addProperty("blendmode").setValue("none");
        }

        path.replace_extension("cmt");
        cfg.saveToFile(path);

        loadModel(path);
        setWindowTitle(TitleType::ModelOpened, targetSlot);
    }
}

void BushState::loadModel(const std::filesystem::path& path)
{
    if (m_models[0].isValid())
    {
        m_gameScene.destroyEntity(m_models[0]);
        m_gameScene.destroyEntity(m_models[1]);
        m_gameScene.destroyEntity(m_models[2]);
        m_rotation = 0.f;
        m_materials.clear();

        for (auto& o : m_collisionObjects)
        {
            m_gameScene.destroyEntity(o.preview);
        }
        m_collisionObjects.clear();
    }


    cro::ModelDefinition md(m_resources);
    if (md.loadFromFile(path, false, false, true))
    {
        //base model on left
        cro::Entity entity = m_gameScene.createEntity();
        entity.addComponent<cro::Transform>();
        md.createModel(entity);
        entity.getComponent<cro::Model>().setRenderFlags(~(RenderFlagsBillboard | RenderFlagsThumbnail));
        m_models[0] = entity;

        float radius = m_models[0].getComponent<cro::Model>().getMeshData().boundingSphere.radius;
        radius *= 1.1f;
        entity.getComponent<cro::Transform>().setPosition({ -radius, 0.f, 0.f });

        m_materials.resize(entity.getComponent<cro::Model>().getMeshData().submeshCount);

        //same model with bush shader (instanced)
        md.loadFromFile(path, true/*, false, true*/); //don't force reload  here as we actually want to recycle the model loaded above...

        for (auto i = 1u; i < m_models.size(); ++i)
        {
            entity = m_gameScene.createEntity();
            entity.addComponent<cro::Transform>().setScale(glm::vec3(m_treeset.scale));
            md.createModel(entity);
            entity.getComponent<cro::Model>().setRenderFlags(~RenderFlagsThumbnail);

            entity.getComponent<cro::Transform>().setPosition({ radius, 0.f, 0.f });


            auto* meshData = &entity.getComponent<cro::Model>().getMeshData();

            //set branch as default
            for (auto j = 0u; j < meshData->submeshCount; ++j)
            {
                auto mat = m_resources.materials.get(m_branchMaterial);
                mat.doubleSided = true;
                if (md.getMaterial(j)->properties.count("u_diffuseMap"))
                {
                    cro::TextureID tid(md.getMaterial(j)->properties.at("u_diffuseMap").second.textureID);
                    mat.setProperty("u_diffuseMap", tid);
                }
                else
                {
                    mat.setProperty("u_diffuseMap", m_fallbackTexture);
                }
                entity.getComponent<cro::Model>().setMaterial(j, mat);

                m_materials[j].materials[0] = mat;
                m_materials[j].materials[1] = m_resources.materials.get(m_bushMaterial);
                m_materials[j].materials[1].doubleSided = true;

                m_materials[j].activeMaterial = std::min(j, 1u);
            }

            m_models[i] = entity;
        }

        m_models[1].getComponent<cro::Model>().setInstanceTransforms({ glm::mat4(1.f) });
        m_models[2].getComponent<cro::Model>().setInstanceTransforms(m_instanceTransforms);
        m_models[2].getComponent<cro::Model>().setHidden(true);

        m_treeset.modelPath = cro::FileSystem::getFileName(path);


        //prep the other cameras used for billboard and thumbnail generation
        m_billboardCamera.getComponent<cro::Transform>().setPosition({ radius, 0.f, 9.f });
        m_previewCamera.getComponent<cro::Transform>().setPosition(m_billboardCamera.getComponent<cro::Transform>().getPosition());

        const auto bounds = m_models[1].getComponent<cro::Model>().getMeshData().boundingBox;
        const float height = std::ceil(bounds[1].y - bounds[0].y);
        const float width = std::ceil(bounds[1].x - bounds[0].x);

        const glm::vec2 windowSize = glm::vec2(cro::App::getWindow().getSize());
        const glm::vec2 targetSize = glm::vec2(PreviewTargetSize);

        float size = height;
        m_previewScaleMultiplier = targetSize.y / windowSize.y;

        if (width > height)
        {
            size = width;
            m_previewScaleMultiplier = targetSize.x / windowSize.x;
        }
        m_previewCamera.getComponent<cro::Camera>().setOrthographic(-size / 2.f, size / 2.f, 0.f, size, 0.1f, 16.f);



        //set up the preview materials
        for (auto i = 0u; i < m_materials.size(); ++i)
        {
            applyMaterial(i);
        }
        m_editorMode.mode = EditorMode::Model;


        //reset leaf colour
        glUseProgram(m_shaderUniforms[BushShaderID::Bush].shaderID);
        glUniform3f(m_shaderUniforms[BushShaderID::Bush].colour, 1.f, 1.f, 1.f);
    }
    else
    {
        cro::FileSystem::showMessageBox("Error", "Failed opening model");
        m_treeset = {};
    }
}

void BushState::loadPreset(const std::filesystem::path& path)
{
    const auto workingDir = cro::FileSystem::getFilePath(path);
    m_treeset.scale = 1.f;

    cro::ConfigFile cfg;
    if (cfg.loadFromFile(path))
    {
        m_treeset = {};

        std::vector<std::uint32_t> branchIndices;
        std::vector<std::uint32_t> leafIndices;


        const auto& props = cfg.getProperties();
        for (const auto& p : props)
        {
            const auto& name = p.getName();
            if (name == "model")
            {
                m_treeset.modelPath = p.getValue<std::filesystem::path>();
            }
            else if (name == "texture")
            {
                m_treeset.texturePath = p.getValue<std::filesystem::path>();
            }
            else if (name == "colour")
            {
                m_treeset.colour = p.getValue<glm::vec3>();
                for (auto i = 0; i < 3; ++i)
                {
                    m_treeset.colour[i] = std::min(1.f, std::max(0.f, m_treeset.colour[i]));
                }
            }
            else if (name == "colour_rotation")
            {
                m_treeset.colourRotation = std::clamp(p.getValue<float>(), 0.f, 1.f);
            }
            else if (name == "randomness")
            {
                m_treeset.randomAmount = std::max(0.02f, std::min(1.f, p.getValue<float>()));
            }
            else if (name == "leaf_size")
            {
                m_treeset.leafSize = std::max(0.01f, std::min(1.f, p.getValue<float>()));
            }
            else if (name == "branch_index")
            {
                branchIndices.push_back(p.getValue<std::uint32_t>());
            }
            else if (name == "leaf_index")
            {
                leafIndices.push_back(p.getValue<std::uint32_t>());
            }
            else if (name == "scale")
            {
                m_treeset.scale = std::max(MinModelScale, p.getValue<float>());
            }
        }

        //NOTE this clears collision objects so they need to be loaded afterwards!
        loadModel(workingDir / m_treeset.modelPath);
        if (m_leafTexture.loadFromFile(workingDir / m_treeset.texturePath))
        {
            m_textureSourcePath.clear(); //so we don't try copying an existing file
        }
        else
        {
            //use the fallback
            m_textureSourcePath = std::filesystem::current_path() / "assets/editor/treesets";
        }
        if (m_models[1].isValid())
        {
            std::vector<CollisionObject> collisionObjects;
            const auto& objs = cfg.getObjects();
            for (const auto& obj : objs)
            {
                if (obj.getName() == "collision")
                {
                    auto& collisionObj = collisionObjects.emplace_back();
                    collisionObj.preview = m_gameScene.createEntity();
                    auto& tx = collisionObj.preview.addComponent<cro::Transform>();

                    const auto& colProps = obj.getProperties();
                    for (const auto& p : colProps)
                    {
                        const auto& name = p.getName();
                        if (name == "type")
                        {
                            collisionObj.type = std::clamp(p.getValue<std::int32_t>(), 0, CollisionObject::TypeCount - 1);
                        }
                        else if (name == "position")
                        {
                            tx.setPosition(p.getValue<glm::vec3>());
                        }
                        else if (name == "radius")
                        {
                            auto scale = tx.getScale();
                            scale.x = scale.z = p.getValue<float>();
                            tx.setScale(scale);
                        }
                        else if (name == "height")
                        {
                            auto scale = tx.getScale();
                            scale.y = p.getValue<float>();
                            tx.setScale(scale);
                        }
                        else if (name == "rotation")
                        {
                            const auto r = p.getValue<glm::vec4>();
                            glm::quat q = glm::quat();

                            //to this day I still can't say for sure whether
                            //the W component is first or last, so we'll assign
                            //component wise just to be sure.
                            q.x = r.x;
                            q.y = r.y;
                            q.z = r.z;
                            q.w = r.w;

                            tx.setRotation(q);
                        }
                    }

                    if (collisionObj.type == CollisionObject::Sphere)
                    {
                        auto scale = tx.getScale();
                        scale.y = scale.x;
                        tx.setScale(scale);
                    }
                }
            }

            if (!collisionObjects.empty())
            {
                collisionObjects.swap(m_collisionObjects);
            }

            for (auto& o : m_collisionObjects)
            {
                m_collisionDefs[o.type]->createModel(o.preview);
                o.preview.getComponent<cro::Model>().setRenderFlags(~RenderFlagsBillboard);
                m_models[1].getComponent<cro::Transform>().addChild(o.preview.getComponent<cro::Transform>());
            }
            selectCollisionObject(0);
        }

        //look at material slots and apply correct material to submesh
        for (auto b : branchIndices)
        {
            if (b < m_materials.size())
            {
                m_materials[b].activeMaterial = 0;
            }
        }

        for (auto l : leafIndices)
        {
            if (l < m_materials.size())
            {
                m_materials[l].activeMaterial = 1;
            }
        }


        for (auto j = 1u; j < m_models.size(); ++j)
        {
            for (auto i = 0u; i < m_materials.size(); ++i)
            {
                m_models[j].getComponent<cro::Model>().setMaterial(i, m_materials[i].materials[m_materials[i].activeMaterial]);
                m_models[j].getComponent<cro::Model>().getMeshData().indexData[i].primitiveType =
                    m_materials[i].activeMaterial ? GL_POINTS : GL_TRIANGLES;
            }
        }


        glUseProgram(m_shaderUniforms[BushShaderID::Bush].shaderID);
        glUniform1f(m_shaderUniforms[BushShaderID::Bush].randomness, m_treeset.randomAmount);
        glUniform1f(m_shaderUniforms[BushShaderID::Bush].size, m_treeset.leafSize);
        glUniform3f(m_shaderUniforms[BushShaderID::Bush].colour, m_treeset.colour.r, m_treeset.colour.g, m_treeset.colour.b);
        glUniform1f(m_shaderUniforms[BushShaderID::Bush].colourRotation, m_treeset.colourRotation);

        m_lastTreeset = path.filename();
        m_editorMode.mode = EditorMode::Preset;
    }
}

void BushState::savePreset(const std::filesystem::path& path)
{
    auto dstTexture = std::filesystem::path("leaf_" + path.filename().string());
    dstTexture.replace_extension(m_treeset.texturePath.extension());

    cro::ConfigFile cfg("m_treeset");
    cfg.addProperty("model").setValue(m_treeset.modelPath);
    cfg.addProperty("texture").setValue(dstTexture);
    cfg.addProperty("colour").setValue(m_treeset.colour);
    cfg.addProperty("colour_rotation").setValue(m_treeset.colourRotation);
    cfg.addProperty("randomness").setValue(m_treeset.randomAmount);
    cfg.addProperty("leaf_size").setValue(m_treeset.leafSize);
    cfg.addProperty("scale").setValue(m_treeset.scale);

    for (auto i = 0u; i < m_materials.size(); ++i)
    {
        if (m_materials[i].activeMaterial == 0)
        {
            cfg.addProperty("branch_index").setValue(i);
        }
        else
        {
            cfg.addProperty("leaf_index").setValue(i);
        }
    }

    for (const auto& obj : m_collisionObjects)
    {
        const auto& tx = obj.preview.getComponent<cro::Transform>();

        auto* co = cfg.addObject("collision");
        co->addProperty("type").setValue(obj.type);
        co->addProperty("position").setValue(tx.getPosition());
        co->addProperty("radius").setValue(tx.getScale().x);
        co->addProperty("height").setValue(tx.getScale().y);
        co->addProperty("rotation").setValue(glm::vec4(tx.getRotation().x, tx.getRotation().y, tx.getRotation().z, tx.getRotation().w));
    }

    if (cfg.saveToFile(path))
    {
        m_lastTreeset = path;
        m_editorMode.mode = EditorMode::Preset;

        const auto exportDefaultTexture = 
            [](const std::filesystem::path& dst)
            {
                const std::filesystem::path src = "assets/editor/treesets/default_leaf.png";
                cro::IOStream file;
                if (file.open(src, "rb"))
                {
                    const auto size = SDL_GetIOSize(file.filePtr());
                    std::vector<std::byte> buffer(size);
                    SDL_ReadIO(file.filePtr(), buffer.data(), size);

                    file.close();

                    if (file.open(dst, "wb"))
                    {
                        SDL_WriteIO(file.filePtr(), buffer.data(), size);
                        LogI << "Treeset: Copied default texture" << std::endl;
                    }
                }
            };

        //copy the leaf texture to the output
        std::filesystem::path src;
        auto dst = path.parent_path() / dstTexture;

        if (!m_textureSourcePath.empty())
        {
            src = m_textureSourcePath / m_treeset.texturePath;
            if (!cro::FileSystem::fileExists(src))
            {
                //use the default - as this is packed in the assets
                //data we can't do a straight filesystem copy...
                src.clear();
                dst.replace_extension(".png");
                exportDefaultTexture(dst);
            }
        }
        else
        {
            //copy default (though this might be empty if it was previously copied)
            if (!cro::FileSystem::fileExists(dst))
            {
                src.clear();
                dst.replace_extension(".png");
                exportDefaultTexture(dst);
            }
        }

        if (!src.empty())
        {
            std::error_code ec;
            std::filesystem::copy_file(src, dst, std::filesystem::copy_options::overwrite_existing, ec);

            if (ec)
            {
                LogE << "Failed to copy texture to project directory: " << ec.message() << std::endl;
            }
        }

        //slight delay before updating thumbnail
        auto entity = m_gameScene.createEntity();
        entity.addComponent<cro::Callback>().active = true;
        entity.getComponent<cro::Callback>().setUserData<std::int32_t>(2);
        entity.getComponent<cro::Callback>().function =
            [this](cro::Entity e, float)
            {
                auto& count = e.getComponent<cro::Callback>().getUserData<std::int32_t>();
                count--;

                if (count == 0)
                {
                    updatePreview();
                    e.getComponent<cro::Callback>().active = false;
                    m_gameScene.destroyEntity(e);
                }
            };
    }
}

void BushState::applyMaterial(std::uint32_t idx)
{
    for (auto j = 1u; j < m_models.size(); ++j)
    {
        m_models[j].getComponent<cro::Model>().setMaterial(idx, m_materials[idx].materials[m_materials[idx].activeMaterial]);
        m_models[j].getComponent<cro::Model>().getMeshData().indexData[idx].primitiveType =
            m_materials[idx].activeMaterial ? GL_POINTS : GL_TRIANGLES;

        //TODO if this is a leaf material set the leaf shadow shader, else set the default one
    }
}

void BushState::importBranchTexture(const std::filesystem::path& path)
{
    //simplest way of checking the texture is valid
    cro::Texture temp;
    if (temp.loadFromFile(path))
    {
        auto& tex = m_resources.textures.get(path);
        for (auto& mat : m_materials)
        {
            mat.materials[MaterialSlot::Branch].setProperty("u_diffuseMap", tex);
        }
        m_resources.materials.get(m_branchMaterial).setProperty("u_diffuseMap", tex);

        applyMaterial(MaterialSlot::Branch);

        auto outFile = std::filesystem::path("branch_" + std::to_string(m_editorMode.activeSlot));
        outFile.replace_extension(path.extension());

        std::error_code ec;
        std::filesystem::copy_file(path, m_projectSettings.workingDirectory / "golf/treesets" / m_projectSettings.id / outFile, std::filesystem::copy_options::overwrite_existing, ec);
        if (ec)
        {
            LogE << "Failed copying branch texture: " << ec.message() << std::endl;
        }

        m_openFilePaths[OpenDialogueState::Texture] = path;

        const auto modelPath = createFilePath(m_editorMode.activeSlot, ".cmt");
        cro::ConfigFile cfg;
        if (cfg.loadFromFile(modelPath))
        {
            //it's technically possible to have non-material objects
            //in the config so we need to count around them...
            std::int32_t materialIndex = 0;
            auto& objects = cfg.getObjects();
            for (auto i = 0u; i < objects.size(); ++i)
            {
                if (objects[i].getName() == "material")
                {
                    if (m_materials[materialIndex].activeMaterial == MaterialSlot::Branch)
                    {
                        if (auto* prop = objects[i].findProperty("diffuse");
                            prop != nullptr)
                        {
                            prop->setValue(outFile);
                        }
                        else
                        {
                            objects[i].addProperty("diffuse").setValue(outFile);
                        }

                        if (auto* prop = objects[i].findProperty("vertex_coloured");
                            prop != nullptr)
                        {
                            prop->setValue(false);
                        }
                    }

                    materialIndex++;
                }
            }
            cfg.saveToFile(modelPath);

            //slight delay to update thumbnail
            auto entity = m_gameScene.createEntity();
            entity.addComponent<cro::Callback>().active = true;
            entity.getComponent<cro::Callback>().setUserData<std::int32_t>(2);
            entity.getComponent<cro::Callback>().function =
                [this](cro::Entity e, float)
                {
                    auto& count = e.getComponent<cro::Callback>().getUserData<std::int32_t>();
                    count--;

                    if (count == 0)
                    {
                        updatePreview();
                        e.getComponent<cro::Callback>().active = false;
                        m_gameScene.destroyEntity(e);
                    }
                };
        }
        else
        {
            LogE << "Failed updating material properties for model" << std::endl;
        }
    }
}

//void BushState::createThumbnails()
//{
//    if (!cro::FileSystem::directoryExists("assets/golf/thumbs"))
//    {
//        LogI << "creating directory..." << std::endl;
//        cro::FileSystem::createDirectory("assets/golf/thumbs");
//    }
//
//    std::vector<std::filesystem::path> inPaths;
//    std::vector<std::filesystem::path> outPaths;
//
//    //TODO a better predicate than converting to string
//    auto dirs = cro::FileSystem::listDirectories("assets/golf/courses");
//    dirs.erase(std::remove_if(dirs.begin(), dirs.end(), [](const std::filesystem::path& s) {return s.u8string().find(u8"course_") == std::u8string::npos; }), dirs.end());
//
//    for (const auto& dir : dirs)
//    {
//        auto path = "assets/golf/courses/" / dir / "course.data";
//        if (cro::FileSystem::fileExists(path))
//        {
//            inPaths.push_back(path);
//
//            path = "assets/golf/thumbs" / dir;
//            if (!cro::FileSystem::directoryExists(path))
//            {
//                LogI << "creating directory " << dir << "..." << std::endl;
//                cro::FileSystem::createDirectory(path);
//            }
//            outPaths.push_back(path);
//
//            path += "hires/";
//            if (!cro::FileSystem::directoryExists(path))
//            {
//                LogI << "creating directory " << dir << "..." << std::endl;
//                cro::FileSystem::createDirectory(path);
//            }
//        }
//    }
//
//    std::array<std::uint32_t, 3*6> flagBytes =
//    {
//        0xfff8e1ff, 0x00000000, 0x00000000,
//        0xfff8e1ff, 0x00000000, 0x00000000,
//        0xfff8e1ff, 0x00000000, 0x00000000,
//        0xfff8e1ff, 0x00000000, 0x00000000,
//        0xfff8e1ff, 0xb83530ff, 0xb83530ff,
//        0xfff8e1ff, 0xb83530ff, 0xb83530ff,
//    };
//    cro::Image img;
//    img.loadFromMemory(reinterpret_cast<const uint8_t*>(flagBytes.data()), 3, 6, cro::ImageFormat::RGBA);
//    cro::Texture tex;
//    tex.loadFromImage(img);
//    cro::SimpleQuad flagQuad(tex);
//
//    cro::RenderTexture bufferTexture;
//    bufferTexture.create(ThumbnailSize.x, ThumbnailSize.y);
//    cro::SimpleQuad bufferQuad(bufferTexture.getTexture());
//
//    cro::RenderTexture bufferTextureHigh;
//    bufferTextureHigh.create(ThumbnailSize.x * 8, ThumbnailSize.y * 8);
//
//    auto unlitShader = m_resources.shaders.loadBuiltIn(cro::ShaderResource::BuiltIn::Unlit, cro::ShaderResource::BuiltInFlags::DiffuseMap);
//    auto matID = m_resources.materials.add(m_resources.shaders.get(unlitShader));
//    auto material = m_resources.materials.get(matID);
//
//    static constexpr glm::vec3 MapCentre(MapSizeFloat.x / 2.f, 0.f, -MapSizeFloat.y / 2.f);
//
//    cro::ModelDefinition md(m_resources);
//    auto oldCam = m_gameScene.setActiveCamera(m_thumbnailCamera);
//    for(auto i = 0u; i < inPaths.size(); ++i)
//    {
//        const auto& inPath = inPaths[i];
//        const auto& outPath = outPaths[i];
//
//        cro::ConfigFile cfg;
//        if (cfg.loadFromFile(inPath))
//        {
//            std::vector<std::string> holes;
//            const auto& props = cfg.getProperties();
//            for (const auto& p : props)
//            {
//                if (p.getName() == "hole")
//                {
//                    holes.push_back(p.getValue<std::string>());
//                }
//            }
//
//            for (const auto& hole : holes)
//            {
//                cro::ConfigFile holeFile;
//                holeFile.loadFromFile(hole);
//
//                if (auto* model = holeFile.findProperty("model"); model != nullptr)
//                {
//                    auto modelPath = model->getValue<std::string>();
//
//                    if (md.loadFromFile(modelPath))
//                    {
//                        auto entity = m_gameScene.createEntity();
//                        entity.addComponent<cro::Transform>().setPosition(MapCentre);
//                        md.createModel(entity);
//                        entity.getComponent<cro::Model>().setRenderFlags(RenderFlagsThumbnail);
//
//                        //because we've started using material colours to affect
//                        //the in-game material properties, we need to reset the
//                        //material to the default unlit.
//                        for (auto j = 0u; j < entity.getComponent<cro::Model>().getMeshData().submeshCount; ++j)
//                        {
//                            applyMaterialData(md, material, j);
//                            entity.getComponent<cro::Model>().setMaterial(j, material);
//                        }
//
//
//                        const auto& bounds = entity.getComponent<cro::Model>().getMeshData().boundingBox;
//                        auto o = bounds.getCentre();
//                        o.y = 0.f;
//                        entity.getComponent<cro::Transform>().setOrigin(o);
//
//                        auto size = bounds[1] - bounds[0];
//                        //size.z *= -1.f;
//
//                        const float scaleX = /*std::max(1.f, std::floor*/(MapSizeFloat.x / size.x);//);
//                        const float scaleY = /*std::max(1.f, std::floor*/(MapSizeFloat.y / size.z);//);
//
//                        const float scale = std::min(scaleX, scaleY);
//                        entity.getComponent<cro::Transform>().setScale(glm::vec3(scale));
//
//                        glm::vec3 flagPos = glm::vec3(0.f);
//                        auto* flag = holeFile.findProperty("pin");
//                        if (flag)
//                        {
//                            flagPos = flag->getValue<glm::vec3>();
//
//                            flagPos *= scale;
//                            flagPos -= o * scale;
//                            flagPos += MapCentre;
//
//                            flagQuad.setPosition({ flagPos.x / (MapSizeFloat.x / ThumbnailSize.x), -flagPos.z / (MapSizeFloat.y / ThumbnailSize.y)});
//                        }
//
//
//
//                        m_gameScene.simulate(0.f);
//
//                        bufferTexture.clear(cro::Colour::Transparent);
//                        m_gameScene.render();
//                        bufferTexture.display();
//
//                        bufferTextureHigh.clear(WaterColour);
//                        m_gameScene.render();
//                        bufferTextureHigh.display();
//
//                        m_thumbnailTexture.clear(/*cro::Colour(std::uint8_t(39), 56, 153)*/cro::Colour::Transparent);
//                        bufferQuad.setPosition({ 2.f, -2.f });
//                        bufferQuad.setColour(DropShadowColour); //constify this - same as minimap in GolfStateUI.cpp
//                        bufferQuad.draw();
//                        bufferQuad.setPosition({ 0.f, 0.f });
//                        bufferQuad.setColour(cro::Colour::White);
//                        bufferQuad.draw();
//                        flagQuad.draw();
//                        m_thumbnailTexture.display();
//
//                        std::string fileName = U8PATH_CAST(cro::FileSystem::getFileName(hole));
//                        fileName = fileName.substr(0, fileName.find_last_of('.'));
//                        m_thumbnailTexture.saveToFile(outPath / fileName / ".png");
//
//                        bufferTextureHigh.saveToFile(outPath / "hires" / fileName / ".png");
//
//                        m_gameScene.destroyEntity(entity);
//                        m_gameScene.simulate(0.f);
//                    }
//                }
//            }
//        }
//
//    }
//    m_gameScene.setActiveCamera(oldCam);
//
//    cro::App::getInstance().resetFrameTime();
//}