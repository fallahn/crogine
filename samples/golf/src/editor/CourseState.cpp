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

#include "CourseState.hpp"
#include "EditorUtils.hpp"
#include "../golf/MoonPhase.hpp"
#include "../golf/PoissonDisk.hpp"
#include "../golf/SharedStateData.hpp"

#include <crogine/detail/IOStream.hpp>

#include <crogine/ecs/components/Camera.hpp>
#include <crogine/ecs/components/Callback.hpp>
#include <crogine/ecs/components/Drawable2D.hpp>
#include <crogine/ecs/components/LightVolume.hpp>
#include <crogine/ecs/components/Model.hpp>
#include <crogine/ecs/components/Sprite.hpp>
#include <crogine/ecs/components/Transform.hpp>

#include <crogine/ecs/systems/AudioSystem.hpp>
#include <crogine/ecs/systems/BillboardSystem.hpp>
#include <crogine/ecs/systems/CameraSystem.hpp>
#include <crogine/ecs/systems/CallbackSystem.hpp>
#include <crogine/ecs/systems/ModelRenderer.hpp>
#include <crogine/ecs/systems/RenderSystem2D.hpp>
#include <crogine/ecs/systems/ShadowMapRenderer.hpp>
#include <crogine/ecs/systems/SkeletalAnimator.hpp>
#include <crogine/ecs/systems/SpriteSystem2D.hpp>

#include <crogine/graphics/CircleMeshBuilder.hpp>
#include <crogine/graphics/Image.hpp>
#include <crogine/util/Constants.hpp>

namespace pd = thinks;

namespace
{
#include "../golf/shaders/BillboardShader.inl"
#include "../golf/shaders/CelShader.inl"
#include "../golf/shaders/CloudShader.inl"
#include "../golf/shaders/CompositeShader.inl"
#include "../golf/shaders/Glass.inl"
#include "../golf/shaders/LensFlare.inl"
#include "../golf/shaders/ShaderIncludes.inl"
#include "../golf/shaders/ShadowMapping.inl"
#include "../golf/shaders/TerrainShader.inl"
#include "../golf/shaders/TreeShader.inl"
#include "../golf/shaders/WaterShader.inl"
#include "../golf/shaders/Weather.inl"

    constexpr float MinCameraDistance = 10.f;
    constexpr float MinCamDist2 = MinCameraDistance * MinCameraDistance;

    constexpr float MaxCameraDistance = 25.f;
    constexpr float MaxCamDist2 = MaxCameraDistance * MaxCameraDistance;

    constexpr float MinCameraHeight = 2.5f;
    constexpr float MaxCameraHeight = MinCameraHeight + ((MaxCameraDistance - MinCameraDistance) / 2.f);
}

CourseState::CourseState(cro::StateStack& stack, cro::State::Context context, SharedMaterialData& sm, SharedProjectData& ps)
    : cro::State            (stack, context),
    m_sharedMaterials       (sm),
    m_gameScene             (context.appInstance.getMessageBus()),
    m_skyScene              (context.appInstance.getMessageBus()),
    m_uiScene               (context.appInstance.getMessageBus()),
    m_resources             (sm.sharedResources),
    m_terrainBuffer         (TerrainX * TerrainY),
    m_helpWindow            (ps.helpWindow),
    m_projectSettings       (ps.projectSettings),
    m_editorSettings        (ps.editorSettings),
    m_skyboxIndex           (0),
    m_shrubIndex            (0),
    m_treesetPreview        (nullptr),
    m_audioIndex            (0),
    m_archiveDataProgress   (0.f),
    m_exportComplete        (false),
    m_exportSuccess         (false)
{
    context.mainWindow.loadResources([this]() {
        setWindowTitle();
        loadSettings();

        cro::App::getInstance().setClearColour(m_editorSettings.backgroundColour);
        std::fill(m_windowStates.begin(), m_windowStates.end(), std::make_pair(false, std::function<void()>()));

        m_audioPreviewsDay =
        {
            AudioPreview("Environment 01", "Must be mono, loopable and ogg encoded"), AudioPreview("Environment 02", "Must be mono, loopable and ogg encoded"),
            AudioPreview("Environment 03", "Must be mono, loopable and ogg encoded"), AudioPreview("Environment 04", "Must be mono, loopable and ogg encoded"),
            AudioPreview("Environment 05", "Must be mono, loopable and ogg encoded"), AudioPreview("Environment 06", "Must be mono, loopable and ogg encoded"),
            AudioPreview("Incidental  01", "Must be stereo and ogg encoded, used for occasional sounds such as planes flying overhead", 2),
            AudioPreview("Incidental  02", "Must be stereo and ogg encoded, used for occasional sounds such as planes flying overhead", 2),
        };
        m_audioPreviewsNight =
        {
            AudioPreview("Environment 01", "Must be mono, loopable and ogg encoded"), AudioPreview("Environment 02", "Must be mono, loopable and ogg encoded"),
            AudioPreview("Environment 03", "Must be mono, loopable and ogg encoded"), AudioPreview("Environment 04", "Must be mono, loopable and ogg encoded"),
            AudioPreview("Environment 05", "Must be mono, loopable and ogg encoded"), AudioPreview("Environment 06", "Must be mono, loopable and ogg encoded"),
            AudioPreview("Incidental  01", "Must be stereo and ogg encoded, used for occasional sounds such as planes flying overhead", 2),
            AudioPreview("Incidental  02", "Must be stereo and ogg encoded, used for occasional sounds such as planes flying overhead", 2),
        };

        addSystems();
        loadAssets();
        createScene();
        createUI();

    });
}

