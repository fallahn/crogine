/*-----------------------------------------------------------------------

Matt Marchant 2020 - 2026
http://trederia.blogspot.com

crogine application - Zlib license.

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

#include "MenuState.hpp"
#include "MyApp.hpp"
#include "rapidcsv.h"
#include "odin.h"

#include <crogine/core/App.hpp>
#include <crogine/core/SysTime.hpp>
#include <crogine/core/Mouse.hpp>
#include <crogine/gui/Gui.hpp>

#include <crogine/ecs/components/Transform.hpp>
#include <crogine/ecs/components/Sprite.hpp>
#include <crogine/ecs/components/SpriteAnimation.hpp>
#include <crogine/ecs/components/Callback.hpp>
#include <crogine/ecs/components/Drawable2D.hpp>
#include <crogine/ecs/components/Text.hpp>
#include <crogine/ecs/components/UIInput.hpp>
#include <crogine/ecs/components/Camera.hpp>

#include <crogine/ecs/systems/CallbackSystem.hpp>
#include <crogine/ecs/systems/TextSystem.hpp>
#include <crogine/ecs/systems/SpriteSystem2D.hpp>
#include <crogine/ecs/systems/SpriteAnimator.hpp>
#include <crogine/ecs/systems/UISystem.hpp>
#include <crogine/ecs/systems/CameraSystem.hpp>
#include <crogine/ecs/systems/RenderSystem2D.hpp>

#include <crogine/graphics/SpriteSheet.hpp>
#include <crogine/graphics/SimpleVertexArray.hpp>

#include <crogine/util/Easings.hpp>
#include <crogine/util/Random.hpp>
#include <crogine/util/String.hpp>

#include <crogine/detail/OpenGL.hpp>
#include <crogine/detail/glm/gtc/type_ptr.hpp>

#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

using namespace sp;

namespace
{
    constexpr glm::vec2 ViewSize(1920.f, 1080.f);
    //constexpr glm::vec2 ViewSize(1280.f, 720.f);
    constexpr float MenuSpacing = 40.f;

    bool activated(const cro::ButtonEvent& evt)
    {
        switch (evt.type)
        {
        default: return false;
        case SDL_EVENT_MOUSE_BUTTON_UP:
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            return evt.button.button == SDL_BUTTON_LEFT;
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
            return evt.gbutton.button == SDL_GAMEPAD_BUTTON_SOUTH;
        case SDL_EVENT_FINGER_UP:
        case SDL_EVENT_FINGER_DOWN:
            return true;
        case SDL_EVENT_KEY_UP:
        case SDL_EVENT_KEY_DOWN:
            return (evt.key.key == SDLK_SPACE || evt.key.key == SDLK_RETURN);
        }
    }

    bool showVideoPlayer = false;
    bool showMusicPlayer = false;
    bool showBoilerplate = false;
    bool showQuantizer = false;
    bool showMoonPhase = false;
    bool showCubemap = false;

    cro::ConfigFile testFile;

    //bool spawnActive = true;

    const std::string CloudFrag =
R"(
uniform sampler2D u_texture;
uniform float u_time = 0.0;

VARYING_IN vec2 v_texCoord;

OUTPUT

const float BlendMultiplier = 0.5;

vec4 fetchColour(float offset, float speedMultiplier)
{
    vec4 colour = texture(u_texture, v_texCoord + vec2((u_time * speedMultiplier) + offset, 0.0)) * BlendMultiplier;
    colour.rgb *= colour.a;

    return colour;
}

void main()
{
    vec4 colour = fetchColour(0.0, 0.01);
    colour += fetchColour(0.35, 0.012);

    float mask = texture(u_texture, v_texCoord + vec2(sin(u_time * 0.01) * 0.01, 0.0)).a;
    colour.rgb *= (mask * mask * mask);
    colour.a = 1.0;

    FRAG_OUT = colour;
})";

    std::int32_t cloudUniform = -1;
    std::uint32_t cloudID = 0;


    const std::string QuantizeFrag =
R"(
uniform sampler2D u_texture;
uniform int u_levels = 3;

VARYING_IN vec2 v_texCoord;

OUTPUT

void main()
{
    vec4 colour = TEXTURE(u_texture, v_texCoord);

    colour.rgb *= u_levels;
    colour.rgb = round(colour.rgb);
    colour.rgb /= u_levels;

    FRAG_OUT = vec4(colour.rgb, colour.a);
})";

    const std::string MoonFrag =
R"(
uniform sampler2D u_texture;
uniform mat2 u_rotation = mat2(1.0);
uniform vec3 u_lightDir;

VARYING_IN vec2 v_texCoord;

OUTPUT

vec3 sphericalNormal(vec2 coord)
{
//hack cos moon png is 1/4 size actual texture
coord *= 2.0;
coord -= 0.5;

    coord = clamp(coord, 0.0, 1.0);

    float dx  = ( coord.x - 0.5 ) * 2.0;
    float dy  = ( coord.y - 0.5 ) * 2.0;
    float distSqr = (dx * dx) + (dy * dy);
         
    return normalize(vec3(dx, dy, 1.0 - distSqr));
}

const float Levels = 20.0;
const vec3 skyColour = vec3(0.01, 0.001, 0.1);

void main()
{
    vec2 coord = v_texCoord - 0.5;
    coord = u_rotation * coord;
    coord += 0.5;

    vec4 colour = TEXTURE(u_texture, coord);

    vec3 normal = sphericalNormal(coord);
    float amount = smoothstep(-0.1, 0.1, dot(normal, u_lightDir));

    amount *= Levels;
    amount = floor(amount);
    amount /= Levels;

    amount = 0.05 + (0.95 * amount);

    FRAG_OUT = vec4(mix(skyColour, colour.rgb, amount), colour.a);
})";

    struct ShaderUniform final
    {
        std::uint32_t shaderID = 0;
        std::int32_t levels = -1;
        std::int32_t rotation = -1;
    }quantizeUniform;

    ShaderUniform moonUniform;

    struct OdinObject final
    {
        OdinEncoder* encoder = nullptr;
        OdinDecoder* decoder = nullptr;

        //SDL_AudioDeviceID playbackDevice = 0; //SDL Playback device
        //SDL_AudioDeviceID recordDevice = 0; //SDL Record device
        SDL_AudioStream* inputStream = nullptr;
        SDL_AudioStream* outputStream = nullptr;

        bool active = false;

        OdinObject()
        {
            if (const auto res = odin_initialize(ODIN_VERSION); res != ODIN_ERROR_SUCCESS)
            {
                LogI << "Failed init Odin: " << res << std::endl;
            }
            else
            {
                if (const auto encRes = odin_encoder_create(1234, 48000, false, &encoder); encRes != ODIN_ERROR_SUCCESS)
                {
                    LogI << "Failed creating encoder: " << encRes << std::endl;
                }
                else
                {
                    auto pipeline = odin_encoder_get_pipeline(encoder);
                    
                    //TODO insert the voice activation effect here
                    
                    
                    std::uint32_t apm_id = 0;
                    odin_pipeline_insert_apm_effect(pipeline, 0, 48000, false, &apm_id);

                    OdinApmConfig config = {};
                    config.echo_canceller = false; //don't know how to get the loopback audio in order to feed this...
                    config.high_pass_filter = true;
                    config.transient_suppressor = true;
                    config.noise_suppression_level = ODIN_NOISE_SUPPRESSION_LEVEL_MODERATE;
                    config.gain_controller_version = ODIN_GAIN_CONTROLLER_VERSION_V2;

                    odin_pipeline_set_apm_config(pipeline, apm_id, &config);

                    //hmm trying to use mono playback causes the audio to break up
                    if (const auto decRes = odin_decoder_create(48000, true, &decoder); decRes != ODIN_ERROR_SUCCESS)
                    {
                        LogI << "Failed creating decoder: " << decRes << std::endl;
                    }
                }
            }
        }


        ~OdinObject()
        {
            if (decoder)
            {
                odin_decoder_free(decoder);
            }

            if (encoder)
            {
                odin_encoder_free(encoder);
            }

            if (inputStream)
            {
                SDL_DestroyAudioStream(inputStream);
            }

            if (outputStream)
            {
                SDL_DestroyAudioStream(outputStream);
            }
            odin_shutdown();
        }
    };
    std::unique_ptr<OdinObject> odin;
}

MenuState::MenuState(cro::StateStack& stack, cro::State::Context context, MyApp& app, cro::ResourceCollection& rc)
    : cro::State    (stack, context),
    m_gameInstance  (app),
    m_resources     (rc),
    m_scene         (context.appInstance.getMessageBus()),
    m_timePicker    ()
{
    app.unloadPlugin();

    const auto t = std::time(nullptr);
    m_timePicker = *std::gmtime(&t);
    m_moonPhase.update(t);

    //launches a loading screen (registered in MyApp.cpp)
    context.mainWindow.loadResources([this]() {
        //add systems to scene
        addSystems();
        //load assets (textures, shaders, models etc)
        loadAssets();
        //create some entities
        createScene();
        //create ImGui stuff
        createUI();
    });

    m_musicName = "No File";

    loadConfig();

    //registerWindow([this]()
    //    {
    //        ImGui::Begin("Curves");
    //        //ImGui::PlotLines("Linear", m_linearPower.data(), m_linearPower.size());
    //        //ImGui::PlotLines("Curved", m_curvedPower.data(), m_linearPower.size());
    //        const auto relPos = cro::Mouse::getRelativePosition();
    //        const auto globalPos = cro::Mouse::getGlobalPosition();
    //        const auto pos = cro::Mouse::getPosition();

    //        ImGui::Text("Relative: %3.2f, %3.2f", relPos.x, relPos.y);
    //        ImGui::Text("Global: %3.2f, %3.2f", globalPos.x, globalPos.y);
    //        ImGui::Text("Position: %3.2f, %3.2f", pos.x, pos.y);

    //        ImGui::End();
    //    });

    //registerWindow(std::bind(&MenuState::odinWindow, this));

    /*auto* fonts = ImGui::GetIO().Fonts;
    static const std::vector<ImWchar> rangesB = { 0x231a, 0x23fe, 0x256d, 0x2bd1, 0x10000, 0x10FFFF, 0 };
    ImFontConfig config;
    config.MergeMode = true;
    config.FontBuilderFlags |= (1 << 8) | (1 << 9);



    const std::string winPath = "C:/Windows/Fonts/seguiemj.ttf";
    if (cro::FileSystem::fileExists(winPath))
    {
        fonts->AddFontFromFileTTF(winPath.c_str(), 10.f, &config, rangesB.data());
    }


    static bool loaded = testFile.loadFromFile("goodfile.cfg");
    registerWindow([]() 
        {
            if (ImGui::Begin("Config File"))
            {
                if (loaded)
                {
                    ImGui::Text("Name: %s, ID: %s", testFile.getName().c_str(), testFile.getId().c_str());

                    const auto& objs = testFile.getObjects();
                    for (const auto& obj : objs)
                    {
                        ImGui::Text("Object: %s, ID: %s", obj.getName().c_str(), obj.getId().c_str());
                        const auto& props = obj.getProperties();
                        for (const auto& prop : props)
                        {
                            ImGui::Text("Property %s: %s", prop.getName().c_str(), prop.getValue<std::string>().c_str());

                            const auto v = prop.getValue<glm::vec4>();
                            ImGui::Text("Property %s: %3.2f, %3.2f, %3.2f, %3.2f", prop.getName().c_str(), v.x,v.y,v.z,v.w);
                        }
                        ImGui::NewLine();
                    }
                    ImGui::Separator();
                    const auto& props = testFile.getProperties();
                    for (const auto& prop : props)
                    {
                        ImGui::Text("Property %s: %s", prop.getName().c_str(), prop.getValue<std::string>().c_str());
                    }
                }
                else
                {
                    ImGui::Text("Failed to parse config file");
                }
            }
            ImGui::End();        
        });*/

    //cro::ConfigFile outFile("test object", "test_id");
    //outFile.addProperty("test_string", "this is a test string");
    //outFile.addProperty("utf_string").setValue(cro::String(std::uint32_t(0x1F602)));
    //outFile.addProperty("test_colour").setValue(cro::Colour::Magenta);
    //auto* obj = outFile.addObject("some_object");
    //obj->addProperty("test_vector").setValue(glm::vec4(1.f));
    //obj->setId("this_is_an_id");
    //auto* subObj = obj->addObject("another_obj");
    //subObj->addProperty("bool_prop").setValue(false);
    //subObj->addProperty("bool_prop_02").setValue(true);
    //outFile.save("test.cfg");
}

