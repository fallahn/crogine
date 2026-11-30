//Auto-generated source file for Scratchpad Stub 12/06/2026, 10:01:17

#include "SurrealState.hpp"

#include <crogine/core/OSK.hpp>
#include <crogine/gui/Gui.hpp>
#include <crogine/gui/Codepoints.inl>

#include <crogine/ecs/components/Camera.hpp>
#include <crogine/ecs/components/Transform.hpp>
#include <crogine/ecs/components/Callback.hpp>
#include <crogine/ecs/components/Drawable2D.hpp>
#include <crogine/ecs/components/ParticleEmitter.hpp>
#include <crogine/ecs/components/Sprite.hpp>
#include <crogine/ecs/components/SpriteAnimation.hpp>
#include <crogine/ecs/components/Text.hpp>

#include <crogine/ecs/systems/CameraSystem.hpp>
#include <crogine/ecs/systems/CallbackSystem.hpp>
#include <crogine/ecs/systems/ParticleSystem.hpp>
#include <crogine/ecs/systems/ShadowMapRenderer.hpp>
#include <crogine/ecs/systems/ModelRenderer.hpp>
#include <crogine/ecs/systems/SpriteAnimator.hpp>
#include <crogine/ecs/systems/SpriteSystem2D.hpp>
#include <crogine/ecs/systems/SpriteSystem3D.hpp>
#include <crogine/ecs/systems/RenderSystem2D.hpp>
#include <crogine/ecs/systems/TextSystem.hpp>

#include <crogine/graphics/SpriteSheet.hpp>

#include <crogine/util/Constants.hpp>
#include <crogine/util/Easings.hpp>
#include <crogine/util/Wavetable.hpp>

#include <crogine/core/FileSystem.hpp>

namespace
{
#include "Shaders.inl"

    struct ShaderID final
    {
        enum
        {
            Water,
            Shape,
            Terrain,

            Count
        };
    };

    struct RenderFlags final
    {
        enum
        {
            Final = (1 << 0)
        };
    };

    constexpr float XRotation = -0.14f;
    constexpr glm::vec3 HSVDay = glm::vec3(0.f, 0.f, 1.f);
    constexpr glm::vec3 HSVNight = glm::vec3(149.f/255.f, 80.f/255.f, 120.f/255.f);
}

SurrealState::SurrealState(cro::StateStack& stack, cro::State::Context context)
    : cro::State    (stack, context),
    m_gameScene     (context.appInstance.getMessageBus()),
    m_uiScene       (context.appInstance.getMessageBus())
{
    context.mainWindow.loadResources([this]() {
        addSystems();
        loadAssets();
        createScene();
        createUI();
    });

    //defined in the detail folder of cro source...
    //std::vector<std::uint8_t> temp(1024);

    //auto* f = FOPEN("assets/pnp.png", "rb");
    //LogI << "ftell begin " << FTELL(f) << std::endl;
    //LogI << "fread " << FREAD(temp.data(), 1024, 1, f) << std::endl;
    //LogI << "ftell middle " << FTELL(f) << std::endl;

    //for (auto i = 0; i < 4; ++i)
    //{
    //    LogI << FGET(f) << std::endl;
    //}

    //LogI << "fseek: " << FSEEK(f, 0, IO_END) << std::endl;;
    //LogI << "ftell end " << FTELL(f) << std::endl;
    //FCLOSE(f);
}

//public
bool SurrealState::handleEvent(const cro::Event& evt)
{
    if (ImGui::GetIO().WantCaptureMouse || ImGui::GetIO().WantCaptureKeyboard)
    {
        return true;
    }

    if (evt.type == SDL_EVENT_KEY_DOWN)
    {
        switch (evt.key.key)
        {
        default: break;
        case SDLK_BACKSPACE:
        case SDLK_ESCAPE:
            requestStackClear();
            requestStackPush(0);
            break;
        case SDLK_SPACE:
            cro::OSK::show([](bool submitted, const cro::String& str)
                {
                    if (!submitted)
                    {
                        LogI << "Input was cancelled" << std::endl;
                    }
                    else
                    {
                        LogI << "Input is: " << str.toUtf8Char() << std::endl;
                    }
                });
            break;
        //case SDLK_B:
        //{
        //    const auto path = cro::FileSystem::openFileDialogue("assets/images", "png,jpg", true);
        //    if (path.empty())
        //    {
        //        LogI << "User cancelled" << std::endl;
        //    }
        //    else
        //    {
        //        LogI << "selected files: " << path << std::endl;
        //    }
        //}
        //    break;
        }
    }

    m_gameScene.forwardEvent(evt);
    m_uiScene.forwardEvent(evt);
    return true;
}