//public
bool CourseState::handleEvent(const cro::Event& evt)
{
    //handle hotkey/shortcuts here
    if (evt.type == SDL_EVENT_KEY_DOWN
        && !ImGui::GetIO().WantTextInput)
    {
        if (evt.key.mod & SDL_KMOD_CTRL)
        {
            switch (evt.key.key)
            {
            default: break;
            case SDLK_H:
                m_helpWindow.show(HelpWindow::TabIndex::CourseEditor);
                break;
            case SDLK_N:
                //new project
                menuNewProject();
                break;
            case SDLK_O:
                //open project
                menuOpenProject();
                break;
            case SDLK_S:
                //save project
                if (!m_projectSettings.workingDirectory.empty())
                {
                    saveProject(m_projectSettings.workingDirectory);
                }
                break;
            case SDLK_E:
                exportProject();
                break;
            case SDLK_Q:
                confirmQuit();
                break;
            }
        }
        else if (evt.key.mod & SDL_KMOD_SHIFT)
        {
            if (!m_projectSettings.id.empty())
            {
                switch (evt.key.key)
                {
                default: break;
                case SDLK_H:
                    requestStackPush(StateID::EditorHole);
                    break;
                case SDLK_A:
                    menuShowAudioEditor();
                    break;
                case SDLK_B:
                    requestStackPush(StateID::EditorBillboard);
                    break;
                case SDLK_T:
                    requestStackPush(StateID::EditorBush);
                    break;
                case SDLK_S:
                    menuShowShrubEditor();
                    break;
                case SDLK_K:
                    requestStackPush(StateID::EditorSkybox);
                    break;
                case SDLK_N:
                    m_editorSettings.previewNightMode = !m_editorSettings.previewNightMode;
                    toggleNightPreview();
                    break;
                }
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
        confirmSave(); //we can't cance; a quit message here - so we can at least ask to save
        break;
    case SDL_EVENT_MOUSE_WHEEL:
    {
        auto& tx = m_gameScene.getActiveCamera().getComponent<cro::Transform>();
        const float amt = -static_cast<float>(evt.wheel.integer_y);
        tx.move(glm::vec3(0.f, amt / 2.f, amt));

        auto pos = tx.getPosition();
        pos.y = std::clamp(pos.y, MinCameraHeight, MaxCameraHeight);
        pos.z = std::clamp(pos.z, MinCameraDistance, MaxCameraDistance);
        tx.setPosition(pos);
    }
        break;
    }

    //if (evt.type == SDL_EVENT_KEY_DOWN)
    //{
    //    switch (evt.key.key)
    //    {
    //    default: break;
    //    case SDLK_BACKSPACE:
    //    case SDLK_ESCAPE:
    //        requestStackClear();
    //        requestStackPush(0);
    //        break;
    //    }
    //}

    m_gameScene.forwardEvent(evt);
    m_skyScene.forwardEvent(evt);
    m_uiScene.forwardEvent(evt);
    return true;
}

void CourseState::handleMessage(const cro::Message& msg)
{
    switch (msg.id)
    {
    default: break;
    case cro::Message::StateMessage:
    {
        const auto& data = msg.getData<cro::Message::StateEvent>();
        if (data.action == cro::Message::StateEvent::Popped)
        {
            setWindowTitle();
            saveSettings(); //in case we updated the background colour

            switch (data.id)
            {
            default: break;
            case StateID::EditorBush:
            {
                const std::filesystem::path treesetPath = m_projectSettings.workingDirectory / "editor/treesets/preview.png";
                if (m_treesetPreview)
                {
                    m_treesetPreview->loadFromFile(treesetPath);
                }
            }
            [[fallthrough]];
            case StateID::EditorBillboard:
                //reload any changes
                //TODO we only need to do this if we
                //have our custom shrubbery active
                refreshShrubFiles();
                loadShrubPreview();
                break;
            case StateID::EditorSkybox:
                refreshSkyboxFiles();

                if (m_courseData.skybox.filename() == (m_projectSettings.name + ".sbf"))
                {
                    loadSkyboxPreview();
                }
                toggleNightPreview(); //this may have been updated in the skybox editor

                auto& cam = m_gameScene.getActiveCamera().getComponent<cro::Camera>();
                cam.resizeCallback(cam); //as may this

                auto& cam2 = m_uiScene.getActiveCamera().getComponent<cro::Camera>();
                cam2.resizeCallback(cam2);

                break;
            }
        }
    }
        break;
    }

    m_gameScene.forwardMessage(msg);
    m_skyScene.forwardMessage(msg);
    m_uiScene.forwardMessage(msg);
}

bool CourseState::simulate(float dt)
{
    if (getStateCount() == 1)
    {
        //don't update the uniform buffers
        //unless we're the active state
        //else we trash the values of the
        //top-most state
        static WindData windData;
        windData.elapsedTime += dt;
        windData.direction[0] = 1.f;
        windData.direction[1] = 0.6f;

        m_sharedMaterials.windBuffer.setData(windData);

        //hmm it feels like we shouldn't have to update this every
        //frame - but the blur buffer gets empty values
        //if we only update it when the render target is resized
        ResolutionData rd;
        rd.bufferResolution = glm::vec2(m_sharedMaterials.sceneBuffer.getSize());
        m_sharedMaterials.resolutionBuffer.setData(rd);

        m_gameScene.simulate(dt);
        updateSkyboxCamera(dt);

        m_uiScene.simulate(dt);
    }
    return true;
}

void CourseState::preRender()
{
    if (getStateCount() == 1
        && !m_projectSettings.id.empty())
    {
        m_gameScene.preRender();

        glEnable(GL_PROGRAM_POINT_SIZE);
        m_sharedMaterials.scaleBuffer.bind();
        m_sharedMaterials.windBuffer.bind();
        m_sharedMaterials.resolutionBuffer.bind();


        //water reflections
        auto& cam = m_gameScene.getActiveCamera().getComponent<cro::Camera>();
        auto oldVP = cam.viewport;

        cam.viewport = { 0.f,0.f,1.f,1.f };

        cam.setActivePass(cro::Camera::Pass::Reflection);

        auto& skyCam = m_skyScene.getActiveCamera().getComponent<cro::Camera>();
        skyCam.setActivePass(cro::Camera::Pass::Reflection);
        skyCam.viewport = { 0.f,0.f,1.f,1.f };

        cam.reflectionBuffer.clear(cro::Colour::Red);
        //don't want to test against skybox depth values.
        m_skyScene.render();
        glClear(GL_DEPTH_BUFFER_BIT);
        m_gameScene.render();
        cam.reflectionBuffer.display();

        cam.setActivePass(cro::Camera::Pass::Final);
        cam.viewport = oldVP;

        skyCam.setActivePass(cro::Camera::Pass::Final);
        skyCam.viewport = oldVP;



        //main scene pass - note that this needs to clear
        //to black because alpha values are preserved during
        //the composite pass and clear colour affects the outcome
        m_sharedMaterials.sceneBuffer.clear(cro::Colour::Black);
        m_skyScene.render();
        glClear(GL_DEPTH_BUFFER_BIT);
        m_gameScene.render();
        m_sharedMaterials.sceneBuffer.display();


        //lighting pass
        if (m_editorSettings.previewNightMode)
        {
            m_sharedMaterials.doLightingPass(m_gameScene);
        }
    }
}

void CourseState::render()
{
    if (getStateCount() == 1
        && !m_projectSettings.id.empty())
    {
        m_uiScene.render();
    }
}

//private
void CourseState::addSystems()
{
    auto& mb = getContext().appInstance.getMessageBus();
    m_gameScene.addSystem<cro::CallbackSystem>(mb);
    m_gameScene.addSystem<cro::CameraSystem>(mb);
    m_gameScene.addSystem<cro::BillboardSystem>(mb);
    m_gameScene.addSystem<cro::LightVolumeSystem>(mb, cro::LightVolume::ViewSpace);
    m_gameScene.addSystem<cro::ShadowMapRenderer>(mb);
    m_gameScene.addSystem<cro::ModelRenderer>(mb);
    m_gameScene.addSystem<cro::AudioSystem>(mb);

    m_skyScene.addSystem<cro::CallbackSystem>(mb);
    m_skyScene.addSystem<cro::SkeletalAnimator>(mb);
    m_skyScene.addSystem<cro::CameraSystem>(mb);
    m_skyScene.addSystem<cro::ModelRenderer>(mb);

    m_uiScene.addSystem<cro::CallbackSystem>(mb);
    m_uiScene.addSystem<cro::SpriteSystem2D>(mb);
    m_uiScene.addSystem<cro::CameraSystem>(mb);
    m_uiScene.addSystem<cro::RenderSystem2D>(mb);
}

void CourseState::loadAssets()
{
    //hmmmm this should be in a resource manager as we're sharing it
//throughout all the other states - but *should* be OK as long as this state persists
    if (m_reflectionMap.loadFromFile("assets/golf/images/skybox/billiards/trophy.ccm"))
    {
        m_reflectionMap.generateMipMaps();
    }


    //NOTE that these are shared between all states!
       
    for (const auto& [name, str] : IncludeMappings)
    {
        m_resources.shaders.addInclude(name, str);
    }
    static const std::string MapSizeString = "const vec2 MapSize = vec2(" + std::to_string(MapSize.x) + ".0, " + std::to_string(MapSize.y) + ".0); ";
    m_resources.shaders.addInclude("MAP_SIZE", MapSizeString.c_str());

    //includes aren't ignored by #defines because they're our own hack
    //so we have to add an empty one to get the water shader to compile...
    static const std::string DepthConst = "\n";
    m_resources.shaders.addInclude("DEPTH_CONSTS", DepthConst.c_str());


    //lazy loaders - TODO glass should be one of these
    const MoonPhase mp(std::time(nullptr));
    const auto normalisedPhase = ((mp.getPhase() * 2.f) - 1.f);
    const auto rotateAmount = normalisedPhase * cro::Util::Const::PI;
    const glm::quat rotation = glm::rotate(cro::Transform::QUAT_IDENTITY, rotateAmount, cro::Transform::X_AXIS);
    const glm::vec3 lightDir = rotation * cro::Transform::Z_AXIS;

    std::string earthDefs = "#define DIRECTION vec3(" + std::to_string(-lightDir.x) + "," + std::to_string(-lightDir.y) + "," + std::to_string(-lightDir.z) + ")\n";

    const auto latitude = 50.f;
    const glm::vec2 rot = glm::vec2(std::sin(latitude * cro::Util::Const::degToRad), std::cos(latitude * cro::Util::Const::degToRad));

    earthDefs += "#define ROTATION mat2(vec2(" + std::to_string(rot.y) + "," + std::to_string(-rot.x) + "), vec2(" + std::to_string(rot.x) + "," + std::to_string(rot.y) + "))\n";

    const auto lazyLoadEarth =
        [this, earthDefs](cro::ShaderResource& shaders)
        {
            shaders.loadFromString(ShaderID::Earth,
                cro::ModelRenderer::getDefaultVertexShader(cro::ModelRenderer::VertexShaderID::Unlit), MoonFrag, "#define TEXTURED\n#define VERTEX_COLOUR\n" + earthDefs);
        };
    m_resources.shaders.addLazyLoader(ShaderID::Earth, lazyLoadEarth);
    m_resources.shaders.mapStringID("earth", ShaderID::Earth);

    std::string moonDefs = "#define MOON\n#define DIRECTION vec3(" + std::to_string(lightDir.x) + "," + std::to_string(lightDir.y) + "," + std::to_string(lightDir.z) + ")\n";
    moonDefs += "#define ROTATION mat2(vec2(" + std::to_string(rot.y) + "," + std::to_string(-rot.x) + "), vec2(" + std::to_string(rot.x) + "," + std::to_string(rot.y) + "))\n";

    const auto lazyLoadMoon =
        [this, moonDefs](cro::ShaderResource& shaders)
        {
            shaders.loadFromString(ShaderID::Moon,
                cro::ModelRenderer::getDefaultVertexShader(cro::ModelRenderer::VertexShaderID::Unlit), MoonFrag, "#define TEXTURED\n#define VERTEX_COLOUR\n" + moonDefs);
        };
    m_resources.shaders.addLazyLoader(ShaderID::Moon, lazyLoadMoon);
    m_resources.shaders.mapStringID("moon", ShaderID::Moon);





    //materials
    m_resources.shaders.loadFromString(ShaderID::Horizon, HorizonVert, HorizonFrag, "#define USE_MRT\n");/*#define EDITOR_COLOUR\n*/
    auto* shader = &m_resources.shaders.get(ShaderID::Horizon);
    m_sharedMaterials.materialIDs[MaterialID::Horizon] = m_resources.materials.add(*shader);

    //this version is affected by the sunlight colour of the scene
    m_resources.shaders.loadFromString(ShaderID::HorizonSun, HorizonVert, HorizonFrag, "#define SUNLIGHT\n#define USE_MRT\n");/*#define EDITOR_COLOUR\n*/
    shader = &m_resources.shaders.get(ShaderID::HorizonSun);
    m_sharedMaterials.materialIDs[MaterialID::HorizonSun] = m_resources.materials.add(*shader);


    m_resources.shaders.loadFromString(ShaderID::Water, WaterVertex, WaterFragment, "#define NO_DEPTH\n#define USE_MRT\n#define VIEW_POS\n");
    shader = &m_resources.shaders.get(ShaderID::Water);
    m_sharedMaterials.scaleBuffer.addShader(*shader);
    m_sharedMaterials.windBuffer.addShader(*shader);
    m_sharedMaterials.materialIDs[MaterialID::Water] = m_resources.materials.add(*shader);


    /*m_resources.shaders.loadFromString(ShaderID::Cloud, CloudOverheadVertex, CloudOverheadFragment, "#define REFLECTION\n#define POINT_LIGHT\n");
    shader = &m_resources.shaders.get(ShaderID::Cloud);
    m_materialIDs[MaterialID::Cloud] = m_resources.materials.add(*shader);*/

    const std::string cloudDefs = "#define REFLECTION\n#define POINT_LIGHT\n";
    m_resources.shaders.loadFromString(ShaderID::CloudRing, CloudOverheadVertex, CloudOverheadFragment, cloudDefs);
    shader = &m_resources.shaders.get(ShaderID::CloudRing);
    m_sharedMaterials.materialIDs[MaterialID::CloudRing] = m_resources.materials.add(*shader);


    m_resources.shaders.loadFromString(ShaderID::Cel, CelVertexShader, CelFragmentShader, "#define VERTEX_COLOURED\n#define DITHERED\n#define USE_MRT\n#define VIEW_POS\n");
    shader = &m_resources.shaders.get(ShaderID::Cel);
    m_sharedMaterials.scaleBuffer.addShader(*shader);
    m_sharedMaterials.resolutionBuffer.addShader(*shader);
    m_sharedMaterials.materialIDs[MaterialID::Cel] = m_resources.materials.add(*shader);

    auto& noiseTex = m_resources.textures.get("assets/golf/images/wind.png");
    noiseTex.setRepeated(true);
    noiseTex.setSmooth(true);

    m_resources.shaders.loadFromString(ShaderID::CelTextured, CelVertexShader, CelFragmentShader, "#define WIND_WARP\n#define TEXTURED\n#define SUBRECT\n#define DITHERED\n#define USE_MRT\n#define VIEW_POS\n");
    shader = &m_resources.shaders.get(ShaderID::CelTextured);
    m_sharedMaterials.scaleBuffer.addShader(*shader);
    m_sharedMaterials.resolutionBuffer.addShader(*shader);
    m_sharedMaterials.windBuffer.addShader(*shader);
    m_sharedMaterials.materialIDs[MaterialID::CelTextured] = m_resources.materials.add(*shader);
    m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::CelTextured]).setProperty("u_noiseTexture", noiseTex);

    m_resources.shaders.loadFromString(ShaderID::CelTexturedMasked, CelVertexShader, CelFragmentShader, "#define WIND_WARP\n#define TEXTURED\n#define SUBRECT\n#define DITHERED\n#define MASK_MAP\n#define USE_MRT\n#define VIEW_POS\n");
    shader = &m_resources.shaders.get(ShaderID::CelTexturedMasked);
    m_sharedMaterials.scaleBuffer.addShader(*shader);
    m_sharedMaterials.resolutionBuffer.addShader(*shader);
    m_sharedMaterials.windBuffer.addShader(*shader);
    m_sharedMaterials.materialIDs[MaterialID::CelTexturedMasked] = m_resources.materials.add(*shader);
    m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::CelTexturedMasked]).setProperty("u_noiseTexture", noiseTex);
    m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::CelTexturedMasked]).setProperty("u_reflectMap", cro::CubemapID(m_reflectionMap));

    m_resources.shaders.loadFromString(ShaderID::CelTexturedSkinned, CelVertexShader, CelFragmentShader, "#define TEXTURED\n#define SKINNED\n#define SUBRECT\n#define USE_MRT\n#define VIEW_POS\n");//#define DITHERED\n
    shader = &m_resources.shaders.get(ShaderID::CelTexturedSkinned);
    m_sharedMaterials.scaleBuffer.addShader(*shader);
    m_sharedMaterials.resolutionBuffer.addShader(*shader);
    m_sharedMaterials.materialIDs[MaterialID::CelTexturedSkinned] = m_resources.materials.add(*shader);

    m_resources.shaders.loadFromString(ShaderID::CelTexturedSkinnedMasked, CelVertexShader, CelFragmentShader, "#define MASK_MAP\n#define TEXTURED\n#define SKINNED\n#define SUBRECT\n#define USE_MRT\n#define VIEW_POS\n");//#define DITHERED\n
    shader = &m_resources.shaders.get(ShaderID::CelTexturedSkinnedMasked);
    m_sharedMaterials.scaleBuffer.addShader(*shader);
    m_sharedMaterials.resolutionBuffer.addShader(*shader);
    m_sharedMaterials.materialIDs[MaterialID::CelTexturedSkinnedMasked] = m_resources.materials.add(*shader);
    m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::CelTexturedSkinnedMasked]).setProperty("u_reflectMap", cro::CubemapID(m_reflectionMap));

    m_resources.shaders.loadFromString(ShaderID::Course, CelVertexShader, CelFragmentShader, "#define TERRAIN\n#define COMP_SHADE\n#define COLOUR_LEVELS 5.0\n#define TERRAIN_CLIP\n#define TEXTURED\n#define RX_SHADOWS\n#define USE_MRT\n#define VIEW_POS\n");
    shader = &m_resources.shaders.get(ShaderID::Course);
    m_sharedMaterials.scaleBuffer.addShader(*shader);
    m_sharedMaterials.resolutionBuffer.addShader(*shader);
    m_sharedMaterials.windBuffer.addShader(*shader);
    m_sharedMaterials.materialIDs[MaterialID::Course] = m_resources.materials.add(*shader);

    m_resources.shaders.loadFromString(ShaderID::Billboard, BillboardVertexShader, BillboardFragmentShader, "#define USE_MRT\n#define VIEW_POS\n");
    shader = &m_resources.shaders.get(ShaderID::Billboard);
    m_sharedMaterials.scaleBuffer.addShader(*shader);
    m_sharedMaterials.resolutionBuffer.addShader(*shader);
    m_sharedMaterials.windBuffer.addShader(*shader);
    m_sharedMaterials.materialIDs[MaterialID::Billboard] = m_resources.materials.add(*shader);
    m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::Billboard]).setProperty("u_noiseTexture", noiseTex);


    m_resources.shaders.loadFromString(ShaderID::TreesetBranch, BranchVertex, BranchFragment, "#define INSTANCING\n#define ALPHA_CLIP\n#define USE_MRT\n#define VIEW_POS\n");
    shader = &m_resources.shaders.get(ShaderID::TreesetBranch);
    m_sharedMaterials.scaleBuffer.addShader(*shader);
    m_sharedMaterials.resolutionBuffer.addShader(*shader);
    m_sharedMaterials.windBuffer.addShader(*shader);
    m_sharedMaterials.materialIDs[MaterialID::Branch] = m_resources.materials.add(*shader);
    m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::Branch]).setProperty("u_noiseTexture", noiseTex);
    m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::Branch]).addCustomSetting(GL_CLIP_DISTANCE1);

    m_resources.shaders.loadFromString(ShaderID::TreesetLeaf, BushVertex, BushFragment, "#define POINTS\n#define INSTANCING\n#define HQ\n#define USE_MRT\n#define VIEW_POS\n");
    shader = &m_resources.shaders.get(ShaderID::TreesetLeaf);
    m_sharedMaterials.scaleBuffer.addShader(*shader);
    m_sharedMaterials.resolutionBuffer.addShader(*shader);
    m_sharedMaterials.windBuffer.addShader(*shader);
    m_sharedMaterials.materialIDs[MaterialID::Leaf] = m_resources.materials.add(*shader);
    m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::Leaf]).addCustomSetting(GL_CLIP_DISTANCE1);

    m_resources.shaders.loadFromString(ShaderID::TreesetShadow, ShadowVertex, ShadowFragment, "#define INSTANCING\n#define TREE_WARP\n#define ALPHA_CLIP\n");
    shader = &m_resources.shaders.get(ShaderID::TreesetShadow);
    m_sharedMaterials.windBuffer.addShader(*shader);
    m_sharedMaterials.materialIDs[MaterialID::BranchShadow] = m_resources.materials.add(*shader);
    m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::BranchShadow]).setProperty("u_noiseTexture", noiseTex);

    std::string alphaClip = /*m_sharedData.shadowQuality ?*/ "#define ALPHA_CLIP\n" /*: ""*/;
    m_resources.shaders.loadFromString(ShaderID::TreesetLeafShadow, ShadowVertex, ShadowFragment, "#define POINTS\n #define INSTANCING\n#define LEAF_SIZE\n" + alphaClip );
    shader = &m_resources.shaders.get(ShaderID::TreesetLeafShadow);
    m_sharedMaterials.windBuffer.addShader(*shader);
    m_sharedMaterials.materialIDs[MaterialID::LeafShadow] = m_resources.materials.add(*shader);

    m_resources.shaders.loadFromString(ShaderID::BillboardShadow, BillboardVertexShader, ShadowFragment, "#define SHADOW_MAPPING\n#define ALPHA_CLIP\n");
    shader = &m_resources.shaders.get(ShaderID::BillboardShadow);
    m_sharedMaterials.windBuffer.addShader(*shader);
    m_sharedMaterials.resolutionBuffer.addShader(*shader);
    m_sharedMaterials.materialIDs[MaterialID::BillboardShadow] = m_resources.materials.add(*shader);


    m_resources.shaders.loadFromString(ShaderID::Terrain, TerrainVertexShader, CelFragmentShader, "#define VERTEX_COLOURED\n#define RX_SHADOWS\n#define ADD_NOISE\n#define TERRAIN\n#define TERRAIN_CLIP\n");
    shader = &m_resources.shaders.get(ShaderID::Terrain);
    m_sharedMaterials.materialIDs[MaterialID::Terrain] = m_resources.materials.add(*shader);

    m_resources.shaders.loadFromString(ShaderID::TerrainShadow, TerrainVertexShader, ShadowFragment, "#define SHADOW_MAPPING\n#define TERRAIN\n");
    shader = &m_resources.shaders.get(ShaderID::TerrainShadow);
    m_sharedMaterials.materialIDs[MaterialID::TerrainShadow] = m_resources.materials.add(*shader);


    //mrt and lighting defs are used with lighting at night
    m_resources.shaders.loadFromString(ShaderID::Glass, cro::ModelRenderer::getDefaultVertexShader(cro::ModelRenderer::VertexShaderID::VertexLit), GlassFragment, "#define VIEW_POS\n#define USE_MRT\n");
    shader = &m_resources.shaders.get(ShaderID::Glass);
    m_sharedMaterials.materialIDs[MaterialID::Glass] = m_resources.materials.add(*shader);



    auto& glassMat = m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::Glass]);
    glassMat.setProperty("u_reflectMap", cro::CubemapID(m_reflectionMap));
    glassMat.doubleSided = true;
    glassMat.blendMode = cro::Material::BlendMode::Alpha;


    //lens flare effect
    m_resources.shaders.loadFromString(ShaderID::LensFlare, cro::RenderSystem2D::getDefaultVertexShader(), LensFlareFrag, "#define TEXTURED\n");
    shader = &m_resources.shaders.get(ShaderID::LensFlare);
    m_sharedMaterials.materialIDs[MaterialID::LensFlare] = m_resources.materials.add(*shader);


    //shaders used for compositing the scene
    m_resources.shaders.loadFromString(ShaderID::Blur, BlurVert, BlurFrag);
    shader = &m_resources.shaders.get(ShaderID::Blur);
    m_sharedMaterials.resolutionBuffer.addShader(*shader);

    //not sure how ZFar will affect the default scene, but will need to be
    //at least this long for the hole editor
    m_resources.shaders.loadFromString(ShaderID::Composite, CompositeVert, CompositeFrag, "#define ZFAR 320.0\n#define LIGHT_COLOUR\n");
    //shader = &m_resources.shaders.get(ShaderID::Composite);
}