//public
bool MenuState::handleEvent(const cro::Event& evt)
{
    if(ImGui::GetIO().WantCaptureMouse || ImGui::GetIO().WantCaptureKeyboard)
    {
        return true;
    }

    const auto fw = 
        []()
        {
            if (cro::GameController::hasPSLayout(0))
            {
                cro::GameController::rumbleStart(0, (std::numeric_limits<std::uint16_t>::max() / 5) * 3, 0, 150);
            }
            else
            {
                cro::GameController::rumbleStart(0, 10000, (std::numeric_limits<std::uint16_t>::max() / 5) * 2, 150);
            }
        };

    const auto hio =
        []()
        {
            if (cro::GameController::hasPSLayout(0))
            {
                cro::GameController::rumbleStart(0, (std::numeric_limits<std::uint16_t>::max() / 5) * 4, 0, 1500);
            }
            else
            {
                cro::GameController::rumbleStart(0, 8000, (std::numeric_limits<std::uint16_t>::max() / 5)/2, 1500);
            }
        };

    const auto bounce =
        []()
        {
            if (cro::GameController::hasPSLayout(0))
            {
                cro::GameController::rumbleStart(0, 1000, (std::numeric_limits<std::uint16_t>::max() / 5) * 3, 100);
            }
            else
            {
                cro::GameController::rumbleStart(0, 6000, (std::numeric_limits<std::uint16_t>::max() / 5) * 1, 150);
            }
        };


    const auto rumbleLow = [](std::uint16_t strength, std::uint16_t dur = 500)
        {
            cro::GameController::rumbleStart(0, (std::numeric_limits<std::uint16_t>::max() / 5) * strength, 0, dur);
        };

    const auto rumbleHigh = [](std::uint16_t strength, std::uint16_t dur = 500)
        {
            cro::GameController::rumbleStart(0, 0, (std::numeric_limits<std::uint16_t>::max() / 5) * strength, dur);
        };

    if (evt.type == SDL_EVENT_KEY_DOWN)
    {
        switch (evt.key.key)
        {
        default: break;
        case SDLK_1:
            //rumbleLow(1);
            fw();
            break;
        case SDLK_2:
            //rumbleLow(2);
            hio();
            break;
        case SDLK_3:
            //rumbleLow(3, 150);
            bounce();
            break;
        case SDLK_4:
            rumbleLow(4, 1500);
            break;
        case SDLK_5:
            rumbleLow(5);
            break;
        case SDLK_6:
            rumbleHigh(1, 100);
            break;
        case SDLK_7:
            rumbleHigh(2, 100);
            break;
        case SDLK_8:
            rumbleHigh(3, 1500);
            break;
        case SDLK_9:
            rumbleHigh(4, 150);
            break;
        case SDLK_0:
            rumbleHigh(5);
            break;
        /*case SDLK_P:
            spawnActive = !spawnActive;
            break;*/
        }
    }

    m_scene.getSystem<cro::UISystem>()->handleEvent(evt);

    m_scene.forwardEvent(evt);
    return true;
}

void MenuState::handleMessage(const cro::Message& msg)
{
    m_scene.forwardMessage(msg);
}