void SurrealState::handleMessage(const cro::Message& msg)
{
    m_gameScene.forwardMessage(msg);
    m_uiScene.forwardMessage(msg);
}

bool SurrealState::simulate(float dt)
{
    //float move = 0.f;
    //if (cro::Keyboard::isKeyPressed(SDLK_UP))
    //{
    //    move += 1.f;
    //}
    //if (cro::Keyboard::isKeyPressed(SDLK_DOWN))
    //{
    //    move -= 1.f;
    //}
    //if (move != 0)
    //{
    //    auto cam = m_gameScene.getActiveCamera();
    //    cam.getComponent<cro::Transform>().rotate(cro::Transform::X_AXIS, move * dt);
    //}


    static float accum = 0.f;
    accum += dt;
    glUseProgram(m_waveShader.ID);
    glUniform1f(m_waveShader.timeUniform, accum);

    m_gameScene.simulate(dt);
    m_uiScene.simulate(dt);
    return true;
}

void SurrealState::preRender()
{
    m_gameScene.preRender();

    auto& cam = m_gameScene.getActiveCamera().getComponent<cro::Camera>();
    cam.setActivePass(cro::Camera::Pass::Reflection);
    cam.reflectionBuffer.clear();
    m_gameScene.render();
    cam.reflectionBuffer.display();

    //in my infinite wisdom I made the render flags for refraction
    //the same as final and now we have to hack out water rendering...
    cam.setRenderFlags(cro::Camera::Pass::Final, ~RenderFlags::Final);
    cam.setActivePass(cro::Camera::Pass::Refraction);
    cam.refractionBuffer.clear();
    m_gameScene.render();
    cam.refractionBuffer.display();


    cam.setRenderFlags(cro::Camera::Pass::Final, /*cro::RenderFlags::All*/RenderFlags::Final);
    cam.setActivePass(cro::Camera::Pass::Final);
}

void SurrealState::render()
{
    m_gameScene.render();
    m_uiScene.render();
}

//private
void SurrealState::addSystems()
{
    auto& mb = getContext().appInstance.getMessageBus();
    m_gameScene.addSystem<cro::CallbackSystem>(mb);
    m_gameScene.addSystem<cro::CameraSystem>(mb);
    m_gameScene.addSystem<cro::SpriteAnimationSystem>(mb);
    m_gameScene.addSystem<cro::SpriteSystem3D>(mb);
    m_gameScene.addSystem<cro::ShadowMapRenderer>(mb);
    m_gameScene.addSystem<cro::ModelRenderer>(mb);
    m_gameScene.addSystem<cro::ParticleSystem>(mb);

    m_uiScene.addSystem<cro::SpriteSystem2D>(mb);
    m_uiScene.addSystem<cro::TextSystem>(mb);
    m_uiScene.addSystem<cro::CameraSystem>(mb);
    m_uiScene.addSystem<cro::RenderSystem2D>(mb);
}

void SurrealState::loadAssets()
{
}