void CourseState::createScene()
{
    //sets the default transform - gets overwritten when the skybox quits
    //so that the view is restored if re-entering the skybox editor
    m_editorSettings.skyboxCameraTransform = glm::inverse(glm::lookAt(glm::vec3(0.5f, 1.f, 2.f), glm::vec3(0.f), cro::Transform::Y_AXIS));

    cro::ModelDefinition md(m_resources);
    if (md.loadFromFile("assets/golf/models/island.cmt"))
    {
        auto entity = m_gameScene.createEntity();
        entity.addComponent<cro::Transform>().setPosition({ 0.f, 0.f, 0.f });
        md.createModel(entity);

        auto mat = m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::Course]);
        for (auto i = 0u; i < entity.getComponent<cro::Model>().getMeshData().submeshCount; ++i)
        {
            applyMaterialData(md, mat, i);
            entity.getComponent<cro::Model>().setMaterial(i, mat);
        }

        m_collisionMesh.updateCollisionMesh(entity.getComponent<cro::Model>().getMeshData());
    }

    const auto loadProp = 
        [this, &md](const std::filesystem::path& path, std::int32_t matID)->cro::Entity
        {
            auto entity = m_gameScene.createEntity();
            entity.addComponent<cro::Transform>();

            if (md.loadFromFile(path))
            {
                md.createModel(entity);

                auto material = m_resources.materials.get(m_sharedMaterials.materialIDs[matID]);
                for (auto i = 0u; i < entity.getComponent<cro::Model>().getMeshData().submeshCount; ++i)
                {
                    applyMaterialData(md, material, i);
                    entity.getComponent<cro::Model>().setMaterial(i, material);
                }
            }
            return entity;
        };

    auto entity = loadProp("assets/golf/models/cart.cmt", MaterialID::CelTextured);
    entity.getComponent<cro::Transform>().setPosition({0.f, 0.95f, 0.f});

    entity = loadProp("assets/golf/models/lamp_post.cmt", MaterialID::CelTextured);
    entity.getComponent<cro::Transform>().setPosition({0.f, 0.95f, -4.4f});
    entity.addComponent<cro::Callback>().active = true;
    entity.getComponent<cro::Callback>().function = 
        [this](cro::Entity e, float)
        {
            e.getComponent<cro::Model>().setHidden(m_editorSettings.previewNightMode);
        };

    entity = loadProp("assets/golf/models/lamp_post_night.cmt", MaterialID::CelTexturedMasked);
    entity.getComponent<cro::Transform>().setPosition({ 0.f, 0.95f, -4.4f });
    entity.addComponent<cro::Callback>().active = true;
    entity.getComponent<cro::Callback>().function =
        [this](cro::Entity e, float)
        {
            e.getComponent<cro::Model>().setHidden(!m_editorSettings.previewNightMode);
        };



    if (md.loadFromFile("assets/golf/models/golfbag02.cmt"))
    {
        auto entity = m_gameScene.createEntity();
        entity.addComponent<cro::Transform>().setPosition({ -0.6f, 0.95f, 2.1f });
        entity.getComponent<cro::Transform>().rotate(cro::Transform::Y_AXIS, 0.25f);
        md.createModel(entity);

        auto material = m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::Cel]);
        entity.getComponent<cro::Model>().setMaterial(0, material);
    }


    //light volume
    if (md.loadFromFile("assets/golf/models/light_sphere.cmt"))
    {
        static constexpr float LightRadius = 4.6f;
        entity = m_gameScene.createEntity();
        entity.addComponent<cro::Transform>().setScale(glm::vec3(LightRadius));
        entity.getComponent<cro::Transform>().setPosition({ 0.f, 3.4f, -4.4f });
        md.createModel(entity);

        entity.addComponent<cro::LightVolume>().radius = LightRadius;
        entity.getComponent<cro::LightVolume>().colour = TextNormalColour / 3.f;
        entity.getComponent<cro::Model>().setHidden(true);
    }



    m_gameScene.setWaterLevel(WaterLevel);
    m_skyScene.setWaterLevel(WaterLevel);


    m_waterEntity = m_gameScene.createEntity();
    m_waterEntity.addComponent<cro::Transform>().setPosition({ 0.f, WaterLevel, 0.f });
    m_waterEntity.getComponent<cro::Transform>().rotate(cro::Transform::X_AXIS, -cro::Util::Const::PI / 2.f);
    auto material = m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::Water]);
    material.setProperty("u_radius", 100.f);
    material.setProperty("u_tileMultiplier", 1.f);
    m_waterEntity.addComponent<cro::Model>(m_resources.meshes.getMesh(m_resources.meshes.loadMesh(cro::CircleMeshBuilder(100.f, 30))), material);



    //distributions for foliage
    static constexpr float GrassDensity = 0.7f;
    static constexpr float TreeDensity = 4.f;

    static constexpr std::array MinBounds = { 0.f, 0.f };
    static constexpr std::array MaxBounds = { static_cast<float>(MapSize.x) / 5.f, static_cast<float>(MapSize.y) / 5.f };

    const auto seed = static_cast<std::uint32_t>(std::time(nullptr));
    const auto grass = pd::PoissonDiskSampling(GrassDensity, MinBounds, MaxBounds, 30u, seed);
    const auto trees = pd::PoissonDiskSampling(TreeDensity, MinBounds, MaxBounds);
    const auto flowers = pd::PoissonDiskSampling(TreeDensity * 0.5f, MinBounds, MaxBounds, 30u, seed / 2);

    const auto distributionToWorldPoints =
        [&](const std::vector<std::array<float, 2u>>& dist, std::vector<glm::vec3>& output, std::int32_t terrainID)
        {
            constexpr glm::vec3 offset(-32.f, 0.f, 20.f);
            for (const auto& p : dist)
            {
                glm::vec3 position(p[0], 0.f, -p[1]);
                position += offset;
                auto result = m_collisionMesh.getTerrain(position);
                if (result.terrain == terrainID
                    && result.height > WaterLevel)
                {
                    position.y = result.height - 0.05f;
                    output.push_back(position);
                }
            }
        };
    distributionToWorldPoints(grass, m_grassDistribution, TerrainID::Rough);
    distributionToWorldPoints(trees, m_treeDistribution, TerrainID::Scrub);
    distributionToWorldPoints(flowers, m_flowerDistribution, TerrainID::Scrub);


    createTerrain();

    auto resize =
        [this](cro::Camera& cam)
        {
            m_sharedMaterials.recreateSceneBuffer(false);

            const glm::vec2 size(m_sharedMaterials.sceneBuffer.getSize());
            cam.setPerspective(m_editorSettings.fov * cro::Util::Const::degToRad, size.x / size.y, 0.1f, 115.f);
            cam.viewport = { 0.f, 0.f, 1.f, 1.f };

            glUseProgram(m_resources.shaders.get(ShaderID::TreesetLeaf).getGLHandle());
            glUniform1f(m_resources.shaders.get(ShaderID::TreesetLeaf).getUniformID("u_targetHeight"), size.y);
        };

    static constexpr std::uint32_t ShadowMapSize = 2048u;
    static constexpr std::uint32_t ReflectionMapSize = 512u;
    auto& cam = m_gameScene.getActiveCamera().getComponent<cro::Camera>();
    cam.shadowMapBuffer.create(ShadowMapSize, ShadowMapSize);
    cam.setMaxShadowDistance(20.f);
    cam.setBlurPassCount(1);
    cam.reflectionBuffer.create(ReflectionMapSize, ReflectionMapSize);
    cam.reflectionBuffer.setSmooth(true);
    cam.resizeCallback = resize;
    resize(cam);

    auto camEnt = m_gameScene.getActiveCamera();
    camEnt.getComponent<cro::Transform>().setPosition({ 0.f, MinCameraHeight, MinCameraDistance });
    camEnt.getComponent<cro::Transform>().rotate(cro::Transform::X_AXIS, -15.f * cro::Util::Const::degToRad);

    cro::Entity rootEnt = m_gameScene.createEntity();
    rootEnt.addComponent<cro::Transform>().setPosition({ 0.f, 1.f, 0.f });
    rootEnt.addComponent<cro::Callback>().active = true;
    rootEnt.getComponent<cro::Callback>().function =
        [](cro::Entity e, float dt)
        {
            e.getComponent<cro::Transform>().rotate(cro::Transform::Y_AXIS, dt * 0.1f);
        };
    rootEnt.getComponent<cro::Transform>().addChild(camEnt.getComponent<cro::Transform>());


    //light direction
    auto sunEnt = m_gameScene.getSunlight();
    sunEnt.getComponent<cro::Transform>().setRotation(cro::Transform::Y_AXIS, -130.f * cro::Util::Const::degToRad);
    sunEnt.getComponent<cro::Transform>().rotate(cro::Transform::X_AXIS, -75.f * cro::Util::Const::degToRad);

    sunEnt = m_skyScene.getSunlight();
    sunEnt.getComponent<cro::Transform>().setRotation(cro::Transform::Y_AXIS, -130.f * cro::Util::Const::degToRad);
    sunEnt.getComponent<cro::Transform>().rotate(cro::Transform::X_AXIS, -75.f * cro::Util::Const::degToRad);

    //we have to create a reflection plane (this is a bug really) as we use this scene in a reflection
    //pass, although we're rendering to the target of the main game scene...
    m_skyScene.getActiveCamera().getComponent<cro::Camera>().reflectionBuffer.create(2, 2, false);

    m_skyScene.enableSkybox();
    m_skyScene.setSkyboxColours(WaterColour, TextNormalColour, CD32::Colours[CD32::BlueLight]);

    m_skyboxDay.root = m_skyScene.createEntity();
    m_skyboxDay.root.addComponent<cro::Transform>();

    m_skyboxNight.root = m_skyScene.createEntity();
    m_skyboxNight.root.addComponent<cro::Transform>();

    createAudioEditorEntities();
}