bool MenuState::simulate(float dt)
{
    //TODO this needs the speaker output samples which are fed in here
    //to negate the echo caused by the mic picking up the speaker output.
    //HOWEVER I have no idea how to get this from libSDL AND I have no
    //idea how I would calculate the latency if I could.
    //Looks like SDL3 can do this - another reason to migrate?
    //odin_pipeline_update_apm_playback();

    static constexpr std::uint32_t FRAME_COUNT = 2048;
    if (odin)
    {
        static std::array<std::uint8_t, FRAME_COUNT * sizeof(float)> encodeBuffer = {};
        m_recorderDebug.captureAvailable = SDL_GetAudioStreamAvailable(odin->inputStream);
        if (m_recorderDebug.captureAvailable >= encodeBuffer.size()
            /*&& cro::Mouse::isButtonPressed(cro::Mouse::Button::Right)*/) //crude but proves a point. probably wants a slight delay after releasing the button
        {
            SDL_GetAudioStreamData(odin->inputStream, encodeBuffer.data(), static_cast<std::int32_t>(encodeBuffer.size()));

            const auto res = odin_encoder_push(odin->encoder, (float*)encodeBuffer.data(), m_recorderDebug.captureAvailable / sizeof(float));
            if (res != ODIN_ERROR_SUCCESS)
            {
                LogI << "Encode error: " << res << std::endl;
            }
        }
    }

    static constexpr std::uint32_t PACKET_SIZE = 2048;
    static std::array<std::uint8_t, PACKET_SIZE> packetBuffer = {};
    //though this returns the size encoded it must be initialised to the size of the buffer for encoding to take place!
    m_recorderDebug.encodedPacketSize = PACKET_SIZE;
    if (odin)
    {
        std::vector<std::vector<std::uint8_t>> pretendPacketQueue; //emulates the incoming network data

        while (odin_encoder_pop(odin->encoder, packetBuffer.data(), &m_recorderDebug.encodedPacketSize) == ODIN_ERROR_SUCCESS)
        {
            //note for future: we want a decoder per *peer* and need to check the source of the packet
            //before we can know to which decoder this should be pushed.
            //odin_decoder_push(odin->decoder, packetBuffer.data(), m_recorderDebug.encodedPacketSize);

            auto& v = pretendPacketQueue.emplace_back();
            v.resize(m_recorderDebug.encodedPacketSize);
            std::memcpy(v.data(), packetBuffer.data(), v.size());
        }


        for (const auto& packet : pretendPacketQueue)
        {
            //TODO in a proper network scenario we need to check the packet's peer
            //and then use a decoder *specifically* for that peer.
            odin_decoder_push(odin->decoder, packet.data(), packet.size());

            static std::array<float, FRAME_COUNT> decodeBuffer = {};
            bool isSilent = false;
            m_recorderDebug.decoderErrorID = odin_decoder_pop(odin->decoder, decodeBuffer.data(), FRAME_COUNT, &isSilent);

            if (m_recorderDebug.decoderErrorID == ODIN_ERROR_SUCCESS)
            {
                //SDL_QueueAudio(odin->playbackDevice, decodeBuffer.data(), decodeBuffer.size() * sizeof(float));
                SDL_PutAudioStreamData(odin->outputStream, decodeBuffer.data(), decodeBuffer.size() * sizeof(float));
            }
        }
        pretendPacketQueue.clear();
    }


    static float accum = 0.f;
    accum += dt;
    glUseProgram(cloudID);
    glUniform1f(cloudUniform, accum);

    m_video.update(dt);
    m_scene.simulate(dt);

    return true;
}

void MenuState::render()
{
    //draw any renderable systems
    m_scene.render();
    m_simpleQuad.draw();
    m_simpleText.draw();

    if (m_quantizeOutput.available())
    {
        m_quantizeOutput.clear();
        m_quantizeQuad.draw();
        m_quantizeOutput.display();
    }

    if (m_moonOutput.available())
    {
        m_moonOutput.clear();
        m_moonQuad.draw();
        m_moonOutput.display();
    }
}

//private
void MenuState::addSystems()
{
    auto& mb = getContext().appInstance.getMessageBus();
    m_scene.addSystem<cro::CallbackSystem>(mb);
    m_scene.addSystem<cro::TextSystem>(mb);
    m_scene.addSystem<cro::SpriteSystem2D>(mb);
    m_scene.addSystem<cro::SpriteAnimator>(mb);
    m_scene.addSystem<cro::UISystem>(mb);
    m_scene.addSystem<cro::CameraSystem>(mb);
    m_scene.addSystem<cro::RenderSystem2D>(mb);
}

void MenuState::loadAssets()
{
    m_resources.fonts.load(0, "assets/fonts/VeraMono.ttf");
    const auto& font = m_resources.fonts.get(0);

    if (m_quantizeShader.loadFromString(cro::SimpleDrawable::getDefaultVertexShader(), QuantizeFrag, "#define TEXTURED\n"))
    {
        quantizeUniform.shaderID = m_quantizeShader.getGLHandle();
        quantizeUniform.levels = m_quantizeShader.getUniformID("u_levels");
    }

    if (m_moonShader.loadFromString(cro::SimpleDrawable::getDefaultVertexShader(), MoonFrag, "#define TEXTURED\n"))
    {
        moonUniform.shaderID = m_moonShader.getGLHandle();
        moonUniform.levels = m_moonShader.getUniformID("u_lightDir");
        moonUniform.rotation = m_moonShader.getUniformID("u_rotation");

        if (m_moonInput.loadFromFile("assets/golf/images/skybox/moon.png"))
        {
            m_moonQuad.setTexture(m_moonInput);
            m_moonQuad.setShader(m_moonShader);
            m_moonOutput.create(m_moonInput.getSize().x, m_moonInput.getSize().y, false);
        }
    }


    m_resources.shaders.loadFromString(10000, cro::SimpleQuad::getDefaultVertexShader(), CloudFrag);
    auto& shader = m_resources.shaders.get(10000);
    cloudID = shader.getGLHandle();
    cloudUniform = shader.getUniformID("u_time");

    auto& tex = m_resources.textures.get("assets/images/cloud_mask.png");
    tex.setRepeated(true);
    m_simpleQuad.setTexture(tex);
    m_simpleQuad.setBlendMode(cro::Material::BlendMode::Additive);
    m_simpleQuad.setShader(shader);
    m_simpleQuad.setPosition({ 0.f, 60.f });

    //m_simpleText.setFont(font);
    //m_simpleText.setString("Simple Text");
}