void SurrealState::createScene()
{
    m_gameScene.setCubemap("assets/skybox/blue/cubemap.ccm");

    auto skyWave = cro::Util::Wavetable::sine(0.005f);
    for (auto& f : skyWave)
    {
        f += 1.f;
        f *= 0.5f;
    }

    //makes the skybox rotate / change colour
    auto entity = m_gameScene.createEntity();
    entity.addComponent<cro::Transform>();
    entity.addComponent<cro::Callback>().active = true;
    entity.getComponent<cro::Callback>().setUserData<const std::vector<float>>(skyWave);
    entity.getComponent<cro::Callback>().function =
        [this](cro::Entity e, float dt)
        {
            static float YRotation = 0.f;
            YRotation += dt * 0.01f;

            glm::quat q = cro::Transform::QUAT_IDENTITY;
            q = glm::rotate(q, XRotation, cro::Transform::X_AXIS);
            q = glm::rotate(q, YRotation, cro::Transform::Y_AXIS);

            m_gameScene.setSkyboxOrientation(q);

            const auto& wavetable = e.getComponent<cro::Callback>().getUserData<const std::vector<float>>();
            static std::uint32_t idx = 0;
            const float blend = wavetable[idx];

            glm::vec3 mixed = glm::mix(HSVDay, HSVNight, blend);
            float r, g, b;
            ImGui::ColorConvertHSVtoRGB(mixed.x, mixed.y, mixed.z, r, g, b);

            m_gameScene.getSunlight().getComponent<cro::Sunlight>().setColour({ r,g,b });
            m_gameScene.setStarsAmount(1.f - mixed.z);
            idx = (idx + 1) % wavetable.size();
        };


    cro::Entity waterEntity;
    cro::ModelDefinition md(m_resources);
    if (md.loadFromFile("assets/water/plane.cmt"))
    {
        entity = m_gameScene.createEntity();
        entity.addComponent<cro::Transform>().setScale(glm::vec3(4.f));
        md.createModel(entity);

        entity.getComponent<cro::Model>().setRenderFlags(RenderFlags::Final);

        const std::string normalsPath = "assets/water/normals/";
        const auto files = cro::FileSystem::listFiles(normalsPath);

        if (!files.empty())
        {
            cro::Image img;
            img.loadFromFile(normalsPath + files[0].string());
            m_arrayTexture.create(img.getSize().x, img.getSize().y);

            glBindTexture(GL_TEXTURE_2D_ARRAY, m_arrayTexture.getGLHandle());
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);

            for (auto i = 0u; i < std::min(static_cast<std::uint32_t>(files.size()), m_arrayTexture.getLayerCount()); ++i)
            {
                if (i)
                {
                    img.loadFromFile(normalsPath + files[i].string());
                }
                m_arrayTexture.insertLayer(img, i);
            }
        }

        const std::string FrameCount = "#define MAXFRAMES " + std::to_string(files.size()) + ".0\n";

        m_resources.shaders.loadFromString(ShaderID::Water,
            cro::ModelRenderer::getDefaultVertexShader(cro::ModelRenderer::VertexShaderID::VertexLit), 
            WaterFrag, "#define TEXTURED\n#define BUMP\n#define RX_SHADOWS\n#define REFLECTION_PLANE\n" + FrameCount);
        auto& shader = m_resources.shaders.get(ShaderID::Water);
        const auto waterMatID = m_resources.materials.add(shader);
        m_waveShader.ID = shader.getGLHandle();
        m_waveShader.timeUniform = shader.getUniformID("u_time");
        /*m_waveShader.fogDensity = shader.getUniformID("u_density");
        m_waveShader.fogEnd = shader.getUniformID("u_fogEnd");
        m_waveShader.fogStart = shader.getUniformID("u_fogStart");*/

        auto& mat = m_resources.materials.get(waterMatID);
        cro::TextureID tid(m_arrayTexture.getGLHandle(), true);
        mat.setProperty("u_normalMap", tid);
        mat.setProperty("u_skybox", m_gameScene.getCubemap());

        entity.getComponent<cro::Model>().setMaterial(0, mat);
        waterEntity = entity;
    }

    m_resources.shaders.loadFromString(ShaderID::Shape,
        cro::ModelRenderer::getDefaultVertexShader(cro::ModelRenderer::VertexShaderID::VertexLit),
        ShapeFrag);

    auto& shader = m_resources.shaders.get(ShaderID::Shape);
    const auto matID = m_resources.materials.add(shader);
    auto material = m_resources.materials.get(matID);


    cro::EmitterSettings emitterSettings;
    emitterSettings.loadFromFile("assets/water/drips.cps", m_resources.textures);
    emitterSettings.inheritRotation = false;

    if (md.loadFromFile("assets/water/cone.cmt"))
    {
        entity = m_gameScene.createEntity();
        entity.addComponent<cro::Transform>().setPosition({ -6.f, -15.f, -6.f });
        entity.addComponent<cro::Callback>().active = true;
        entity.getComponent<cro::Callback>().function =
            [](cro::Entity e, float dt)
            {
                e.getComponent<cro::Transform>().rotate(cro::Transform::Z_AXIS, dt * 0.1f);

                e.getComponent<cro::Transform>().move({ 0.f, 1.f * dt, 0.f });
                if (e.getComponent<cro::Transform>().getPosition().y > 12.f)
                {
                    e.getComponent<cro::Transform>().move({ 0.f, -24.f, 0.f });
                }
            };
        md.createModel(entity);

        //TODO use a lazy loader save creating unused shaders
        entity.getComponent<cro::Model>().setMaterial(0, material);
        entity.getComponent<cro::Model>().setMaterialProperty(0, "u_maskColour", glm::vec4(0.5f, 0.5f, 1.f, 0.5f));
        entity.getComponent<cro::Model>().setMaterialProperty(0, "u_colour", glm::vec4(1.f, 1.f, 0.2f, 1.f));

        auto parent = entity;
        const std::vector<glm::vec3> offsets =
        {
            glm::vec3(0.9f, -0.95f, 0.f),
            glm::vec3(-0.9f, -0.95f, 0.f),
            glm::vec3(-0.45f, -0.95f, 0.45f),
        };

        for (const auto& offset : offsets)
        {
            entity = m_gameScene.createEntity();
            entity.addComponent<cro::Transform>().setPosition(offset);
            entity.addComponent<cro::ParticleEmitter>().settings = emitterSettings;
            entity.getComponent<cro::ParticleEmitter>().start();
            parent.getComponent<cro::Transform>().addChild(entity.getComponent<cro::Transform>());
        }
    }
    if (md.loadFromFile("assets/water/cube.cmt"))
    {
        entity = m_gameScene.createEntity();
        entity.addComponent<cro::Transform>().setPosition({ 8.f, -32.f, -12.f });
        entity.addComponent<cro::Callback>().active = true;
        entity.getComponent<cro::Callback>().function =
            [](cro::Entity e, float dt)
            {
                e.getComponent<cro::Transform>().rotate(cro::Transform::Z_AXIS, dt * -0.1f);
                e.getComponent<cro::Transform>().rotate(cro::Transform::X_AXIS, dt * 0.2f);

                e.getComponent<cro::Transform>().move({ 0.f, 0.7f * dt, 0.f });
                if (e.getComponent<cro::Transform>().getPosition().y > 16.f)
                {
                    e.getComponent<cro::Transform>().move({ 0.f, -32.f, 0.f });
                }
            };
        md.createModel(entity);

        //TODO use a lazy loader save creating unused shaders
        entity.getComponent<cro::Model>().setMaterial(0, material);
        entity.getComponent<cro::Model>().setMaterialProperty(0, "u_maskColour", glm::vec4(0.5f, 0.5f, 1.f, 0.5f));
        entity.getComponent<cro::Model>().setMaterialProperty(0, "u_colour", glm::vec4(0.f, 0.3f, 0.94f, 1.f));

        entity.addComponent<cro::ParticleEmitter>().settings = emitterSettings;
        entity.getComponent<cro::ParticleEmitter>().start();
    }

    md.createWireframe(true);
    if (md.loadFromFile("assets/models/debug_capsule.cmt"))
    {
        entity = m_gameScene.createEntity();
        entity.addComponent<cro::Transform>().setPosition({ 0.f, 1.f, -2.f });
        md.createModel(entity);
    }
    md.createWireframe(false);

    if (md.loadFromFile("assets/water/head.cmt"))
    {
        entity = m_gameScene.createEntity();
        entity.addComponent<cro::Transform>().setPosition({ 0.f, 10.f, -20.f });
        entity.getComponent<cro::Transform>().rotate(cro::Transform::Y_AXIS, cro::Util::Const::PI);
        md.createModel(entity);

        struct HeadData final
        {
            std::vector<float> wavetable1 = cro::Util::Wavetable::sine(0.1f);
            std::vector<float> wavetable2 = cro::Util::Wavetable::sine(0.02f, 0.35f);
            std::uint32_t index1 = 0;
            std::uint32_t index2 = 0;
        };

        entity.addComponent<cro::Callback>().active = true;
        entity.getComponent<cro::Callback>().setUserData<HeadData>();
        entity.getComponent<cro::Callback>().function =
            [](cro::Entity e, float)
            {
                auto& [table1, table2, idx1, idx2] = e.getComponent<cro::Callback>().getUserData<HeadData>();
                e.getComponent<cro::Transform>().setPosition({-14.f, 12.f + (table1[idx1]), -30.f });

                glm::quat q = glm::rotate(cro::Transform::QUAT_IDENTITY, 0.5f, cro::Transform::X_AXIS);
                q = glm::rotate(q, table2[idx2] + cro::Util::Const::PI, cro::Transform::Y_AXIS);
                e.getComponent<cro::Transform>().setRotation(q);

                idx1 = (idx1 + 1) % table1.size();
                idx2 = (idx2 + 1) % table2.size();
            };
    }

    //terrain
    if (md.loadFromFile("assets/water/heightmesh.cmt"))
    {
        entity = m_gameScene.createEntity();
        entity.addComponent<cro::Transform>().setPosition({ 0.f, -3.f, -30.f });
        entity.getComponent<cro::Transform>().setScale(glm::vec3(40.f, 20.f, 1.f)); //height scale MUST be 1 as we calc this in the shader
        entity.getComponent<cro::Transform>().rotate(cro::Transform::X_AXIS, -(cro::Util::Const::PI / 2.f));
        md.createModel(entity);

        m_resources.shaders.loadFromString(ShaderID::Terrain, TerrainVertex, TerrainFrag);
        const auto& heightmapA = m_resources.textures.get("assets/water/heightmap/heightmap_a.png");
        const auto& normalmapA = m_resources.textures.get("assets/water/heightmap/normal_a.png");
        const auto& heightmapB = m_resources.textures.get("assets/water/heightmap/heightmap_b.png");
        const auto& normalmapB = m_resources.textures.get("assets/water/heightmap/normal_b.png");

        auto& diffuseMap = m_resources.textures.get("assets/water/cliffs.png");
        //diffuseMap.setSmooth(true);
        diffuseMap.setRepeated(false);

        const auto& shader = m_resources.shaders.get(ShaderID::Terrain);
        const auto m = m_resources.materials.add(shader);
        auto& mat = m_resources.materials.get(m);
        mat.setProperty("u_heightMapA", heightmapA);
        mat.setProperty("u_normalMapA", normalmapA);
        mat.setProperty("u_heightMapB", heightmapB);
        mat.setProperty("u_normalMapB", normalmapB);
        mat.setProperty("u_diffuseMap", diffuseMap);
        entity.getComponent<cro::Model>().setMaterial(0, mat);

        m_terrainShader.ID = shader.getGLHandle();
        m_terrainShader.blend = shader.getUniformID("u_blend");
    }

    //entity to animate terrain morph
    struct TerrainData final
    {
        float blend = 0.f;
        float stateTime = 8.f;
        std::int32_t state = 0;
    };
    entity = m_gameScene.createEntity();
    entity.addComponent<cro::Callback>().active = true;
    entity.getComponent<cro::Callback>().setUserData<TerrainData>();
    entity.getComponent<cro::Callback>().function =
        [this](cro::Entity e, float dt)
        {
            const auto Speed = dt * 0.01f;
            auto& [blend, ct, state] = e.getComponent<cro::Callback>().getUserData<TerrainData>();
            switch (state)
            {
            default:
            case 0:
                ct -= dt;
                if (ct < 0)
                {
                    ct += 8.f;
                    if (blend == 0)
                    {
                        state = 1;
                    }
                    else
                    {
                        state = 2;
                    }
                }
                break;
            case 1:
                blend = std::min(1.f, blend + Speed);
                glUseProgram(m_terrainShader.ID);
                glUniform1f(m_terrainShader.blend, cro::Util::Easing::easeInOutSine(blend));
                if (blend == 1)
                {
                    state = 0;
                }
                break;
            case 2:
                blend = std::max(0.f, blend - Speed);
                glUseProgram(m_terrainShader.ID);
                glUniform1f(m_terrainShader.blend, cro::Util::Easing::easeInOutSine(blend));
                if (blend == 0)
                {
                    state = 0;
                }
                break;
            }
        };


    cro::SpriteSheet spriteSheet;
    spriteSheet.loadFromFile("assets/sprites/poopsnail.spt", m_resources.textures);

    for (auto i = 0; i < 3; ++i)
    {
        entity = m_gameScene.createEntity();
        entity.addComponent<cro::Transform>().setScale(glm::vec3(1.f) / 32.f);
        entity.getComponent<cro::Transform>().setPosition({ i - 1, 1.f - 1.f });
        entity.addComponent<cro::Model>();
        entity.addComponent<cro::Sprite>() = spriteSheet.getSprite("poopsnail");
        entity.addComponent<cro::SpriteAnimation>().play(0);
    }




    auto resize = [](cro::Camera& cam)
    {
        //NOTE if we change the far plane update the fog calc in the water shader!
        glm::vec2 size(cro::App::getWindow().getSize());
        cam.viewport = { 0.f, 0.f, 1.f, 1.f };
        cam.setPerspective(80.f * cro::Util::Const::degToRad, size.x / size.y, 0.1f, 50.f);
    };

    auto& cam = m_gameScene.getActiveCamera().getComponent<cro::Camera>();
    cam.resizeCallback = resize;
    resize(cam);

    cam.shadowMapBuffer.create(2048, 2048);
    cam.setBlurPassCount(1);
    cam.setMaxShadowDistance(10.f);
    cam.setShadowExpansion(1.f);

    cam.reflectionBuffer.create(1024, 1024);

    cro::RenderTarget::Context ctx;
    ctx.depthTexture = true;
    ctx.width = 512;
    ctx.height = 512;
    cam.refractionBuffer.create(ctx);
    cam.refractionBuffer.setSmooth(true);


    cam.setRenderFlags(cro::Camera::Pass::Reflection, ~RenderFlags::Final);
    //cam.setRenderFlags(cro::Camera::Pass::Refraction, ~RenderFlags::Final);

    m_gameScene.getActiveCamera().getComponent<cro::Transform>().setPosition({ 0.f, 1.44f, 2.f });
    m_gameScene.getActiveCamera().getComponent<cro::Transform>().setRotation(cro::Transform::X_AXIS, XRotation);

    m_gameScene.getSunlight().getComponent<cro::Transform>().rotate(cro::Transform::X_AXIS, -1.f);
    m_gameScene.getSunlight().getComponent<cro::Transform>().rotate(cro::Transform::Y_AXIS, 0.35f);

    //registerWindow([this, &cam]() 
    //    {
    //        if (ImGui::Begin("Cam"))
    //        {
    //            //ImGui::Image(m_gameScene.getActiveCamera().getComponent<cro::Camera>().shadowMapBuffer.getTexture(0), { 128.f, 128.f }, { 0.f, 1.f }, { 1.f, 0.f });
    //            //ImGui::SameLine();
    //            //ImGui::Image(m_gameScene.getActiveCamera().getComponent<cro::Camera>().reflectionBuffer.getTexture(), { 128.f, 128.f }, { 0.f, 1.f }, { 1.f, 0.f });
    //            //ImGui::SameLine();
    //            //ImGui::Image(m_gameScene.getActiveCamera().getComponent<cro::Camera>().refractionBuffer.getDepthTexture(), { 128.f, 128.f }, { 0.f, 1.f }, { 1.f, 0.f });
    //        }
    //        ImGui::End();        
    //    });
}