void CourseState::createUI()
{
    registerWindow([this]() 
        {
            //don't draw if we're not the top state
            if (getStateCount() == 1)
            {
                drawMenuBar();

                for (auto& [state, window] : m_windowStates)
                {
                    if (state)
                    {
                        window();
                    }
                }

                drawInfoBar(m_projectSettings.messageColour);
                m_helpWindow.draw();

                drawBackgroundColour(m_editorSettings.backgroundColour, &m_editorSettings.drawBackgroundPicker);
            }
        });

    m_windowStates[WindowID::NewProject].second = std::bind(&CourseState::drawNewProject, this);
    m_windowStates[WindowID::Properties].second = std::bind(&CourseState::drawProjectProperties, this);
    m_windowStates[WindowID::AudioEditor].second = std::bind(&CourseState::drawAudioEditor, this);
    m_windowStates[WindowID::ShrubEditor].second = std::bind(&CourseState::drawShrubEditor, this);
    m_windowStates[WindowID::About].second = std::bind(&CourseState::drawAboutBox, this);
    m_windowStates[WindowID::Export].second = std::bind(&CourseState::drawExportWindow, this);


    //scene for rendering the 3D scene buffer as a sprite and overlays such as lens flare
    auto entity = m_uiScene.createEntity();
    entity.addComponent<cro::Transform>().setPosition({ ProjectPanelWidth, 0.f, -0.5f });
    entity.addComponent<cro::Drawable2D>().setShader(&m_resources.shaders.get(ShaderID::Composite));
    entity.getComponent<cro::Drawable2D>().bindUniform("u_depthTexture", m_sharedMaterials.sceneBuffer.getDepthTexture());
    entity.getComponent<cro::Drawable2D>().bindUniform("u_lightTexture", cro::TextureID(m_sharedMaterials.lightMap.getTexture()));
    entity.getComponent<cro::Drawable2D>().bindUniform("u_blurTexture", cro::TextureID(m_sharedMaterials.lightBlurTexture.getTexture()));
    entity.getComponent<cro::Drawable2D>().bindUniform("u_maskTexture", m_sharedMaterials.sceneBuffer.getTexture(MRTIndex::Normal));
    entity.addComponent<cro::Sprite>(m_sharedMaterials.sceneBuffer.getTexture());
    auto sceneEnt = entity;

    //renders the lens flare effect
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
    entity.getComponent<cro::Callback>().setUserData<LensFlareData>().visible = false;
    LensFlareCallback cb = LensFlareCallback(m_skyScene, shader->getGLHandle(), shader->getUniformID("u_sourcePosition"));
    
    entity.getComponent<cro::Callback>().function = cb;

    entity.getComponent<cro::Drawable2D>().bindUniform("u_depthTexture", m_sharedMaterials.sceneBuffer.getDepthTexture());
    m_lensFlare = entity;
    sceneEnt.getComponent<cro::Transform>().addChild(entity.getComponent<cro::Transform>());




    auto resize = [this, sceneEnt](cro::Camera& cam) mutable
        {
            const auto windowSize = glm::vec2(cro::App::getWindow().getSize());
            cam.setOrthographic(0.f, windowSize.x, 0.f, windowSize.y, -2.f, 2.f);
            cam.viewport = { 0.f, 0.f, 1.f, 1.f };

            //the 3D scene recreates the MRT buffer as it is called before this
            //one and also needs to know the calculated size for the render output

            //don't forget to do this!!
            const auto targetSize = glm::vec2(m_sharedMaterials.sceneBuffer.getSize());
            sceneEnt.getComponent<cro::Sprite>().setTextureRect({ glm::vec2(0.f), targetSize });
            m_lensFlare.getComponent<cro::Callback>().getUserData<LensFlareData>().targetSize = targetSize;
        };
    auto& cam = m_uiScene.getActiveCamera().getComponent<cro::Camera>();
    resize(cam);
    cam.resizeCallback = resize;
}