void MenuState::createScene()
{
    //background
    auto entity = m_scene.createEntity();
    entity.addComponent<cro::Transform>().setPosition(glm::vec3(0.f, 0.f, -1.f));
    entity.addComponent<cro::Drawable2D>().getVertexData() = 
    {
        cro::Vertex2D(glm::vec2(0.f, ViewSize.y), cro::Colour::CornflowerBlue),
        cro::Vertex2D(glm::vec2(0.f), cro::Colour::CornflowerBlue),
        cro::Vertex2D(glm::vec2(ViewSize), cro::Colour::CornflowerBlue),
        cro::Vertex2D(glm::vec2(ViewSize.x, 0.f), cro::Colour::CornflowerBlue)
    };
    entity.getComponent<cro::Drawable2D>().updateLocalBounds();
 

    const auto& font = m_resources.fonts.get(0);

    //menu
    entity = m_scene.createEntity();
    entity.addComponent<cro::Transform>().setPosition(glm::vec2(200.f, 960.f));
    entity.addComponent<cro::Drawable2D>();
    entity.addComponent<cro::Text>(font).setString("Scratchpad");
    entity.getComponent<cro::Text>().setCharacterSize(80);
    entity.getComponent<cro::Text>().setFillColour(cro::Colour::Plum);
    entity.getComponent<cro::Text>().setFillColour(cro::Colour::Green, 4);
    entity.getComponent<cro::Text>().setFillColour(cro::Colour::Yellow, 6);
    entity.getComponent<cro::Text>().setOutlineColour(cro::Colour::Teal);
    entity.getComponent<cro::Text>().setOutlineThickness(1.5f);

    struct CBData final
    {
        float currTime = 0.f;
        std::uint32_t idx = 1;
    };
    entity.addComponent<cro::Callback>().active = true;
    entity.getComponent<cro::Callback>().setUserData<CBData>();
    entity.getComponent<cro::Callback>().function =
        [](cro::Entity e, float dt)
        {
            auto& [currTime, idx] = e.getComponent<cro::Callback>().getUserData<CBData>();
            static constexpr float ChangeTime = 0.5f;
            currTime += dt;
            if (currTime > ChangeTime)
            {
                currTime -= ChangeTime;

                const auto charCount = e.getComponent<cro::Text>().getString().size();
                idx = ((idx + 1) % charCount);

                e.getComponent<cro::Text>().setString("Scratchpad");
                e.getComponent<cro::Text>().setFillColour(cro::Colour::Green, 1 + idx);
            }
        };

    auto* uiSystem = m_scene.getSystem<cro::UISystem>();
    auto selected = uiSystem->addCallback([](cro::Entity e)
        {
            e.getComponent<cro::Text>().setOutlineColour(cro::Colour::Red);
        });
    auto unselected = uiSystem->addCallback([](cro::Entity e)
        {
            e.getComponent<cro::Text>().setOutlineColour(cro::Colour::Teal);
        });

    
    auto createButton = [&](const std::string label, glm::vec2 position)
    {
        auto e = m_scene.createEntity();
        e.addComponent<cro::Transform>().setPosition(position);
        e.addComponent<cro::Drawable2D>();
        e.addComponent<cro::Text>(font).setString(label);
        e.getComponent<cro::Text>().setFillColour(cro::Colour::Plum);
        e.getComponent<cro::Text>().setOutlineColour(cro::Colour::Teal);
        e.getComponent<cro::Text>().setOutlineThickness(1.f);
        e.addComponent<cro::UIInput>().area = cro::Text::getLocalBounds(e);
        e.getComponent<cro::UIInput>().callbacks[cro::UIInput::Selected] = selected;
        e.getComponent<cro::UIInput>().callbacks[cro::UIInput::Unselected] = unselected;

        return e;
    };

    //batcat button
    glm::vec2 textPos(200.f, 800.f);
    entity = createButton("Batcat", textPos);
    entity.getComponent<cro::UIInput>().callbacks[cro::UIInput::ButtonUp] =
        uiSystem->addCallback([&](cro::Entity e, const cro::ButtonEvent& evt)
            {
                if (activated(evt))
                {
                    requestStackClear();
                    requestStackPush(States::ScratchPad::BatCat);
                }
            });

    //mesh collision button
    textPos.y -= MenuSpacing;
    entity = createButton("Mesh Collision", textPos);    
    entity.getComponent<cro::UIInput>().callbacks[cro::UIInput::ButtonUp] =
        uiSystem->addCallback([&](cro::Entity e, const cro::ButtonEvent& evt)
            {
                if (activated(evt))
                {
                    requestStackClear();
                    requestStackPush(States::ScratchPad::MeshCollision);
                }
            });

    //BSP button
    textPos.y -= MenuSpacing;
    entity = createButton("BSP", textPos);
    entity.getComponent<cro::UIInput>().callbacks[cro::UIInput::ButtonUp] =
        uiSystem->addCallback([&](cro::Entity e, const cro::ButtonEvent& evt)
            {
                if (activated(evt))
                {
                    requestStackClear();
                    requestStackPush(States::ScratchPad::BSP);
                }
            });

    //arc button
    textPos.y -= MenuSpacing;
    entity = createButton("Arc", textPos);
    entity.getComponent<cro::UIInput>().callbacks[cro::UIInput::ButtonUp] =
        uiSystem->addCallback([&](cro::Entity e, const cro::ButtonEvent& evt)
            {
                if (activated(evt))
                {
                    requestStackClear();
                    requestStackPush(States::ScratchPad::Arc);
                }
            });

    //billiards button
    textPos.y -= MenuSpacing;
    entity = createButton("Billiards", textPos);
    entity.getComponent<cro::UIInput>().callbacks[cro::UIInput::ButtonUp] =
        uiSystem->addCallback([&](cro::Entity e, const cro::ButtonEvent& evt)
            {
                if (activated(evt))
                {
                    requestStackClear();
                    requestStackPush(States::ScratchPad::Billiards);
                }
            });


    //VATSs button
    textPos.y -= MenuSpacing;
    entity = createButton("Vertex Animation Textures", textPos);
    entity.getComponent<cro::UIInput>().callbacks[cro::UIInput::ButtonUp] =
        uiSystem->addCallback([&](cro::Entity e, const cro::ButtonEvent& evt)
            {
                if (activated(evt))
                {
                    requestStackClear();
                    requestStackPush(States::ScratchPad::VATs);
                }
            });

    //bush button
    textPos.y -= MenuSpacing;
    entity = createButton("Booshes", textPos);
    entity.getComponent<cro::UIInput>().callbacks[cro::UIInput::ButtonUp] =
        uiSystem->addCallback([&](cro::Entity e, const cro::ButtonEvent& evt)
            {
                if (activated(evt))
                {
                    requestStackClear();
                    requestStackPush(States::ScratchPad::Bush);
                }
            });

    //retro button
    textPos.y -= MenuSpacing;
    entity = createButton("Retro Shading", textPos);
    entity.getComponent<cro::UIInput>().callbacks[cro::UIInput::ButtonUp] =
        uiSystem->addCallback([&](cro::Entity e, const cro::ButtonEvent& evt)
            {
                if (activated(evt))
                {
                    requestStackClear();
                    requestStackPush(States::ScratchPad::Retro);
                }
            });

    //frustum button
    textPos.y -= MenuSpacing;
    entity = createButton("Frustum Visualisation", textPos);
    entity.getComponent<cro::UIInput>().callbacks[cro::UIInput::ButtonUp] =
        uiSystem->addCallback([&](cro::Entity e, const cro::ButtonEvent& evt)
            {
                if (activated(evt))
                {
                    requestStackClear();
                    requestStackPush(States::ScratchPad::Frustum);
                }
            });

    //frustum button
    textPos.y -= MenuSpacing;
    entity = createButton("Rolling Balls", textPos);
    entity.getComponent<cro::UIInput>().callbacks[cro::UIInput::ButtonUp] =
        uiSystem->addCallback([&](cro::Entity e, const cro::ButtonEvent& evt)
            {
                if (activated(evt))
                {
                    requestStackClear();
                    requestStackPush(States::ScratchPad::Rolling);
                }
            });

    //swing test button
    textPos.y -= MenuSpacing;
    entity = createButton("Swingput", textPos);
    entity.getComponent<cro::UIInput>().callbacks[cro::UIInput::ButtonUp] =
        uiSystem->addCallback([&](cro::Entity e, const cro::ButtonEvent& evt)
            {
                if (activated(evt))
                {
                    requestStackClear();
                    requestStackPush(States::ScratchPad::Swing);
                }
            });

    //animation blending
    textPos.y -= MenuSpacing;
    entity = createButton("Anim Blending", textPos);
    entity.getComponent<cro::UIInput>().callbacks[cro::UIInput::ButtonUp] =
        uiSystem->addCallback([&](cro::Entity e, const cro::ButtonEvent& evt)
            {
                if (activated(evt))
                {
                    requestStackClear();
                    requestStackPush(States::ScratchPad::AnimBlend);
                }
            });

    //SSAO
    textPos.y -= MenuSpacing;
    entity = createButton("SSAO", textPos);
    entity.getComponent<cro::UIInput>().callbacks[cro::UIInput::ButtonUp] =
        uiSystem->addCallback([&](cro::Entity e, const cro::ButtonEvent& evt)
            {
                if (activated(evt))
                {
                    requestStackClear();
                    requestStackPush(States::ScratchPad::SSAO);
                }
            });

    //Log rolling
    textPos.y -= MenuSpacing;
    entity = createButton("Log Roll", textPos);
    entity.getComponent<cro::UIInput>().callbacks[cro::UIInput::ButtonUp] =
        uiSystem->addCallback([&](cro::Entity e, const cro::ButtonEvent& evt)
            {
                if (activated(evt))
                {
                    requestStackClear();
                    requestStackPush(States::ScratchPad::Log);
                }
            });

    //load plugin
    textPos.y -= MenuSpacing;
    entity = createButton("Load Plugin", textPos);
    entity.getComponent<cro::UIInput>().callbacks[cro::UIInput::ButtonUp] =
        uiSystem->addCallback([&](cro::Entity e, const cro::ButtonEvent& evt)
            {
                if (activated(evt))
                {
                    //TODO directory browsing crashes xfce
                    //TODO font doesn't load without trailing /

                    //requestStackClear();
                    //auto path = cro::FileSystem::openFolderDialogue();
                    //if (!path.empty())
                    {
                        //m_gameInstance.loadPlugin("plugin/");
                    }
                    cro::FileSystem::showMessageBox("Fix Me", "Fix Me", cro::FileSystem::OK);
                }
            });

    //quit button
    textPos.y -= MenuSpacing * 2.f;
    entity = createButton("Quit", textPos);
    entity.getComponent<cro::UIInput>().callbacks[cro::UIInput::ButtonUp] =
        uiSystem->addCallback([](cro::Entity e, const cro::ButtonEvent& evt)
            {
                if (activated(evt))
                {
                    cro::App::quit();
                }
            });


    //test custom shader assignment
//    cro::SpriteSheet sheet;
//    sheet.loadFromFile("assets/golf/sprites/rockit.spt", m_resources.textures);
//
//    entity = m_scene.createEntity();
//    entity.addComponent<cro::Transform>().setPosition({ 600.f, 400.f });
//    entity.addComponent<cro::Drawable2D>();
//    entity.addComponent<cro::Sprite>() = sheet.getSprite("rockit");
//    entity.addComponent<cro::SpriteAnimation>().play(0);
//
//    const std::string f = 
//        R"(
//OUTPUT
//uniform sampler2D u_texture;
//VARYING_IN vec2 v_texCoord;
//VARYING_IN vec4 v_colour;
//
//void main()
//{
//FRAG_OUT = TEXTURE(u_texture, v_texCoord) * v_colour + vec4(1.0, 0.0, 0.0, 0.0);
//})";
//
//    m_resources.shaders.loadFromString(0, cro::RenderSystem2D::getDefaultVertexShader(), f, "#define TEXTURED\n");
//    entity.getComponent<cro::Drawable2D>().setShader(&m_resources.shaders.get(0));

    m_simpleText.setFont(font);
    m_simpleText.setString("SimpleText");
    m_simpleText.setPosition({ 20.f, 20.f });

    entity = m_scene.createEntity();
    entity.addComponent<cro::Callback>().active = true;
    entity.getComponent<cro::Callback>().setUserData<float>(0.f);
    entity.getComponent<cro::Callback>().function =
        [&](cro::Entity e, float dt) mutable
        {
            static std::uint32_t charSize = 10;
            auto& ct = e.getComponent<cro::Callback>().getUserData<float>();
            ct += dt;
            if (ct > 2.f)
            {
                ct -= 2.f;
                charSize = charSize == 10 ? 26 : 10;
                m_simpleText.setCharacterSize(charSize);
            }
        };



    //camera
    auto updateCam = [&](cro::Camera& cam)
    {
        static constexpr float viewRatio = ViewSize.x / ViewSize.y;

        cam.setOrthographic(0.f, ViewSize.x, 0.f, ViewSize.y, -0.1f, 2.f);

        glm::vec2 size(cro::App::getWindow().getSize());
        auto sizeRatio = size.x / size.y;

        if (sizeRatio > viewRatio)
        {
            cam.viewport.width = viewRatio / sizeRatio;
            cam.viewport.left = (1.f - cam.viewport.width) / 2.f;

            cam.viewport.height = 1.f;
            cam.viewport.bottom = 0.f;
        }
        else
        {
            cam.viewport.width = 1.f;
            cam.viewport.left = 0.f;

            cam.viewport.height = sizeRatio / viewRatio;
            cam.viewport.bottom = (1.f - cam.viewport.height) / 2.f;
        }
    };

    //spawns random stuff to test Drawable2D (re)allocation of vertex data
    /*const auto spawnRandom =
        [&, sheet]()
        {
            auto e = m_scene.createEntity();
            e.addComponent<cro::Transform>().setPosition(ViewSize / 2.f);
            e.addComponent<cro::Callback>().active = true;
            e.getComponent<cro::Callback>().setUserData<glm::vec2>(cro::Util::Random::value(100,200), 0);
            e.getComponent<cro::Callback>().function =
                [&](cro::Entity f, float dt)
                {
                    if (!spawnActive) return;

                    auto& vel = f.getComponent<cro::Callback>().getUserData<glm::vec2>();
                    f.getComponent<cro::Transform>().move(vel * dt);
                    vel.y -= 900.f * dt;

                    if (f.getComponent<cro::Transform>().getPosition().y < 0)
                    {
                        f.getComponent<cro::Callback>().active = false;
                        m_scene.destroyEntity(f);
                    }
                };

            e.addComponent<cro::Drawable2D>();

            if (cro::Util::Random::value(0, 1) == 0)
            {
                const auto& font = m_resources.fonts.get(0);
                e.addComponent<cro::Text>(font).setString("CLEFT");
            }
            else
            {
                e.addComponent<cro::Sprite>() = sheet.getSprite("rockit");
            }
        };

    entity = m_scene.createEntity();
    entity.addComponent<cro::Callback>().active = true;
    entity.getComponent<cro::Callback>().setUserData<float>(4.f);
    entity.getComponent<cro::Callback>().function =
        [spawnRandom](cro::Entity e, float dt)
        {
            if (!spawnActive) return;

            auto& ct = e.getComponent<cro::Callback>().getUserData<float>();
            ct -= dt;

            if (ct < 0)
            {
                ct += cro::Util::Random::value(0.25f, 0.5f);
                spawnRandom();
            }
        };*/


    auto& cam = m_scene.getActiveCamera().getComponent<cro::Camera>();
    cam.resizeCallback = updateCam;
    updateCam(cam);
}