void SurrealState::createUI()
{
    m_resources.fonts.load(10, "assets/fonts/kenney_input_xbox_series.ttf");
    m_resources.fonts.load(11, "assets/fonts/VeraMono.ttf");

    cro::FontAppendmentContext ctx;
    ctx.allowFillColour = false;
    ctx.allowBold = false;
    ctx.allowOutline = false;
    ctx.codepointRange = { 0xE000, 0xE016 };
    m_resources.fonts.get(11).appendFromFile("assets/fonts/kenney_input_xbox_series.ttf", ctx);
    ctx.codepointRange = cro::CodePointRange::EmojiLower;
    m_resources.fonts.get(11).appendFromFile("assets/fonts/TwemojiCOLRv0.ttf", ctx);
    ctx.codepointRange = cro::CodePointRange::EmojiMid;
    m_resources.fonts.get(11).appendFromFile("assets/fonts/TwemojiCOLRv0.ttf", ctx);
    ctx.codepointRange = cro::CodePointRange::EmojiUpper;
    m_resources.fonts.get(11).appendFromFile("assets/fonts/TwemojiCOLRv0.ttf", ctx);

    cro::String str(std::uint32_t(0xE00C));
    str += std::uint32_t(0xE002);
    str += std::uint32_t(0xE004);
    str += std::uint32_t(0xE012);
    str += EmAngry;
    str += EmRedHeart;

    auto entity = m_uiScene.createEntity();
    entity.addComponent<cro::Transform>().setPosition({ 20.f, 100.f });
    entity.addComponent<cro::Drawable2D>();
    entity.addComponent<cro::Text>(m_resources.fonts.get(11)).setString(str);
    //entity.getComponent<cro::Text>().setFillColour(cro::Colour::Green);
    //entity.getComponent<cro::Text>().setFillColour(cro::Colour::Red, 1);
    //entity.getComponent<cro::Text>().setFillColour(cro::Colour::Blue, 2);
    //entity.getComponent<cro::Text>().setFillColour(cro::Colour::Yellow, 3);
    entity.getComponent<cro::Text>().setCharacterSize(30);
    //entity.addComponent<cro::Text>(m_resources.fonts.get(11)).setString("Hello World!");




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