void CourseState::addToHistory(const std::filesystem::path& item)
{
    m_history.erase(std::remove_if(m_history.begin(), m_history.end(),
        [&item](const std::filesystem::path str)
        {
            return str == item;
        }), m_history.end());

    m_history.push_front(item);

    if (m_history.size() > MaxHistorySize)
    {
        m_history.pop_back();
    }
}

void CourseState::loadProject(const std::filesystem::path& path)
{
    //unmount any existing project
    if (!m_projectSettings.workingDirectory.empty())
    {
        addToHistory(m_projectSettings.workingDirectory);

        cro::IOResource::removePath(m_projectSettings.workingDirectory);

        //we have to do this to make sure we remove any files
        //which were listed from the previously mounted dir
        refreshAudioFiles();
        refreshSkyboxFiles();
        refreshShrubFiles();

    }

    m_projectSettings = {};
    m_courseData = {};
    m_previewTexture = {};
    m_treesetPreview = nullptr;
    m_windowStates[WindowID::Properties].first = false;

    for (auto& prev : m_audioPreviewsDay)
    {
        prev.inputFile = std::filesystem::path();
    }
    for (auto& prev : m_audioPreviewsNight)
    {
        prev.inputFile = std::filesystem::path();
    }

    cro::ConfigFile cfg;
    if (cfg.loadFromFile(path / "settings.svgproj"))
    {
        for (const auto& prop : cfg.getProperties())
        {
            const auto name = prop.getName();
            if (name == "name")
            {
                m_projectSettings.name = prop.getValue<std::string>();
            }
            else if (name == "id")
            {
                m_projectSettings.id = prop.getValue<std::string>();
            }
        }

        m_projectSettings.workingDirectory = path;
        
        if (!cro::IOResource::addPath(m_projectSettings.workingDirectory, std::filesystem::path("assets")))
        {
            LogW << "Failed to mount " << m_projectSettings.workingDirectory << std::endl;
        }

        if (!validateProjectDirectories(m_projectSettings.id))
        {
            cro::FileSystem::showMessageBox("Error", "One or more project directories are missing");
            m_projectSettings = {};
        }
        else
        {
            std::int32_t holeIndex = 0;

            cro::ConfigFile holeData;
            holeData.loadFromFile(path / "golf/courses" / m_projectSettings.id / "course.data");

            for (const auto& prop : holeData.getProperties())
            {
                const auto& name = prop.getName();
                if (name == "skybox")
                {
                    assertCourseDataPath(prop.getValue<std::filesystem::path>(), m_courseData.skybox);
                }
                else if (name == "shrubbery")
                {
                    assertCourseDataPath(prop.getValue<std::filesystem::path>(), m_courseData.shrubs);
                }
                else if (name == "audio")
                {
                    assertCourseDataPath(prop.getValue<std::filesystem::path>(), m_courseData.audio);
                }
                else if (name == "instance_model")
                {
                    assertCourseDataPath(prop.getValue<std::filesystem::path>(), m_courseData.instanceModel);
                }
                else if (name == "title")
                {
                    auto str = prop.getValue<cro::String>();
                    if (str.size() > MaxDescChar)
                    {
                        str = str.substr(0, MaxDescChar);
                    }
                    m_courseData.displayTitle = str;
                    m_courseData.displayTitleBuffer = str.toUtf8Char();
                }
                else if (name == "description")
                {
                    auto str = prop.getValue<cro::String>();
                    if (str.size() > MaxDescChar)
                    {
                        str = str.substr(0, MaxDescChar);
                    }
                    m_courseData.displayDescription = str;
                    m_courseData.displayDescriptionBuffer = str.toUtf8Char();
                }
                else if (name == "hole")
                {
                    //make sure the path belongs to this project
                    //and that the file exists
                    const auto path = prop.getValue<std::filesystem::path>();
                    if (!std::filesystem::relative(path, std::filesystem::path("assets/golf/courses") / m_projectSettings.id).empty()
                        && cro::FileSystem::fileExists(path))
                    {
                        assertCourseDataPath(path, m_courseData.holePaths[holeIndex++]);
                    }
                }
            }
            if (m_courseData.displayTitle.empty())
            {
                //*SIGH*
                m_courseData.displayTitle = m_projectSettings.name;
                m_courseData.displayTitleBuffer = m_projectSettings.name;
            }
            if (m_courseData.displayDescription.empty())
            {
                m_courseData.displayDescription = "Enter Description";
                m_courseData.displayDescriptionBuffer = "Enter Description";
            }

            const std::filesystem::path previewImage = m_projectSettings.workingDirectory / "golf/courses" / m_projectSettings.id / "preview.png";
            if (cro::FileSystem::fileExists(previewImage))
            {
                m_previewTexture.loadFromFile(previewImage);
            }

            /*std::int32_t i = 0;
            for (auto& h : m_courseData.holePaths)
            {
                h = std::to_string(i++) + ".hole";
            }*/

            setWindowTitle();

            addToHistory(m_projectSettings.workingDirectory);
            refreshAudioFiles();
            refreshSkyboxFiles();
            refreshShrubFiles();

            loadSkyboxPreview();
            loadShrubPreview();

            m_editorSettings.lastLoadDirectory = path;
            saveSettings();

            m_windowStates[WindowID::Properties].first = true;

            const std::filesystem::path treesetPath = m_projectSettings.workingDirectory / "editor/treesets/preview.png";
            if (cro::FileSystem::fileExists(treesetPath))
            {
                m_treesetPreview = &m_sharedMaterials.sharedResources.textures.get(treesetPath);
            }
        }
    }
    else
    {
        cro::FileSystem::showMessageBox("Error", "Could not load project settings");
    }
}