void MenuState::createUI()
{
    //auto entity = m_scene.createEntity();
    //entity.addComponent<cro::Callback>().active = true;
    //entity.getComponent<cro::Callback>().setUserData<float>(0.f);
    //entity.getComponent<cro::Callback>().function =
    //    [this](cro::Entity e, float dt)
    //    {
    //        static float direction = 1.f;
    //        static constexpr float MaxVal = 1.f;

    //        auto& p = e.getComponent<cro::Callback>().getUserData<float>();
    //        p = std::min(p + (dt */* 0.75f **/ direction), MaxVal);

    //        if (p == MaxVal
    //            || p == 0)
    //        {
    //            direction *= -1.f;
    //        }

    //        static constexpr std::size_t MaxSamples = 240;
    //        m_linearPower.push_back(p);

    //        static constexpr float MinPower = 0.01f;
    //        static constexpr float MaxPower = 0.99f;

    //        m_curvedPower.push_back(MinPower + (MaxPower * cro::Util::Easing::easeInSine(std::min(p, 1.f))));
    //    };

//    cro::Texture t;
//    cro::RenderTexture rt;
//
//    constexpr glm::vec2 size = glm::vec2(174.f, 108.f);
//    cro::SimpleVertexArray q;
//    q.setPrimitiveType(GL_TRIANGLE_STRIP);
//    q.setVertexData({
//        cro::Vertex2D(glm::vec2(0.f, size.y), glm::vec2(0.f, 1.f)),
//        cro::Vertex2D(glm::vec2(0.f), glm::vec2(0.f)),
//        cro::Vertex2D(size, glm::vec2(1.f)),
//        cro::Vertex2D(glm::vec2(size.x, 0.f), glm::vec2(1.f, 0.f)),
//        });
//    q.setOrigin(size / 2.f);
//
//    const std::string f = 
//R"(
//OUTPUT
//
//uniform sampler2D u_texture;
//
//VARYING_IN vec2 v_texCoord;
//VARYING_IN vec4 v_colour;
//
//void main()
//{
//FRAG_OUT = TEXTURE(u_texture, v_texCoord) * v_colour;
//FRAG_OUT.a *= smoothstep(0.0, 0.5, v_texCoord.y) * 0.45;
//
//})";
//
//    cro::Shader s;
//    s.loadFromString(cro::SimpleDrawable::getDefaultVertexShader(), f);
//    q.setShader(s);
//    q.setBlendMode(cro::Material::BlendMode::None);
//
//    rt.create(174, 108, false);
//    //const float scale = 108.f / 240.f;
//
//    const auto& files = cro::FileSystem::listFiles("assets/flags");
//    for (const auto& file : files)
//    {
//        t.loadFromFile("assets/flags/" + file);
//        t.setSmooth(true);
//        q.setTexture(t);
//        //q.setOrigin(glm::vec2(t.getSize()) / 2.f);
//        q.setPosition({ 54.f, 70.f });
//        q.setRotation(8.5f);
//        //q.setScale({ scale, scale });
//
//        rt.clear(cro::Colour::Transparent);
//        q.draw();
//        rt.display();
//
//        rt.getTexture().saveToFile("assets/flags/output/" + file);
//    }


    m_fileBrowser.SetTitle("File Browser");
    m_fileBrowser.SetWindowSize(640, 480);

    registerWindow([&]()
        {
            m_fileBrowser.Display();

            if (ImGui::BeginMainMenuBar())
            {
                if (ImGui::BeginMenu("Utility"))
                {
                    if (ImGui::MenuItem("Video Player"))
                    {
                        showVideoPlayer = true;
                    }

                    if (ImGui::MenuItem("Music Player"))
                    {
                        showMusicPlayer = true;
                    }

                    if (ImGui::MenuItem("Generate Boilerplate"))
                    {
                        showBoilerplate = true;
                    }

                    if (ImGui::MenuItem("Convert File To Byte Array"))
                    {
                        m_fileBrowser.Open();
                    }

                    if (ImGui::MenuItem("CSV To map"))
                    {
                        CSVToMap();
                    }

                    if (ImGui::MenuItem("Image Quantizer"))
                    {
                        showQuantizer = !showQuantizer;
                    }

                    if (ImGui::MenuItem("Moon Phase"))
                    {
                        showMoonPhase = !showMoonPhase;
                    }

                    /*if (ImGui::MenuItem("AER Caluclator"))
                    {
                        m_aer.setVisible(!m_aer.getVisible());
                    }*/

                    if (ImGui::MenuItem("Cubmap Converter"))
                    {
                        showCubemap = !showCubemap;
                    }

                    ImGui::EndMenu();
                }

                ImGui::EndMainMenuBar();
            }

            if (showVideoPlayer)
            {
                if (ImGui::Begin("MPG1 Playback", &showVideoPlayer))
                {
                    static std::string label("No file open");
                    ImGui::Text("%s", label.c_str());
                    ImGui::SameLine();
                    if (ImGui::Button("Open video"))
                    {
                        const auto path = cro::FileSystem::openFileDialogue("", "mpg");
                        if (!path.empty())
                        {
                            if (!m_video.loadFromFile(path.string()))
                            {
                                cro::FileSystem::showMessageBox("Error", "Could not open file");
                                label = "No file open";
                            }
                            else
                            {
                                label = cro::FileSystem::getFileName(path).string();
                            }
                        }
                    }

                    ImGui::Image(m_video.getTexture(), { 352.f, 288.f }, { 0.f, 1.f }, { 1.f, 0.f });

                    if (ImGui::Button("Play"))
                    {
                        m_video.play();
                    }
                    ImGui::SameLine();
                    if (ImGui::Button("Pause"))
                    {
                        m_video.pause();
                    }
                    ImGui::SameLine();
                    if (ImGui::Button("Stop"))
                    {
                        m_video.stop();
                    }
                    ImGui::SameLine();
                    auto looped = m_video.getLooped();
                    if (ImGui::Checkbox("Loop", &looped))
                    {
                        m_video.setLooped(looped);
                    }

                    ImGui::Text("%3.3f / %3.3f", m_video.getPosition(), m_video.getDuration());

                    ImGui::SameLine();
                    if (ImGui::Button("Jump"))
                    {
                        m_video.seek(100.f);
                    }
                }
                ImGui::End();
            }

            if (showMusicPlayer)
            {
                if (ImGui::Begin("Music Player", &showMusicPlayer))
                {
                    if (ImGui::Button("Open##music"))
                    {
                        const auto path = cro::FileSystem::openFileDialogue("", "wav,ogg,mp3");
                        if (!path.empty())
                        {
                            if (!m_music.loadFromFile(path.string()))
                            {
                                cro::FileSystem::showMessageBox("Error", "Failed to open music file");
                            }
                            else
                            {
                                m_musicName = cro::FileSystem::getFileName(path).string();
                            }
                        }
                    }

                    ImGui::SameLine();

                    if (m_music.getStatus() == cro::SoundStream::Status::Playing)
                    {
                        if (ImGui::Button("Pause##music"))
                        {
                            m_music.pause();
                        }
                    }
                    else
                    {
                        if (ImGui::Button("Play##music"))
                        {
                            m_music.play();
                        }
                    }
                    ImGui::SameLine();

                    if (ImGui::Button("Stop##music"))
                    {
                        m_music.stop();
                    }
                    ImGui::SameLine();
                    bool loop = m_music.isLooped();
                    if (ImGui::Checkbox("Loop##music", &loop))
                    {
                        m_music.setLooped(loop);
                    }

                    ImGui::SameLine();
                    ImGui::Text("%s", m_musicName.c_str());

                    float ts = m_music.getPlayingPosition().asSeconds();
                    float l = m_music.getDuration().asSeconds();
                    ImGui::Text("Position %3.2f/%3.2f", ts, l);

                    ImGui::ProgressBar(ts / l);

                    float vol = m_music.getVolume();
                    if (ImGui::SliderFloat("Vol", &vol, 0.f, 1.f))
                    {
                        vol = std::clamp(vol, 0.f, 1.f);
                        m_music.setVolume(vol);
                    }
                }
                ImGui::End();
            }

            if (showBoilerplate)
            {
                if (ImGui::Begin("Create Boilerplate", &showBoilerplate))
                {
                    static std::string textBuffer;
                    ImGui::InputText("Name:", &textBuffer);
                    ImGui::SameLine();

                    if (ImGui::Button("Create"))
                    {
                        if (!textBuffer.empty())
                        {
                            if (!createStub(textBuffer))
                            {
                                cro::FileSystem::showMessageBox("Error", "Stub not created (already exists?)");
                            }
                            else
                            {
                                std::stringstream ss;
                                ss << "Created stub files for " << textBuffer << "State in src/" << textBuffer << "\n\n";
                                ss << "Add the files to the project, register the state in MyApp\n";
                                ss << "and add " << textBuffer << " to the StateIDs enum\n";

                                cro::FileSystem::showMessageBox("Success", ss.str());
                            }
                        }

                        textBuffer.clear();
                    }
                }
                ImGui::End();
            }

            if (showQuantizer)
            {
                imageQuantizer();
            }

            if (showMoonPhase)
            {
                moonPhase();
            }

            if (showCubemap)
            {
                cubemapWindow();
            }

            if (m_fileBrowser.HasSelected())
            {
                const auto inpath = m_fileBrowser.GetSelected().string();
                m_fileBrowser.ClearSelected();

                //TODO figure out how this is done with imgui
                auto outpath = cro::FileSystem::saveFileDialogue("", "hpp");

                if (!outpath.empty())
                {
                    fileToByteArray(inpath, outpath.string());
                }
            }
        });
}

bool MenuState::createStub(const std::string& name) const
{
    auto className = cro::Util::String::toLower(name);

    std::array badChar =
    {
        ' ', '\t', '\\', '/', ';',
        '\r', '\n'
    };

    for (auto c : badChar)
    {
        std::replace(className.begin(), className.end(), c, '_');
    }
    
    std::string path = "src/" + className;
    if (cro::FileSystem::directoryExists(path))
    {
        LogE << name << ": path already exists" << std::endl;
        return false;
    }

    if (!cro::FileSystem::createDirectory(path))
    {
        LogE << "Failed creating " << path << std::endl;
        return false;
    }

    auto frontStr = cro::Util::String::toUpper(className.substr(0, 1));
    className[0] = frontStr[0];

    std::ofstream cmakeFile(path + "/CMakeLists.txt");
    if (cmakeFile.is_open() && cmakeFile.good())
    {
        cmakeFile << "set(" << cro::Util::String::toUpper(className) << "_SRC\n";
        cmakeFile << "  ${PROJECT_DIR}/" << cro::Util::String::toLower(className) << "/" << className << "State.cpp)";

        cmakeFile.close();
    }

    auto headerPath = path + "/" + className + "State.hpp";
    std::ofstream headerFile(headerPath);
    if (headerFile.is_open() && headerFile.good())
    {
        headerFile << "//Auto-generated header file for Scratchpad Stub " << cro::SysTime::dateString() << ", " << cro::SysTime::timeString() << "\n\n";
        headerFile << "#pragma once\n\n";
        headerFile << "#include \"../StateIDs.hpp\"\n\n";
        headerFile << "#include <crogine/core/State.hpp>\n#include <crogine/ecs/Scene.hpp>\n#include <crogine/gui/GuiClient.hpp>\n#include <crogine/graphics/ModelDefinition.hpp>\n\n";

        headerFile << "class " << className << "State final : public cro::State, public cro::GuiClient\n{\n";
        headerFile << "public:\n    " << className << "State(cro::StateStack&, cro::State::Context);\n\n";
        headerFile << "    cro::StateID getStateID() const override { return States::ScratchPad::" << name << "; }\n\n";
        headerFile << "    bool handleEvent(const cro::Event&) override;\n";
        headerFile << "    void handleMessage(const cro::Message&) override;\n";
        headerFile << "    bool simulate(float) override;\n";
        headerFile << "    void preRender() override;\n\n";
        headerFile << "    void render() override;\n\n";

        headerFile << "private:\n\n";
        headerFile << "    cro::Scene m_gameScene;\n";
        headerFile << "    cro::Scene m_uiScene;\n";
        headerFile << "    cro::ResourceCollection m_resources;\n\n";
        headerFile << "    void addSystems();\n";
        headerFile << "    void loadAssets();\n";
        headerFile << "    void createScene();\n";
        headerFile << "    void createUI();\n\n";

        headerFile << "};";
        headerFile.close();
    }
    else
    {
        LogE << "Failed creating " << headerPath << std::endl;
        return false;
    }

    auto cppPath = path + "/" + className + "State.cpp";
    std::ofstream cppFile(cppPath);
    if (cppFile.is_open() && cppFile.good())
    {
        cppFile << "//Auto-generated source file for Scratchpad Stub " << cro::SysTime::dateString() << ", " << cro::SysTime::timeString() << "\n\n";

        cppFile << "#include \"" << className << "State.hpp\"\n";

        cppFile << R"(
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

)";

        cppFile << className << "State::" << className << "State(cro::StateStack& stack, cro::State::Context context)";
        cppFile << R"(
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
}