void CourseState::saveProject(const std::filesystem::path& dirPath)
{
    //make sure this is the correct directory
    const auto dirlist = cro::FileSystem::listDirectories(dirPath);
    if (dirlist.empty() || std::find(dirlist.cbegin(), dirlist.cend(), "golf") == dirlist.cend())
    {
        cro::FileSystem::showMessageBox("Error", "Not a valid project directory");
        LogE << "Failed saving to " << dirPath << std::endl;
    }
    else
    {
        //save the course file
        cro::ConfigFile courseCfg("course");
        courseCfg.addProperty("skybox").setValue(m_courseData.skybox);
        courseCfg.addProperty("shrubbery").setValue(m_courseData.shrubs);
        courseCfg.addProperty("audio").setValue(m_courseData.audio);
        if (!m_courseData.instanceModel.empty())
        {
            courseCfg.addProperty("instance_model").setValue(m_courseData.instanceModel);
        }
        courseCfg.addProperty("title").setValue(m_courseData.displayTitle);
        courseCfg.addProperty("description").setValue(m_courseData.displayDescription);

        for (const auto& path : m_courseData.holePaths)
        {
            if (!path.empty()
                && cro::FileSystem::fileExists(path))
            {
                courseCfg.addProperty("hole").setValue(path);
            }
        }
        courseCfg.saveToFile(dirPath / "golf/courses" / m_projectSettings.id / "course.data");

        //save the project settings (not included in export)
        cro::ConfigFile cfg("project_Settings");
        cfg.addProperty("name").setValue(m_projectSettings.name);
        cfg.addProperty("id").setValue(m_projectSettings.id);
        cfg.addProperty("author").setValue(m_projectSettings.author);
        cfg.saveToFile(dirPath / "settings.svgproj");

        //author metadata (included in export)
        cro::ConfigFile cfg2("meta");
        cfg2.addProperty("author").setValue(m_projectSettings.author);
        cfg2.addProperty("modified").setValue(std::uint32_t(std::time(nullptr)));
        cfg2.saveToFile(dirPath / (m_projectSettings.id + ".dat"));

        m_editorSettings.lastSaveDirectory = dirPath;
        saveSettings();

        LogI << "Project Saved..." << std::endl;
    }
}

void CourseState::exportProject()
{
    //hmmm as the editor is technically a different app we get the incorrect path here...
    auto outDir = Content::getUserContentPath(Content::UserContent::Course);
    auto preferenceDir = cro::App::getPreferencePath();

    outDir = cro::FileSystem::getRelativePath(outDir, preferenceDir);
    preferenceDir = preferenceDir.parent_path().parent_path(); //this seems unintuitive - check this is correct on linux!!
    outDir = preferenceDir / "golf" / outDir;

    if (cro::FileSystem::showMessageBox("Confirm", "Export project to " + outDir.string() + "?", cro::FileSystem::YesNo) == cro::DialogueResult::Yes)
    {
        saveProject(m_projectSettings.workingDirectory); //makes sure to update the author file

        const std::filesystem::path outFile = outDir / (m_projectSettings.id + ".dat");
        std::vector<std::pair<std::filesystem::path, std::filesystem::path>> inputFiles;

        const auto projectDirs = getProjectDirectories(m_projectSettings.id);
        for (const auto& dir : projectDirs)
        {
            const auto files = cro::FileSystem::listFiles(m_projectSettings.workingDirectory / dir);
            for (const auto& file : files)
            {
                //TODO run some validation on this file based on the current directory.
                //TODO we probably don't want the editor directory as that only contains
                //project specific files such as preview images for the treeset editor
                inputFiles.emplace_back(m_projectSettings.workingDirectory / dir / file, dir / file);
            }
        }
        //add the author file here with the uid as the name of the file.
        inputFiles.emplace_back(m_projectSettings.workingDirectory / outFile.filename(), outFile.filename());

        /*if (!cro::FileSystem::addFilesToArchive(inputFiles, outFile, false))
        {
            cro::FileSystem::showMessageBox("Error", "Failed to export project.\nSee console for details.");
        }*/


        m_archiveDataProgress = 0.f;
        m_exportComplete = false;
        m_exportSuccess = false;
        m_windowStates[WindowID::Export].first = true;

        const auto cb = [this](float progress)
            {
                m_archiveDataProgress = progress;
            };
        m_exportResult = cro::FileSystem::addFilesToArchiveAsync(inputFiles, outFile, false, cb);
    }
}