//public
)";

        cppFile << "bool " << className << "State::handleEvent(const cro::Event& evt)";
        cppFile << R"(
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
        }
    }

    m_gameScene.forwardEvent(evt);
    m_uiScene.forwardEvent(evt);
    return true;
}

)";
        cppFile << "void " << className << "State::handleMessage(const cro::Message& msg)";
        cppFile << R"(
{
    m_gameScene.forwardMessage(msg);
    m_uiScene.forwardMessage(msg);
}

)";

        cppFile << "bool " << className << "State::simulate(float dt)";
        cppFile << R"(
{
    m_gameScene.simulate(dt);
    m_uiScene.simulate(dt);
    return true;
}

)";

        cppFile << "void " << className << "State::preRender()";
        cppFile << R"(
{
    m_gameScene.preRender();
}

)";

        cppFile << "void " << className << "State::render()";
        cppFile << R"(
{
    m_gameScene.render();
    m_uiScene.render();
}

//private
)";

        cppFile << "void " << className << "State::addSystems()";
        cppFile << R"(
{
    auto& mb = getContext().appInstance.getMessageBus();
    m_gameScene.addSystem<cro::CallbackSystem>(mb);
    m_gameScene.addSystem<cro::CameraSystem>(mb);
    m_gameScene.addSystem<cro::ModelRenderer>(mb);

    m_uiScene.addSystem<cro::SpriteSystem2D>(mb);
    m_uiScene.addSystem<cro::CameraSystem>(mb);
    m_uiScene.addSystem<cro::RenderSystem2D>(mb);
}

)";

        cppFile << "void " << className << "State::loadAssets()\n{\n}\n\n";
        cppFile << "void " << className << "State::createScene()";
        cppFile << R"(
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

)";

        cppFile << "void " << className << "State::createUI()";
        cppFile << R"(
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
})";

        cppFile.close();
    }
    else
    {
        LogE << "Failed creating " << cppPath << std::endl;
        return false;
    }


    return true;
}

void MenuState::fileToByteArray(const std::string& infile, const std::string& dst) const
{
    //FS_ASSERT;
    cro::IOStream file;
    file.open(infile, "rb");
    if (file)
    {
        std::stringstream ss;
        ss << "static inline constexpr unsigned char FileData[] = {\n";

        std::uint8_t b = 0;
        std::int32_t i = 0;
        while (SDL_ReadIO(file.filePtr(), &b, 1))
        {
            ss << "0x" << std::uppercase << std::setfill('0') << std::setw(2) << std::hex << (int)b << ", ";

            if (i % 32 == 31)
            {
                ss << "\n";
            }
            i++;
        }

        ss << "\n};";

        file.close();

        file.open(dst, "w");
        if (file)
        {
            const auto str = ss.str();
            SDL_WriteIO(file.filePtr(), str.c_str(), str.length());
        }
    }
}

void MenuState::CSVToMap()
{
    std::unordered_map<std::string, glm::vec2> map =
    {
        std::make_pair("buns", glm::vec2(0.f)),
        std::make_pair("flaps", glm::vec2(0.f)),
        std::make_pair("giblets", glm::vec2(0.f)),
        std::make_pair("cake", glm::vec2(0.f)),
        std::make_pair("sofa", glm::vec2(0.f)),
    };

    //created for a specific use case, so not much general use.
    if (const auto path = cro::FileSystem::openFileDialogue("", "csv"); !path.empty())
    {
        rapidcsv::Document doc(path.string());

        //hm this is supposed to auto-remove the quotes according to the docs,
        //but my experience proves otherwise...
        std::vector<std::string> codes = doc.GetColumn<std::string>("Alpha-2 code");
        std::vector<std::string> latStr = doc.GetColumn<std::string>("Latitude (average)");
        std::vector<std::string> lonStr = doc.GetColumn<std::string>("Longitude (average)");

        std::vector<float> lat;
        std::vector<float> lon;


        for (auto i = 0u; i < codes.size(); ++i)
        {
            cro::Util::String::removeChar(codes[i], ' ');
            cro::Util::String::removeChar(latStr[i], '\"');
            cro::Util::String::removeChar(lonStr[i], '\"');

            float t = 0.f;
            try
            {
                t = std::stof(latStr[i]);
            }
            catch (...)
            {
                t = 0.f;
            }
            lat.push_back(t);

            try
            {
                t = std::stof(lonStr[i]);
            }
            catch (...)
            {
                t = 0.f;
            }
            lon.push_back(t);

            //std::cout << codes[i] << ", " << lat[i] << ", " << lon[i] << std::endl;
        }

        LogI << "Parsed " << codes.size() << " rows" << std::endl;
        LogI << "Writing header file..." << std::endl;

        auto outpath = path.string();
        cro::Util::String::replace(outpath, "csv", "hpp");
        std::ofstream outfile(outpath);
        if (outfile.is_open() && outfile.good())
        {
            outfile << "#include <crogine/detail/glm/vec2.hpp>\n";
            outfile << "#include <string>\n";
            outfile << "#include <unordered_map>\n\n";

            outfile << "static inline const std::unordered_map<std::string, glm::vec2> LatLong = \n{\n";

            for (auto i = 0u; i < codes.size(); ++i)
            {
                outfile << "    std::make_pair(" << codes[i] << ", glm::vec2(" << lat[i] << ", " << lon[i] << ")),\n";
            }

            outfile << "};\n\n";
        }

        LogI << "Wrote file successfully" << std::endl;
    }
}

void MenuState::loadConfig()
{
    const auto inpath = cro::App::getPreferencePath() / "scratchpad.cfg";
    cro::ConfigFile cfg;
    if (cfg.loadFromFile(inpath))
    {
        for (const auto& prop : cfg.getProperties())
        {
            const auto& name = prop.getName();
            if (name == "cube_load")
            {
                m_cubemapLoadPath = prop.getValue<std::string>();
            }
            else if (name == "cube_save")
            {
                m_cubemapSavePath = prop.getValue<std::string>();
            }
        }
    }
}

void MenuState::saveConfig()
{
    const auto outpath = cro::App::getPreferencePath() / "scratchpad.cfg";
    cro::ConfigFile cfg;
    cfg.addProperty("cube_load").setValue(m_cubemapLoadPath);
    cfg.addProperty("cube_save").setValue(m_cubemapSavePath);
    cfg.saveToFile(outpath);
}

void MenuState::imageQuantizer()
{
    if (ImGui::Begin("Quantizer", &showQuantizer))
    {
        if (ImGui::Button("Open"))
        {
            const auto path = cro::FileSystem::openFileDialogue("", "png,jpg,bmp");
            if (!path.empty())
            {
                if (m_quantizeInput.loadFromFile(path.string()))
                {
                    m_quantizeQuad.setTexture(m_quantizeInput);
                    m_quantizeQuad.setShader(m_quantizeShader);
                    m_quantizeOutput.create(m_quantizeInput.getSize().x, m_quantizeInput.getSize().y, false);
                }
            }
        }

        if (m_quantizeOutput.available())
        {
            ImGui::SameLine();
            if (ImGui::Button("Save"))
            {
                const auto path = cro::FileSystem::saveFileDialogue("", "png");
                if (!path.empty())
                {
                    m_quantizeOutput.getTexture().saveToFile(path.string());
                }
            }
            
            static std::int32_t levels = 3;
            if (ImGui::SliderInt("Levels", &levels, 1, 10))
            {
                levels = std::clamp(levels, 1, 10);
                glUseProgram(quantizeUniform.shaderID);
                glUniform1i(quantizeUniform.levels, levels);
            }

            const glm::vec2 size(m_quantizeOutput.getSize());
            ImGui::Image(m_quantizeOutput.getTexture(), { size.x, size.y }, { 0.f,1.f }, { 1.f,0.f });

        }
    }
    ImGui::End();
}

void MenuState::cubemapWindow()
{
    if (ImGui::Begin("Convert Cubemap", &showCubemap))
    {
        if (ImGui::Button("Browse"))
        {
            const auto path = cro::FileSystem::openFileDialogue(m_cubemapLoadPath, "png,jpg,bmp");
            if (!path.empty())
            {
                m_cubemapPreview.loadFromFile(path.string());

                m_cubemapLoadPath = path.string();
                saveConfig();
            }
        }

        if (m_cubemapPreview.getGLHandle() != 0)
        {
            static constexpr std::array<cro::FloatRect, 6u> UVs =
            {
                cro::FloatRect(1.f / 4.f,         (1.f / 3.f) * 2.f, (1.f / 4.f) * 2.f, 1.f),               //+Y
                cro::FloatRect(0.f,               (1.f / 3.f),       1.f / 4.f,         (1.f / 3.f) * 2.f), //-X
                cro::FloatRect(1.f / 4.f,         (1.f / 3.f),       (1.f / 4.f) * 2.f, (1.f / 3.f) * 2.f), //+Z
                cro::FloatRect((1.f / 4.f) * 2.f, (1.f / 3.f),       (1.f / 4.f) * 3.f, (1.f / 3.f) * 2.f), //+X
                cro::FloatRect((1.f / 4.f) * 3.f, (1.f / 3.f),       1.f,               (1.f / 3.f) * 2.f), //-Z
                cro::FloatRect(1.f / 4.f,         0.f,               (1.f / 4.f) * 2.f, 1.f / 3.f),         //-Y
            };
            const auto faceSize = m_cubemapPreview.getSize() / glm::uvec2(4u, 3u);

            ImGui::SameLine();
            if (ImGui::Button("Save"))
            {
                const auto path = cro::FileSystem::openFolderDialogue(m_cubemapSavePath);
                if (!path.empty())
                {
                    bool canSave = !cro::FileSystem::fileExists(path / "/cubemap.ccm");
                    if (!canSave)
                    {
                        canSave = cro::FileSystem::showMessageBox("Warning", "Output exists, Overwrite?", cro::FileSystem::YesNo);
                    }

                    if (canSave)
                    {
                        //save images and ccm file
                        const std::array<std::string, 6u> FileNames = 
                        {
                            "py.png",
                            "nx.png",
                            "pz.png",
                            "px.png",
                            "nz.png",
                            "ny.png"
                        };
                        
                        cro::ConfigFile cfg("cubemap");
                        cfg.addProperty("up").setValue("py.png");
                        cfg.addProperty("left").setValue("nx.png");
                        cfg.addProperty("front").setValue("pz.png");
                        cfg.addProperty("right").setValue("px.png");
                        cfg.addProperty("back").setValue("nz.png");
                        cfg.addProperty("down").setValue("ny.png");
                        cfg.saveToFile(path.string() + "/cubemap.ccm");

                        cro::SimpleQuad q;
                        q.setTexture(m_cubemapPreview);

                        const glm::vec2 floatSize(m_cubemapPreview.getSize());

                        cro::RenderTexture rt;
                        rt.create(faceSize.x, faceSize.y, false);
                        for (auto i = 0u; i < FileNames.size(); ++i)
                        {
                            q.setTextureRect(UVs[i] * floatSize);
                            rt.clear();
                            q.draw();
                            rt.display();
                            rt.saveToFile(path.string() + "/" + FileNames[i]);
                        }

                        m_cubemapSavePath = path.string();
                        saveConfig();
                    }
                }
            }
            ImGui::Text("Input Size %u, %u", faceSize.x, faceSize.y);

            //TODO option to set output size?

            //display preview
            std::int32_t i = 0;
            for (const auto& uv : UVs)
            {
                //TODO this is wrong because the flipping of sub-rects goes
                //the wrong direction vertically, but I cbf to figure it out *again*
                ImGui::Image(m_cubemapPreview, { 128.f, 128.f }, { uv.left, 1.f - uv.bottom }, { uv.width, 1.f - uv.height });
                if ((++i % 3) != 0)
                {
                    ImGui::SameLine();
                }
            }

        }
    }
    ImGui::End();
}

void MenuState::moonPhase()
{
    if (ImGui::Begin("Moon Phase", &showMoonPhase))
    {
        static float latitude = 0.f; //degrees, positive is north

        if (ImGui::SliderFloat("Latitude", &latitude, -90.f, 90.f))
        {
            latitude = std::clamp(latitude, -90.f, 90.f);

            if (m_moonOutput.available())
            {
                //rotate the tex coords to simulate latitude
                const glm::vec2 rot = glm::vec2(std::sin(-latitude * cro::Util::Const::degToRad), std::cos(-latitude * cro::Util::Const::degToRad));
                glm::mat2 rMat = glm::mat2(1.f);
                rMat[0] = glm::vec2(rot.y, -rot.x);
                rMat[1] = rot;

                glUseProgram(moonUniform.shaderID);
                glUniformMatrix2fv(moonUniform.rotation, 1, GL_FALSE, glm::value_ptr(rMat));
            }
        }

        if (ImGui::DatePicker("Date", m_timePicker))
        {
            const auto t = std::mktime(&m_timePicker);
            m_moonPhase.update(t);

            if (m_moonOutput.available())
            {
                //rotate a light direction then set that as the uniform
                const auto rotateAmount = (m_moonPhase.getPhase() * 2.f - 1.f) * cro::Util::Const::PI;
                const glm::quat rotation = glm::rotate(cro::Transform::QUAT_IDENTITY, rotateAmount, cro::Transform::X_AXIS);
                const glm::vec3 lightDir = rotation * cro::Transform::Z_AXIS;

                glUseProgram(moonUniform.shaderID);
                glUniform3f(moonUniform.levels, lightDir.x, lightDir.y, lightDir.z);
            }
        }

        ImGui::Text("Phase: %s, Percent: %3.2f, Day: %3.1f", m_moonPhase.getPhaseName().c_str(), m_moonPhase.getPhase(), m_moonPhase.getCycle());

        if (m_moonOutput.available())
        {
            const auto size = glm::vec2(m_moonOutput.getSize());
            ImGui::Image(m_moonOutput.getTexture(), { size.x, size.y }, { 0.f, 1.f }, { 1.f, 0.f });
        }
    }
    ImGui::End();
}

void MenuState::odinWindow()
{
    if (ImGui::Begin("Odin"))
    {
        const auto& devList = m_soundRecorder.listDevices();
        static std::uint32_t idx = 0;
        if (ImGui::BeginCombo("Input Device", devList[idx].c_str()))
        {
            for (auto i = 0u; i < devList.size(); ++i)
            {
                const bool selected = idx == i;
                if (ImGui::Selectable(devList[i].c_str(), selected))
                {
                    idx = i;
                }
            }
            ImGui::EndCombo();
        }

        if (ImGui::Button("Init"))
        {
            if (!odin)
            {
                odin = std::make_unique<OdinObject>();
            }


            SDL_AudioSpec spec = {};
            spec.freq = 48000;
            spec.format = SDL_AUDIO_F32LE;
            spec.channels = 2; //TODO if we want to play this through the AudioSystem (for positional) we need an SDL stream to resample to mono/16bit
            //spec.samples = 2048;


            if (!odin->outputStream)
            {
                odin->outputStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
            }
            spec.channels = 1;
            if (!odin->inputStream)
            {
                odin->inputStream = SDL_OpenAudioDeviceStream(m_soundRecorder.getDeviceIDs()[idx],&spec, nullptr, nullptr);
            }
        }

        if (odin)
        {
            ImGui::Text("Odin Active");

            if (odin->outputStream
                && odin->inputStream)
            {
                if (!odin->active)
                {
                    if (ImGui::Button("Record"))
                    {
                        //NOTE TO SELF pausing the audio device doesn't flush
                        //the buffer, so anything not yet output to speakers
                        //will be put out AFTER unpausing the device, causing
                        //potentially severe lag.
                        //m_soundRecorder.openDevice(devList[idx], 2, 48000);
                        SDL_ResumeAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK);
                        SDL_ResumeAudioDevice(SDL_GetAudioStreamDevice(odin->inputStream));
                        odin->active = true;
                    }
                }
                else
                {
                    if (ImGui::Button("Stop"))
                    {
                        SDL_PauseAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK);
                        SDL_PauseAudioDevice(SDL_GetAudioStreamDevice(odin->inputStream));
                        //m_soundRecorder.closeDevice();
                        odin->active = false;
                    }
                }

                ImGui::Text("Captured samples: %d", m_recorderDebug.captureAvailable);
                ImGui::Text("Encoded Packet Size %u", m_recorderDebug.encodedPacketSize);

                if (m_soundRecorder.isActive())
                {
                    ImGui::Text("Encoder Error ID: %d", m_recorderDebug.packetErrorID);
                }
            }
            else
            {
                ImGui::Text("No output device");
            }
        }
        else
        {
            ImGui::Text("Odin Inactive");
        }
        ImGui::End();
    }
}