std::array<std::filesystem::path, 17u> CourseState::getProjectDirectories(const std::string& id) const
{
    return
    {
        std::filesystem::path("golf"),
        std::filesystem::path("golf/courses"),
        std::filesystem::path("golf/courses") / id,
        std::filesystem::path("golf/images"),
        std::filesystem::path("golf/images/billboards"),
        std::filesystem::path("golf/images/skybox"),
        std::filesystem::path("golf/images/terrain"),
        std::filesystem::path("golf/models"),
        std::filesystem::path("golf/models/") / id,
        std::filesystem::path("golf/models/skybox") / id,
        std::filesystem::path("golf/shrubs"),
        std::filesystem::path("golf/skyboxes") / id,
        std::filesystem::path("golf/sound") / id,
        std::filesystem::path("golf/sprites"),
        std::filesystem::path("golf/treesets") / id,

        //these are used for storing thumbnails for the editor
        std::filesystem::path("editor/treesets"),
        std::filesystem::path("editor/skybox"),
    };
}

bool CourseState::validateProjectDirectories(const std::string& id) const
{
    const auto dirs = getProjectDirectories(id);
    for (const auto& d : dirs)
    {
        if (!cro::FileSystem::directoryExists(m_projectSettings.workingDirectory / d))
        {
            LogW << d << ": project directory missing or not found" << std::endl;
            std::error_code ec;
            std::filesystem::create_directories(m_projectSettings.workingDirectory / d, ec);

            if (ec)
            {
                LogE << "Failed to recreate missing project directory " << d << ", reason: " << ec.message() << std::endl;
                return false;
            }
            else
            {
                LogW << "Recreated missing project directory " << d << std::endl;
            }
        }
    }

    //TODO search directories to make sure none exist which shouldn't

    return true;
}

void CourseState::setWindowTitle()
{
    std::string title = "Super Video Golf - Course Editor";
    if (!m_projectSettings.name.empty())
    {
        title += " (" + m_projectSettings.name + ")";
    }
    cro::App::getWindow().setTitle(title);
}

void CourseState::loadSettings()
{
    cro::ConfigFile cfg;
    if (cfg.loadFromFile(cro::App::getPreferencePath() / "course_editor.cfg"))
    {
        const auto& props = cfg.getProperties();
        for (const auto& prop : props)
        {
            const auto& name = prop.getName();
            if (name == "open_location")
            {
                m_editorSettings.lastLoadDirectory = prop.getValue<std::filesystem::path>();
            }
            else if (name == "save_location")
            {
                m_editorSettings.lastSaveDirectory = prop.getValue<std::filesystem::path>();
            }
            else if (name == "history_item")
            {
                const auto path = prop.getValue<std::filesystem::path>();
                if (cro::FileSystem::directoryExists(path))
                {
                    addToHistory(prop.getValue<std::filesystem::path>());
                }
            }
            else if (name == "night_mode")
            {
                m_editorSettings.previewNightMode = prop.getValue<bool>();
            }
            else if (name == "tree_quality")
            {
                m_editorSettings.treeQuality = std::clamp(prop.getValue<std::int32_t>(), 0, 2);
            }
            else if (name == "background_colour")
            {
                m_editorSettings.backgroundColour = prop.getValue<cro::Colour>();
            }
            else if (name == "fov")
            {
                m_editorSettings.fov = std::clamp(prop.getValue<float>(), MinPreviewFOV, MaxPreviewFOV);
            }
            else if (name == "mouse_speed")
            {
                m_editorSettings.mouseSpeed = std::clamp(prop.getValue<float>(), 0.1f, 2.f);
            }
            else if (name == "invert_x")
            {
                m_editorSettings.invertX = prop.getValue<bool>() ? -1.f : 1.f;
            }
            else if (name == "invert_y")
            {
                m_editorSettings.invertY = prop.getValue<bool>() ? -1.f : 1.f;
            }
            else if (name == "skybox_pan")
            {
                m_editorSettings.skyboxPan = glm::clamp(prop.getValue<glm::vec3>(), -glm::vec3(SkyboxExtents), glm::vec3(SkyboxExtents));
            }
            else if (name == "skybox_zoom")
            {
                m_editorSettings.skyboxZoom = std::clamp(prop.getValue<float>(), 0.125f, 2.f);
            }
            else if (name == "skybox_day_index")
            {
                m_editorSettings.skyboxCameraIndices[0] = std::clamp(prop.getValue<std::int32_t>(), 0, CameraIndex::Count - 1);
            }
            else if (name == "skybox_night_index")
            {
                m_editorSettings.skyboxCameraIndices[1] = std::clamp(prop.getValue<std::int32_t>(), 0, CameraIndex::Count - 1);
            }
            else if (name == "skybox_duplicate_models")
            {
                m_editorSettings.duplicateSkyboxModels = prop.getValue<bool>();
            }
            else if (name == "skybox_import_path")
            {
                m_editorSettings.lastSkyboxImportPath = prop.getValue<std::filesystem::path>();
            }
            else if (name == "show_camera_settings")
            {
                m_editorSettings.drawCameraSettings = prop.getValue<bool>();
            }
        }
    }
}

void CourseState::saveSettings() const
{
    cro::ConfigFile cfg;
    cfg.addProperty("open_location").setValue(m_editorSettings.lastLoadDirectory.empty() ? std::filesystem::current_path() : m_editorSettings.lastLoadDirectory);
    cfg.addProperty("save_location").setValue(m_editorSettings.lastSaveDirectory.empty() ? std::filesystem::current_path() : m_editorSettings.lastSaveDirectory);
    cfg.addProperty("night_mode").setValue(m_editorSettings.previewNightMode);
    cfg.addProperty("tree_quality").setValue(m_editorSettings.treeQuality);
    cfg.addProperty("background_colour").setValue(m_editorSettings.backgroundColour);
    cfg.addProperty("fov").setValue(m_editorSettings.fov);
    cfg.addProperty("mouse_speed").setValue(m_editorSettings.mouseSpeed);
    cfg.addProperty("invert_x").setValue(m_editorSettings.invertX < 0);
    cfg.addProperty("invert_y").setValue(m_editorSettings.invertY < 0);
    cfg.addProperty("skybox_pan").setValue(m_editorSettings.skyboxPan);
    cfg.addProperty("skybox_zoom").setValue(m_editorSettings.skyboxZoom);
    cfg.addProperty("skybox_day_index").setValue(m_editorSettings.skyboxCameraIndices[0]);
    cfg.addProperty("skybox_night_index").setValue(m_editorSettings.skyboxCameraIndices[1]);
    cfg.addProperty("skybox_duplicate_models").setValue(m_editorSettings.duplicateSkyboxModels);
    cfg.addProperty("skybox_import_path").setValue(m_editorSettings.lastSkyboxImportPath);
    cfg.addProperty("show_camera_settings").setValue(m_editorSettings.drawCameraSettings);

    for (const auto& item : m_history)
    {
        cfg.addProperty("history_item").setValue(item);
    }

    cfg.saveToFile(cro::App::getPreferencePath() / "course_editor.cfg");
}

void CourseState::confirmSave()
{
    if (!m_projectSettings.workingDirectory.empty())
    {
        if (cro::FileSystem::showMessageBox("Confirm", "Do you want to save the current project?", cro::FileSystem::ButtonType::YesNo) == cro::DialogueResult::Yes)
        {
            saveProject(m_projectSettings.workingDirectory);
        }
    }
}

void CourseState::confirmQuit()
{
    if (const auto result = cro::FileSystem::showMessageBox("Confirm", "Really quit?", cro::FileSystem::ButtonType::YesNo); result == cro::DialogueResult::Yes)
    {
       confirmSave();
       cro::App::quit();
    }
}

void CourseState::assertCourseDataPath(const std::filesystem::path& inPath, std::filesystem::path& dest)
{
    if (inPath.empty())
    {
        return;
    }

    static const std::filesystem::path Base("assets");

    //make sure the resource paths are all assets/golf/etc...
    if (const auto rel = std::filesystem::relative(inPath, Base); rel.empty())
    {
        dest = Base / inPath;
    }
    else
    {
        dest = inPath;
    }

    if (!cro::FileSystem::fileExists(dest))
    {
        dest.clear();
        LogW << dest << ": File not found" << std::endl;
    }
}

void CourseState::refreshSkyboxFiles()
{
    //TODO these paths get referenced a lot so
    //we probably want to make a const array somewhere
    const std::filesystem::path BasePath("assets/golf/skyboxes/");

    m_skyboxFiles.clear();
    const auto files = cro::FileSystem::listFiles(BasePath);
    for (const auto& file : files)
    {
        //we need to (crudely) remove the _n variants as these
        //are automatically applied at night time and not
        //listed in the course data files specifically.
        if (file.extension() == ".sbf")
        {
            if (file.string().find("_n") == std::string::npos)
            {
                m_skyboxFiles.emplace_back(BasePath / file);
            }
        }
    }

    const auto projectPath = m_projectSettings.workingDirectory / "golf/skyboxes" / m_projectSettings.id / (m_projectSettings.name + ".sbf");
    if (cro::FileSystem::fileExists(projectPath))
    {
        m_skyboxFiles.push_back(projectPath);
    }

    m_skyboxIndex = 0;
    if (const auto res = std::find_if(m_skyboxFiles.begin(), m_skyboxFiles.end(),
        [this](const std::filesystem::path& p)
        {
            return p == m_courseData.skybox;
        });
        res != m_skyboxFiles.end())
    {
        m_skyboxIndex = std::distance(m_skyboxFiles.begin(), res);
    }
}

void CourseState::refreshShrubFiles()
{
    const std::filesystem::path BasePath("assets/golf/shrubs");

    m_shrubFiles.clear();

    
    const auto processFiles = [this](const std::filesystem::path& basePath, const std::vector<std::filesystem::path>& files) 
        {
            for (const auto& file : files)
            {
                if (file.extension() == ".shb")
                {
                    m_shrubFiles.emplace_back(basePath / file);
                }
            }
        };
    auto files = cro::FileSystem::listFiles(BasePath);
    processFiles(BasePath, files);


    m_shrubIndex = 0;
    if (const auto res = std::find_if(m_shrubFiles.begin(), m_shrubFiles.end(),
        [this](const std::filesystem::path& p)
        {
            return p == m_courseData.shrubs;
        });
        res != m_shrubFiles.end())
    {
        m_shrubIndex = std::distance(m_shrubFiles.begin(), res);
    }
}

void CourseState::refreshAudioFiles()
{
    const std::filesystem::path BasePath("assets/golf/sound/");

    m_audioFiles.clear();

    const auto processPath =
        [this](const std::filesystem::path& p)
        {
            const auto files = cro::FileSystem::listFiles(p);
            for (const auto& file : files)
            {
                //we only want ambience files, and not the night version
                //as these aren't specified in the data file
                if (file.extension() == ".xas"
                    && (file.string().find("ambience") == 0 || file.string().find(m_projectSettings.name) == 0)
                    && file.string().find("_n") == std::string::npos)
                {
                    m_audioFiles.emplace_back(p / file);
                }
            }
        };

    processPath(BasePath);

    //check for custom audio
    if (!m_projectSettings.id.empty())
    {
        auto [audioPath, pathDay, pathNight] = getAudioFilePaths();
        processPath(audioPath);

        const auto readCfg = 
            [this](const std::filesystem::path& src, std::array<AudioPreview, AudioID::Count>& dst)
            {
                for (auto& prev : dst)
                {
                    prev.inputFile = std::filesystem::path();
                }

                const auto readProps =
                    [this](const cro::ConfigObject& o, AudioPreview& prev)
                    {
                        for (const auto& p : o.getProperties())
                        {
                            if (p.getName() == "volume")
                            {
                                prev.volume = std::clamp(p.getValue<float>(), 0.f, 2.f);
                            }
                            else if (p.getName() == "path")
                            {
                                const auto path = p.getValue<std::filesystem::path>();
                                if (const auto rel = std::filesystem::relative(path, "assets");
                                    !rel.empty())
                                {
                                    //must check files exists, are mono ogg and under 1mb
                                    std::error_code ec;
                                    if (cro::FileSystem::fileExists(m_projectSettings.workingDirectory / rel)
                                        && std::filesystem::file_size(m_projectSettings.workingDirectory / rel, ec) < MaxAudioFileSize)
                                    {
                                        prev.inputFile = path;
                                    }
                                    else
                                    {
                                        LogW << "Skipped " << path << ": file doesn't exist or is greater than 1MB" << std::endl;
                                    }

                                    //TODO can't really check if files are mono here as it means
                                    //opening and closing them all the time...
                                }
                            }
                        }
                    };


                cro::ConfigFile cfg;
                if (cfg.loadFromFile(src))
                {
                    for (const auto& obj : cfg.getObjects())
                    {
                        if (obj.getName() == "emitter")
                        {
                            const auto& id = obj.getId();
                            if (id == "01")
                            {
                                readProps(obj, dst[0]);
                            }
                            else if (id == "02")
                            {
                                readProps(obj, dst[1]);
                            }
                            else if (id == "03")
                            {
                                readProps(obj, dst[2]);
                            }
                            else if (id == "04")
                            {
                                readProps(obj, dst[3]);
                            }
                            else if (id == "05")
                            {
                                readProps(obj, dst[4]);
                            }
                            else if (id == "06")
                            {
                                readProps(obj, dst[5]);
                            }
                            else if (id == "incidental01")
                            {
                                readProps(obj, dst[6]);
                            }
                            else if (id == "incidental02")
                            {
                                readProps(obj, dst[7]);
                            }
                        }
                    }
                }
            };

        if (cro::FileSystem::fileExists(pathDay))
        {
            readCfg(pathDay, m_audioPreviewsDay);
        }

        if (cro::FileSystem::fileExists(pathNight))
        {
            readCfg(pathNight, m_audioPreviewsNight);
        }
    }

    m_audioIndex = 0;
    if (const auto res = std::find_if(m_audioFiles.begin(), m_audioFiles.end(),
        [this](const std::filesystem::path& p)
        {
            return p == m_courseData.audio;
        });
        res != m_audioFiles.end())
    {
        m_audioIndex = std::distance(m_audioFiles.begin(), res);
    }
}

void CourseState::exportAudioFile()
{
    //for each preview file in day / night
    //check if not already project path, copy file
    std::uint32_t i = 0;
    const auto processFiles = [this, &i](std::array<AudioPreview, AudioID::Count>& previews)
        {
            for (auto& prev : previews)
            {
                if (prev.inputFile.is_absolute()
                    && std::filesystem::file_size(prev.inputFile) < MaxAudioFileSize)
                {
                    const std::filesystem::path dest = std::filesystem::path("golf/sound") / m_projectSettings.id / (std::to_string(i) + ".ogg");
                    std::error_code ec;
                    std::filesystem::copy_file(prev.inputFile, m_projectSettings.workingDirectory / dest, 
                                                std::filesystem::copy_options::overwrite_existing, ec);

                    if (!ec)
                    {
                        prev.inputFile = "assets" / dest;
                    }
                    else
                    {
                        LogE << "Failed to copy " << dest << " - reason: " << ec.message() << std::endl;
                    }
                }
                i++;
            }
        };
    processFiles(m_audioPreviewsDay);
    processFiles(m_audioPreviewsNight);

    //write an audioscape for both day and night
    const std::array EmitterNames =
    {
        std::string("01"),
        std::string("02"),
        std::string("03"),
        std::string("04"),
        std::string("05"),
        std::string("06"),
        std::string("incidental01"),
        std::string("incidental02"),
    };

    cro::ConfigFile dayCfg("audioscape", m_projectSettings.name);
    cro::ConfigFile nightCfg("audioscape", m_projectSettings.name + "_n");
    
    const auto processConfig = 
        [this, &EmitterNames](cro::ConfigFile& cfg, const std::array<AudioPreview, AudioID::Count>& previews)
        {
            auto i = 0;
            for (const auto& prev : previews)
            {
                if (!prev.inputFile.empty()
                    && !prev.inputFile.is_absolute())
                {
                    auto& obj = *cfg.addObject("emitter", EmitterNames[i]);

                    const bool incidental = cfg.getId().find("incidental") != std::string::npos;

                    obj.addProperty("path").setValue(prev.inputFile);
                    obj.addProperty("streaming").setValue(true);
                    obj.addProperty("volume").setValue(prev.volume);
                    obj.addProperty("mixer_channel").setValue(6);
                    obj.addProperty("attenuation").setValue(incidental ? 0.f : 0.01f);
                    obj.addProperty("looped").setValue(!incidental);
                }
                i++;
            }

            //add the default music / plane emitters to each config
            auto* obj = cfg.addObject("emitter", "plane");
            obj->addProperty("path").setValue("assets/golf/sound/ambience/plane.ogg");
            obj->addProperty("streaming").setValue(true);
            obj->addProperty("volume").setValue(2.f);
            obj->addProperty("mixer_channel").setValue(6);
            obj->addProperty("attenuation").setValue(0.01f);
            obj->addProperty("looped").setValue(false);

            obj = cfg.addObject("emitter", "music");
            obj->addProperty("path").setValue("assets/golf/sound/new_hole.ogg");
            obj->addProperty("streaming").setValue(true);
            obj->addProperty("volume").setValue(0.5f);
            obj->addProperty("mixer_channel").setValue(0);
            obj->addProperty("looped").setValue(false);
        };
    processConfig(dayCfg, m_audioPreviewsDay);
    processConfig(nightCfg, m_audioPreviewsNight);


    const auto [_, pathDay, pathNight] = getAudioFilePaths();
    dayCfg.saveToFile(pathDay);
    nightCfg.saveToFile(pathNight);
}

CourseState::AudioPaths CourseState::getAudioFilePaths() const
{
    if (m_projectSettings.id.empty())
    {
        return {};
    }

    const auto audioPath = m_projectSettings.workingDirectory / "golf/sound" / m_projectSettings.id;

    auto pathDay = audioPath / m_projectSettings.name;
    pathDay.replace_extension(".xas");

    auto pathNight = audioPath / (m_projectSettings.name + "_n");
    pathNight.replace_extension(".xas");

    return { audioPath, pathDay, pathNight };
}

void CourseState::loadPreviewTexture(const std::filesystem::path& path)
{
    cro::Image image(true);
    if (image.loadFromFile(path))
    {
        if (image.getSize().x != 640 && image.getSize().y != 480)
        {
            image.resize({ 640u, 480u });
        }
        image.saveToFile(m_projectSettings.workingDirectory / "golf/courses" / m_projectSettings.id / "preview.png", true);

        m_previewTexture.loadFromImage(image);
    }
    else
    {
        cro::FileSystem::showMessageBox("Error", "Failed opening image. See console for details");
    }
}