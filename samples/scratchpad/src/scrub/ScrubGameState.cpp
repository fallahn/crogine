//Auto-generated source file for Scratchpad Stub 10/10/2024, 12:10:42

#include "ScrubGameState.hpp"

#include <crogine/gui/Gui.hpp>

#include <crogine/ecs/components/CommandTarget.hpp>
#include <crogine/ecs/components/Camera.hpp>
#include <crogine/ecs/components/Transform.hpp>
#include <crogine/ecs/components/Callback.hpp>
#include <crogine/ecs/components/Drawable2D.hpp>
#include <crogine/ecs/components/Sprite.hpp>
#include <crogine/ecs/components/Text.hpp>

#include <crogine/ecs/systems/CommandSystem.hpp>
#include <crogine/ecs/systems/CameraSystem.hpp>
#include <crogine/ecs/systems/CallbackSystem.hpp>
#include <crogine/ecs/systems/ModelRenderer.hpp>
#include <crogine/ecs/systems/TextSystem.hpp>
#include <crogine/ecs/systems/SpriteSystem2D.hpp>
#include <crogine/ecs/systems/RenderSystem2D.hpp>
#include <crogine/ecs/systems/ShadowMapRenderer.hpp>

#include <crogine/graphics/Font.hpp>

#include <crogine/util/Constants.hpp>
#include <crogine/util/Random.hpp>

#include <sstream>

namespace
{
    const std::string PostFrag = 
R"(
uniform sampler2D u_texture;
uniform sampler2D u_normalMap;
uniform vec3 u_lightDirection;

VARYING_IN vec2 v_texCoord;

OUTPUT

void main()
{
        vec3 colour = TEXTURE(u_texture, v_texCoord).rgb;
        vec3 normal = normalize(TEXTURE(u_normalMap, v_texCoord).rgb);

#if !defined(COLOUR_LEVELS)
#define COLOUR_LEVELS 2.0
#define AMOUNT_MIN 0.8
#define AMOUNT_MAX 0.2
#else
#define AMOUNT_MIN 0.8
#define AMOUNT_MAX 0.2
#endif

        vec3 lightDirection = normalize(-u_lightDirection);
        float amount = dot(normal, lightDirection);

        amount *= COLOUR_LEVELS;
        amount = round(amount);
        amount /= COLOUR_LEVELS;
        amount = (amount * AMOUNT_MAX) + AMOUNT_MIN;



    FRAG_OUT =  vec4(colour * amount, 1.0);
})";

    struct PostUniforms final
    {
        std::uint32_t shaderID = 0;
        std::int32_t textureUniform = -1;
        std::int32_t normalUniform = -1;
        std::int32_t lightUniform = -1;
    }postUniforms;

    constexpr float BallRadius = 0.021f;
    constexpr float StrokeDistance = 0.16f - BallRadius;
    constexpr float BallOffsetPos = 0.2f;
    constexpr float BallExitPos = 0.01f;

    constexpr std::int32_t MaxSoapBars = 5; //don't add if counter is this much

    struct BallAnimationData final
    {
        glm::vec3 velocity = glm::vec3(1.8f, 0.8f, 0.f);
        std::int32_t state = 0;
    };


#ifdef USE_GNS
    static_assert(false, "Include the colour file");
#else
    namespace CD32
    {
        static inline constexpr std::array<cro::Colour, 32u> Colours =
        {
            cro::Colour(0xd0b0dff),
            cro::Colour(0xfff8e1ff),
            cro::Colour(0xc8b89fff),
            cro::Colour(0x987a68ff),
            cro::Colour(0x674949ff),
            cro::Colour(0x3a3941ff),
            cro::Colour(0x6b6f72ff),
            cro::Colour(0xadb9b8ff),
            cro::Colour(0xadd9b7ff),
            cro::Colour(0x6eb39dff),
            cro::Colour(0x30555bff),
            cro::Colour(0x1a1e2dff),
            cro::Colour(0x284e43ff),
            cro::Colour(0x467e3eff),
            cro::Colour(0x93ab52ff),
            cro::Colour(0xf2cf5cff),
            cro::Colour(0xec773dff),
            cro::Colour(0xb83530ff),
            cro::Colour(0x722030ff),
            cro::Colour(0x281721ff),
            cro::Colour(0x6d2944ff),
            cro::Colour(0xc85257ff),
            cro::Colour(0xec9983ff),
            cro::Colour(0xdbaf77ff),
            cro::Colour(0xb77854ff),
            cro::Colour(0x833e35ff),
            cro::Colour(0x50282fff),
            cro::Colour(0x65432fff),
            cro::Colour(0x7e6d37ff),
            cro::Colour(0x6ebe70ff),
            cro::Colour(0xb75834ff),
            cro::Colour(0xd55c4dff),
        };

        enum
        {
            Black, BeigeLight, BeigeMid, BeigeDark, BeigeDarkest,
            GreyDark, GreyMid, GreyLight, BlueLight, BlueMid, BlueDark,
            BlueDarkest, GreenDark, GreenMid, GreenLight, Yellow, Orange,
            Red, RedDark, MauveDark, Mauve, Pink, PinkLight, TanLight,
            TanMid, TanDark, TanDarkest, Brown, Olive, Cyan, OrangeDirt,
            PinkDirt,

            Count
        };
    }
#endif

    /*
    Handle default position is 0 on y
    and -StrokeDistance when fully inserted
    */

    //hacky placeholder for future input
    struct InputBinding
    {
        enum
        {
            PrevClub, NextClub, Left, Right,
            Action,
            Count
        };
        std::array<std::int32_t, Count> keys = { SDLK_Q, SDLK_E, SDLK_A, SDLK_D, SDLK_SPACE };
    };
    struct SharedData
    {
        InputBinding inputBinding;
    }m_sharedData;

    struct FontID final
    {
        enum
        {
            UI, Info,

            Count
        };
    };

    //hacky placeholder for UIElements
    namespace CommandID::UI
    {
        static constexpr auto UIElement = 0x4;
    }

    struct UIElement final
    {
        glm::vec2 absolutePosition = glm::vec2(0.f); //absolute in units offset from relative position
        glm::vec2 relativePosition = glm::vec2(0.f); //normalised relative to screen size
        float depth = 0.f; //z depth
    };
}

ScrubGameState::ScrubGameState(cro::StateStack& stack, cro::State::Context context)
    : cro::State    (stack, context),
    m_gameScene     (context.appInstance.getMessageBus()),
    m_uiScene       (context.appInstance.getMessageBus()),
    m_axisPosition  (0)
{
    //this is a pre-cached state
    addSystems();
    loadAssets();
    createScene();
    createUI();
}

//public
bool ScrubGameState::handleEvent(const cro::Event& evt)
{
    if (ImGui::GetIO().WantCaptureMouse || ImGui::GetIO().WantCaptureKeyboard)
    {
        return false;
    }

    static const auto pumpDown = 
        [&]()
        {
            if (m_score.gameRunning)
            {
                m_ball.scrub(m_handle.switchDirection(Handle::Down));
            }
        };
    static const auto pumpUp = 
        [&]()
        {
            if (m_score.gameRunning)
            {
                m_ball.scrub(m_handle.switchDirection(Handle::Up));
            }
        };
    static const auto insertBall =
        [&]()
        {
            if (m_score.gameRunning)
            {
                if (m_handle.progress == 0
                    && m_handle.speed == 0
                    && !m_handle.hasBall
                    && m_ball.state == Ball::State::Idle)
                {
                    m_handle.locked = true;

                    m_ball.state = Ball::State::Insert;
                }
            }
        };
    static const auto removeBall = 
        [&]()
        {
            if (m_score.gameRunning)
            {
                if (m_handle.progress == 0
                    && m_handle.speed == 0
                    && m_handle.hasBall)
                {
                    m_handle.hasBall = false;
                    m_ball.state = Ball::State::Extract;

                    //this *should* work because the models *should* all be at 0,0,0
                    m_handle.entity.getComponent<cro::Transform>().removeChild(m_ball.entity.getComponent<cro::Transform>());
                }
            }
        };
    static const auto addSoap = 
        [&]()
        {
            if (m_score.gameRunning)
            {
                if (m_handle.soap.count)
                {
                    m_handle.soap.count--;
                    m_handle.soap.refresh();
                }
            }
        };

    static const auto pause = [&]() 
        {
            requestStackPush(States::ScratchPad::ScrubPause);
        };

    if (evt.type == SDL_EVENT_KEY_DOWN)
    {
        switch (evt.key.key)
        {
        default: break;
        case SDLK_BACKSPACE:
        case SDLK_ESCAPE:
            pause();
            break;
        }


        if (evt.key.key == m_sharedData.inputBinding.keys[InputBinding::Left])
        {
            pumpDown();
        }
        else if (evt.key.key == m_sharedData.inputBinding.keys[InputBinding::Right])
        {
            pumpUp();
        }
        else if (evt.key.key == m_sharedData.inputBinding.keys[InputBinding::PrevClub])
        {
            insertBall();
        }
        else if (evt.key.key == m_sharedData.inputBinding.keys[InputBinding::NextClub])
        {
            removeBall();
        }
        else if (evt.key.key == m_sharedData.inputBinding.keys[InputBinding::Action])
        {
            addSoap();
        }
    }
    else if (evt.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
    {
        //TODO do we want to prevent other controller input
        //and lock to only the controller used to start this game?
        switch (evt.gbutton.button)
        {
        default: break;
        case cro::GameController::ButtonLeftShoulder:
            insertBall();
            break;
        case cro::GameController::ButtonRightShoulder:
            removeBall();
            break;
        case cro::GameController::DPadLeft:
            pumpDown();
            break;
        case cro::GameController::DPadRight:
            pumpUp();
            break;
        case cro::GameController::ButtonA:
            addSoap();
            break;
        case cro::GameController::ButtonStart:
            pause();
            break;
        }
    }
    else if (evt.type == SDL_EVENT_GAMEPAD_AXIS_MOTION)
    {
        //TODO again do we want to lock the controller ID?
        //will having two controllers somehow be an advantage?
        if (evt.gaxis.axis == cro::GameController::AxisRightX)
        {
            static constexpr std::int16_t Threshold = std::numeric_limits<std::int16_t>::max() / 2;
            const auto v = evt.gaxis.value;

            if (m_axisPosition < Threshold
                && v > Threshold)
            {
                pumpDown();
            }
            else if (m_axisPosition > -Threshold
                && v < -Threshold)
            {
                pumpUp();
            }

            m_axisPosition = v;
        }
    }
    else if (evt.type == SDL_EVENT_GAMEPAD_REMOVED)
    {
        pause();
    }

    m_gameScene.forwardEvent(evt);
    m_uiScene.forwardEvent(evt);
    return false;
}

void ScrubGameState::handleMessage(const cro::Message& msg)
{
    m_gameScene.forwardMessage(msg);
    m_uiScene.forwardMessage(msg);
}

bool ScrubGameState::simulate(float dt)
{
    if (m_score.gameRunning)
    {
        //if there are messages waiting set the first one active
        m_messageQueue.erase(
            std::remove_if(m_messageQueue.begin(), m_messageQueue.end(),
                [](const cro::Entity& e) {return !e.isValid(); }),
            m_messageQueue.end());

        if (!m_messageQueue.empty())
        {
            m_messageQueue[0].getComponent<cro::Callback>().active = true;
        }


        m_score.totalRunTime += dt;
        m_score.remainingTime = std::max(m_score.remainingTime - dt, 0.f);
        if (m_score.remainingTime == 0)
        {
            m_score.gameRunning = false;
            m_score.totalScore += static_cast<std::int32_t>(std::floor(m_score.avgCleanliness));
            m_score.totalScore += static_cast<std::int32_t>(std::floor(m_score.totalRunTime));

            //game over, show scores.
            const auto& font = m_resources.fonts.get(FontID::UI);

            glm::vec2 size(cro::App::getWindow().getSize());
            auto entity = m_uiScene.createEntity();
            entity.addComponent<cro::Transform>().setPosition({ size.x / 2.f, size.y / 2.f });
            entity.getComponent<cro::Transform>().move({ 0.f, 24.f });
            entity.addComponent<cro::Drawable2D>();
            entity.addComponent<cro::Text>(font).setString("Game Over\nTotal Score: " + std::to_string(m_score.totalScore));
            entity.getComponent<cro::Text>().setCharacterSize(8 * 4);
            entity.getComponent<cro::Text>().setAlignment(cro::Text::Alignment::Centre);
            entity.addComponent<cro::CommandTarget>().ID = CommandID::UI::UIElement;
            entity.addComponent<UIElement>().relativePosition = { 0.5f, 0.5f };
            entity.getComponent<UIElement>().absolutePosition = { 0.f, 24.f };
        }
    }

    m_gameScene.simulate(dt);
    m_uiScene.simulate(dt);
    return true;
}

void ScrubGameState::preRender()
{
    m_gameScene.preRender();

    m_postTexture.clear();
    m_gameScene.render();
    m_postTexture.display();
}

void ScrubGameState::render()
{
    m_postQuad.draw();    
    m_uiScene.render();    
}

//private
void ScrubGameState::addSystems()
{
    auto& mb = getContext().appInstance.getMessageBus();
    m_gameScene.addSystem<cro::CallbackSystem>(mb);
    m_gameScene.addSystem<cro::CameraSystem>(mb);
    m_gameScene.addSystem<cro::ShadowMapRenderer>(mb);
    m_gameScene.addSystem<cro::ModelRenderer>(mb);

    m_uiScene.addSystem<cro::CommandSystem>(mb);
    m_uiScene.addSystem<cro::CallbackSystem>(mb);
    m_uiScene.addSystem<cro::SpriteSystem2D>(mb);
    m_uiScene.addSystem<cro::TextSystem>(mb);
    m_uiScene.addSystem<cro::CameraSystem>(mb);
    m_uiScene.addSystem<cro::RenderSystem2D>(mb);
}

void ScrubGameState::loadAssets()
{
    m_environmentMap.loadFromFile("assets/images/hills.hdr");
    m_gameScene.setCubemap(m_environmentMap);

    //TODO remove this for shared font
    m_resources.fonts.load(FontID::UI, "assets/golf/fonts/IBM_CGA.ttf");
}

void ScrubGameState::createScene()
{
    cro::Entity rootNode = m_gameScene.createEntity();
    rootNode.addComponent<cro::Transform>().setScale({ 0.f, 0.f, 0.f });
    rootNode.addComponent<cro::Callback>().active = true;
    rootNode.getComponent<cro::Callback>().setUserData<float>(3.f);
    rootNode.getComponent<cro::Callback>().function =
        [](cro::Entity e, float dt)
        {
            auto& currTime = e.getComponent<cro::Callback>().getUserData<float>();
            currTime = std::max(0.f, currTime - dt);
            const float rotation = cro::Util::Const::TAU * currTime * 4.f;
            const float scale = std::clamp(1.f - (currTime / 3.f), 0.f, 1.f);

            e.getComponent<cro::Transform>().setScale(glm::vec3(scale));
            e.getComponent<cro::Transform>().setRotation(cro::Transform::Y_AXIS, rotation);

            if (currTime == 0)
            {
                e.getComponent<cro::Callback>().active = false;
            }
        };

    cro::ModelDefinition md(m_resources, &m_environmentMap);
    if (md.loadFromFile("assets/arcade/scrub/models/handle.cmt"))
    {
        auto entity = m_gameScene.createEntity();
        entity.addComponent<cro::Transform>();
        md.createModel(entity);

        entity.addComponent<cro::Callback>().active = true;
        entity.getComponent<cro::Callback>().function = 
            std::bind(&ScrubGameState::handleCallback, this, std::placeholders::_1, std::placeholders::_2);

        m_handle.entity = entity;
        rootNode.getComponent<cro::Transform>().addChild(entity.getComponent<cro::Transform>());
    }

    if (md.loadFromFile("assets/arcade/scrub/models/ball.cmt"))
    {
        m_ball.colourIndex = cro::Util::Random::value(0u, CD32::Colours.size() - 1);


        //player ball
        auto entity = m_gameScene.createEntity();
        entity.addComponent<cro::Transform>().setPosition({ -BallOffsetPos, 0.f, 0.f });
        md.createModel(entity);

        entity.getComponent<cro::Model>().setMaterialProperty(0, "u_colour", CD32::Colours[m_ball.colourIndex]);
        entity.addComponent<cro::Callback>().active = true;
        entity.getComponent<cro::Callback>().function =
            std::bind(&ScrubGameState::ballCallback, this, std::placeholders::_1, std::placeholders::_2);

        m_ball.entity = entity;


        //animated ball
        entity = m_gameScene.createEntity();
        entity.addComponent<cro::Transform>().setPosition({ -BallOffsetPos, 0.f, -10.f });
        md.createModel(entity);

        entity.addComponent<cro::Callback>().active = true;
        entity.getComponent<cro::Callback>().setUserData<BallAnimationData>();
        entity.getComponent<cro::Callback>().function = 
            [](cro::Entity e, float dt)
            {
                auto& data = e.getComponent<cro::Callback>().getUserData<BallAnimationData>();
                if (data.state == 0)
                {
                    static constexpr glm::vec3 Gravity = glm::vec3(0.f, -8.f, 0.f);
                    data.velocity += Gravity * dt;
                    e.getComponent<cro::Transform>().move(data.velocity * dt);

                    if (e.getComponent<cro::Transform>().getPosition().y < -2.f)
                    {
                        data.state = 1;
                    }
                }
            };
        m_ball.animatedEntity = entity;
    }

    if (md.loadFromFile("assets/arcade/scrub/models/body.cmt"))
    {
        auto entity = m_gameScene.createEntity();
        entity.addComponent<cro::Transform>();
        md.createModel(entity);

        rootNode.getComponent<cro::Transform>().addChild(entity.getComponent<cro::Transform>());
    }

    auto resize = [&](cro::Camera& cam)
    {
        const auto winsize = cro::App::getWindow().getSize();
        m_postTexture.create(winsize.x, winsize.x);
        m_postQuad.setTexture(m_postTexture.getTexture());

        glm::vec2 size(winsize);
        cam.viewport = { 0.f, 0.f, 1.f, 1.f };
        cam.setPerspective(70.f * cro::Util::Const::degToRad, size.x / size.y, 0.1f, 10.f);
    };

    auto camera = m_gameScene.getActiveCamera();
    auto& cam = camera.getComponent<cro::Camera>();
    cam.resizeCallback = resize;
    resize(cam);

    cam.shadowMapBuffer.create(2048, 2048);
    cam.setMaxShadowDistance(2.f);
    cam.setShadowExpansion(0.5f);


    m_postShader.loadFromString(cro::SimpleQuad::getDefaultVertexShader(), PostFrag, "#define TEXTURED\n");
    m_postQuad.setShader(m_postShader);
    m_postQuad.setUniform("u_texture", cro::TextureID(m_postTexture.getTexture()));
    m_postQuad.setUniform("u_normalMap", m_postTexture.getTexture(1));


    //create a path of points, convert them with look-at and the animate the camera along them
    static std::array path =
    {
        //glm::inverse(glm::lookAt(glm::vec3(0.14f, 0.02f, 0.f), glm::vec3(0.f, 0.01f, 0.f), cro::Transform::Y_AXIS)),
        glm::inverse(glm::lookAt(glm::vec3(0.f, 0.12f, 0.06f), glm::vec3(0.f, 0.01f, 0.f), cro::Transform::Y_AXIS)),
        glm::inverse(glm::lookAt(glm::vec3(-0.04f, 0.07f, 0.36f), glm::vec3(0.f, -0.04f, 0.f), cro::Transform::Y_AXIS))
    };

    static const auto interpolate =
        [](glm::mat4& mat1, glm::mat4& mat2, float t)
        {
            const glm::quat rot0 = glm::quat_cast(mat1);
            const glm::quat rot1 = glm::quat_cast(mat2);

            const glm::quat finalRot = glm::slerp(rot0, rot1, t);

            glm::mat4 finalMat = glm::mat4_cast(finalRot);
            finalMat[3] = mat1[3] * (1.f - t) + mat2[3] * t;

            return finalMat;
        };


    camera.getComponent<cro::Transform>().setLocalTransform(path[0]);
    camera.addComponent<cro::Callback>().active = true;
    camera.getComponent<cro::Callback>().setUserData<float>(0.f);
    camera.getComponent<cro::Callback>().function =
        [&](cro::Entity e, float dt)
        {
            auto& currTime = e.getComponent<cro::Callback>().getUserData<float>();
            currTime += dt;

            auto idx = static_cast<std::int32_t>(std::floor(currTime));
            float t = currTime - idx;

            if (idx < path.size() - 1)
            {
                glm::mat4 tx = interpolate(path[idx], path[idx + 1], t);
                e.getComponent<cro::Transform>().setLocalTransform(tx);
            }
            else
            {
                e.getComponent<cro::Transform>().setLocalTransform(path.back());
                e.getComponent<cro::Callback>().active = false;

                createCountIn();
            }
        };

    m_gameScene.getSunlight().getComponent<cro::Transform>().rotate(cro::Transform::X_AXIS, -1.2f);
    m_gameScene.getSunlight().getComponent<cro::Transform>().rotate(cro::Transform::Y_AXIS, -0.6f);

    m_postQuad.setUniform("u_lightDirection", m_gameScene.getSunlight().getComponent<cro::Sunlight>().getDirection());
}

void ScrubGameState::createUI()
{
    //registerWindow([&]() 
    //    {
    //        if (ImGui::Begin("Buns"))
    //        {
    //            //ImGui::Image(m_gameScene.getActiveCamera().getComponent<cro::Camera>().shadowMapBuffer.getTexture(), { 200.f ,200.f }, { 0.f, 1.f }, { 1.f, 0.f });

    //            ImGui::Text("Remaining Time: %3.2f", m_score.remainingTime);
    //            ImGui::Text("Balls Washed: %d", m_score.ballsWashed);
    //            ImGui::Text("Avg Cleanliness %3.2f", m_score.avgCleanliness);

    //            ImGui::NewLine();
    //            ImGui::Separator();
    //            ImGui::NewLine();

    //            ImGui::Text("Handle Speed: %3.2f", m_handle.speed);
    //            ImGui::Text("Handle Direction: %3.2f", m_handle.direction);

    //            ImGui::Text("Handle Stroke: %3.2f", m_handle.stroke);
    //            ImGui::Text("Handle Progress: %3.2f", m_handle.progress);

    //            ImGui::NewLine();
    //            ImGui::Separator();
    //            ImGui::NewLine();

    //            ImGui::Text("Ball Filth: %3.2f", m_ball.filth);
    //            ImVec4 c = (Ball::MaxFilth - m_ball.filth) > m_score.threshold ? ImVec4(0.f, 1.f, 0.f, 1.f) : ImVec4(1.f, 0.f, 0.f, 1.f);
    //            ImGui::SameLine();
    //            ImGui::ColorButton("##buns", c, 0, { 12.f, 12.f });

    //            ImGui::Text("Soap Level: %3.2f", m_handle.soap.amount);
    //            ImGui::Text("Soap Bars: %d", m_handle.soap.count);
    //            ImGui::Text("Soap LifeTime %3.3f", m_handle.soap.lifeTime);
    //            ImGui::Text("Soap Reduction %3.3f", m_handle.soap.getReduction());
    //        }
    //        ImGui::End();
    //    });


    //placeholder count-in
    const auto& font = m_resources.fonts.get(FontID::UI);

    //remaining time
    auto entity = m_uiScene.createEntity();
    entity.addComponent<cro::Transform>();
    entity.addComponent<cro::Drawable2D>();
    entity.addComponent<cro::Text>(font).setCharacterSize(8);
    entity.addComponent<cro::CommandTarget>().ID = CommandID::UI::UIElement;
    entity.addComponent<UIElement>().relativePosition = glm::vec2(0.f, 1.f);
    entity.getComponent<UIElement>().absolutePosition = { 12.f, -12.f };
    entity.addComponent<cro::Callback>().active = true;
    entity.getComponent<cro::Callback>().function =
        [&](cro::Entity e, float)
        {
            std::stringstream ss;
            ss.setf(std::ios::fixed);
            ss.precision(2);
            ss << "Remaining: " << m_score.remainingTime << "s";
            e.getComponent<cro::Text>().setString(ss.str());
        };


    //ball count
    entity = m_uiScene.createEntity();
    entity.addComponent<cro::Transform>();
    entity.addComponent<cro::Drawable2D>();
    entity.addComponent<cro::Text>(font).setCharacterSize(8);
    entity.addComponent<cro::CommandTarget>().ID = CommandID::UI::UIElement;
    entity.addComponent<UIElement>().relativePosition = glm::vec2(0.f, 1.f);
    entity.getComponent<UIElement>().absolutePosition = { 12.f, -22.f };
    entity.addComponent<cro::Callback>().active = true;
    entity.getComponent<cro::Callback>().function =
        [&](cro::Entity e, float)
        {
            std::stringstream ss;
            ss.setf(std::ios::fixed);
            ss.precision(2);
            ss << "Balls Cleaned: " << m_score.ballsWashed;
            e.getComponent<cro::Text>().setString(ss.str());
        };


    //avg cleanliness
    entity = m_uiScene.createEntity();
    entity.addComponent<cro::Transform>();
    entity.addComponent<cro::Drawable2D>();
    entity.addComponent<cro::Text>(font).setCharacterSize(8);
    entity.addComponent<cro::CommandTarget>().ID = CommandID::UI::UIElement;
    entity.addComponent<UIElement>().relativePosition = glm::vec2(0.f, 0.f);
    entity.getComponent<UIElement>().absolutePosition = { 12.f, 12.f };
    entity.addComponent<cro::Callback>().active = true;
    entity.getComponent<cro::Callback>().function =
        [&](cro::Entity e, float)
        {
            std::stringstream ss;
            ss.setf(std::ios::fixed);
            ss.precision(2);
            ss << "Avg Cleanliness: " << m_score.avgCleanliness << "%";
            e.getComponent<cro::Text>().setString(ss.str());
        };
    


    //score
    entity = m_uiScene.createEntity();
    entity.addComponent<cro::Transform>();
    entity.addComponent<cro::Drawable2D>();
    entity.addComponent<cro::Text>(font).setCharacterSize(16);
    entity.getComponent<cro::Text>().setAlignment(cro::Text::Alignment::Centre);
    entity.addComponent<cro::CommandTarget>().ID = CommandID::UI::UIElement;
    entity.addComponent<UIElement>().relativePosition = glm::vec2(0.5f, 1.f);
    entity.getComponent<UIElement>().absolutePosition = { 0.f, -36.f };
    entity.addComponent<cro::Callback>().active = true;
    entity.getComponent<cro::Callback>().function =
        [&](cro::Entity e, float)
        {
            std::stringstream ss;
            ss << m_score.totalScore;
            e.getComponent<cro::Text>().setString(ss.str());
        };


    //soap count
    entity = m_uiScene.createEntity();
    entity.addComponent<cro::Transform>();
    entity.addComponent<cro::Drawable2D>();
    entity.addComponent<cro::Text>(font).setCharacterSize(16);
    entity.addComponent<cro::CommandTarget>().ID = CommandID::UI::UIElement;
    entity.addComponent<UIElement>().relativePosition = glm::vec2(1.f, 1.f);
    entity.getComponent<UIElement>().absolutePosition = { -212.f, -12.f };
    entity.addComponent<cro::Callback>().active = true;
    entity.getComponent<cro::Callback>().function =
        [&](cro::Entity e, float)
        {
            std::stringstream ss;
            ss << "Soap Bars: " << m_handle.soap.count;
            e.getComponent<cro::Text>().setString(ss.str());
        };


    static constexpr float BarHeight = 200.f;
    static constexpr float BarWidth = 20.f;

    //100% streak
    entity = m_uiScene.createEntity();
    entity.addComponent<cro::Transform>();
    entity.addComponent<cro::Drawable2D>().setVertexData(
        {
            cro::Vertex2D(glm::vec2(0.f, BarWidth), cro::Colour::Red),
            cro::Vertex2D(glm::vec2(0.f, 0.f), cro::Colour::Red),
            cro::Vertex2D(glm::vec2(BarHeight, BarWidth), cro::Colour::Red),
            cro::Vertex2D(glm::vec2(BarHeight, 0.f), cro::Colour::Red)
        });
    entity.addComponent<cro::CommandTarget>().ID = CommandID::UI::UIElement;
    entity.addComponent<UIElement>().relativePosition = glm::vec2(0.5f, 1.f);
    entity.getComponent<UIElement>().absolutePosition = { -BarHeight / 2.f, -32.f };
    entity.addComponent<cro::Callback>().active = true;
    entity.getComponent<cro::Callback>().setUserData<float>(0.f);
    entity.getComponent<cro::Callback>().function =
        [&](cro::Entity e, float dt)
        {
            auto& progress = e.getComponent<cro::Callback>().getUserData<float>();
            const float target = static_cast<float>(std::min(10, m_score.bonusRun)) / 10.f;

            const float Speed = dt * 2.f;
            if (progress < target)
            {
                progress = std::min(target, progress + Speed);
            }
            else if (progress > target)
            {
                progress = std::max(target, progress - Speed);
            }
            e.getComponent<cro::Transform>().setScale({ progress, 1.f });

            auto colour = cro::Colour::Red;
            colour.setGreen(progress);
            for (auto& v : e.getComponent<cro::Drawable2D>().getVertexData())
            {
                v.colour = colour;
            }
        };


    //soap level
    entity = m_uiScene.createEntity();
    entity.addComponent<cro::Transform>();
    entity.addComponent<cro::Drawable2D>().setVertexData(
        {
            cro::Vertex2D(glm::vec2(0.f, BarHeight), cro::Colour::Blue),
            cro::Vertex2D(glm::vec2(0.f), cro::Colour::Blue),
            cro::Vertex2D(glm::vec2(BarWidth, BarHeight), cro::Colour::Blue),
            cro::Vertex2D(glm::vec2(BarWidth, 0.f), cro::Colour::Blue)
        }
    );
    entity.addComponent<cro::CommandTarget>().ID = CommandID::UI::UIElement;
    entity.addComponent<UIElement>().relativePosition = glm::vec2(1.f, 0.f);
    entity.getComponent<UIElement>().absolutePosition = { -(BarWidth + 12.f), 12.f};
    entity.addComponent<cro::Callback>().active = true;
    entity.getComponent<cro::Callback>().setUserData<float>(1.f);
    entity.getComponent<cro::Callback>().function =
        [&](cro::Entity e, float dt)
        {
            const float speed = dt;
            auto& currPos = e.getComponent<cro::Callback>().getUserData<float>();
            const auto target = std::clamp((m_handle.soap.amount - Handle::Soap::MinSoap) / (Handle::Soap::MaxSoap - Handle::Soap::MinSoap), 0.f, 1.f);

            if (currPos > target)
            {
                currPos = std::max(target, currPos - speed);
            }
            else
            {
                currPos = std::min(target, currPos + speed);
            }
            e.getComponent<cro::Transform>().setScale({ 1.f, currPos });
        };



    //current ball cleanliness
    entity = m_uiScene.createEntity();
    entity.addComponent<cro::Transform>();
    entity.addComponent<cro::Drawable2D>().setVertexData(
        {
            cro::Vertex2D(glm::vec2(0.f, BarHeight), cro::Colour::Blue),
            cro::Vertex2D(glm::vec2(0.f), cro::Colour::Blue),
            cro::Vertex2D(glm::vec2(BarWidth, BarHeight), cro::Colour::Blue),
            cro::Vertex2D(glm::vec2(BarWidth, 0.f), cro::Colour::Blue)
        }
    );
    entity.addComponent<cro::CommandTarget>().ID = CommandID::UI::UIElement;
    entity.addComponent<UIElement>().relativePosition = glm::vec2(1.f, 0.f);
    entity.getComponent<UIElement>().absolutePosition = { -((BarWidth + 12.f) * 2.f), 12.f };
    entity.addComponent<cro::Callback>().active = true;
    entity.getComponent<cro::Callback>().function =
        [&](cro::Entity e, float dt)
        {
            float cleanliness = (Ball::MaxFilth - m_ball.filth);
            const auto c = cleanliness > m_score.threshold ? cro::Colour::Green : cro::Colour::Red;

            cleanliness /= Ball::MaxFilth;
            e.getComponent<cro::Transform>().setScale({ 1.f, cleanliness });
            for (auto& v : e.getComponent<cro::Drawable2D>().getVertexData())
            {
                v.colour = c;
            }
        };


    auto resize = [&](cro::Camera& cam)
    {
        glm::vec2 size(cro::App::getWindow().getSize());
        cam.viewport = {0.f, 0.f, 1.f, 1.f};
        cam.setOrthographic(0.f, size.x, 0.f, size.y, -0.1f, 10.f);

        //send messge to UI elements to reposition them
        cro::Command cmd;
        cmd.targetFlags = CommandID::UI::UIElement;
        cmd.action = 
            [size](cro::Entity e, float)
            {
                const auto& ui = e.getComponent<UIElement>();
                float x = std::floor(size.x * ui.relativePosition.x);
                float y = std::floor(size.y * ui.relativePosition.y);
                e.getComponent<cro::Transform>().setPosition(glm::vec3(glm::vec2(ui.absolutePosition + glm::vec2(x,y)), ui.depth));

                //TODO probably want to rescale downwards too?
            };
        m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);
    };

    auto& cam = m_uiScene.getActiveCamera().getComponent<cro::Camera>();
    cam.resizeCallback = resize;
    resize(cam);
}

void ScrubGameState::createCountIn()
{
    const auto& font = m_resources.fonts.get(FontID::UI);

    glm::vec2 size(cro::App::getWindow().getSize());
    auto entity = m_uiScene.createEntity();
    entity.addComponent<cro::Transform>().setPosition(size / 2.f);
    entity.addComponent<cro::Drawable2D>();
    entity.addComponent<cro::Text>(font).setString("READY");
    entity.getComponent<cro::Text>().setCharacterSize(8 * 4);
    entity.getComponent<cro::Text>().setAlignment(cro::Text::Alignment::Centre);
    entity.addComponent<cro::CommandTarget>().ID = CommandID::UI::UIElement;
    entity.addComponent<UIElement>().relativePosition = glm::vec2(0.5f);

    struct MessageData final
    {
        float t = 2.f;
        std::int32_t state = 0;
    };
    entity.addComponent<cro::Callback>().active = true;
    entity.getComponent<cro::Callback>().setUserData<MessageData>();
    entity.getComponent<cro::Callback>().function =
        [&](cro::Entity e, float dt)
        {
            auto& [t, state] = e.getComponent<cro::Callback>().getUserData<MessageData>();
            t -= dt;
            if (state == 0)
            {
                //ready
                if (t < 0)
                {
                    t += 2.f;
                    state = 1;
                    e.getComponent<cro::Text>().setString("GO!");

                    m_score.gameRunning = true;
                }
            }
            else
            {
                //go
                if (t < 0)
                {
                    e.getComponent<cro::Callback>().active = false;
                    m_uiScene.destroyEntity(e);
                }
            }
        };
}

void ScrubGameState::handleCallback(cro::Entity e, float dt)
{
    m_handle.progress = std::clamp(m_handle.progress + (m_handle.speed * -m_handle.direction * dt), 0.f, 1.f);

    auto pos = e.getComponent<cro::Transform>().getPosition();
    pos.y = cro::Util::Easing::easeOutSine(m_handle.progress) * -StrokeDistance;
    e.getComponent<cro::Transform>().setPosition(pos);

    if (m_handle.progress == 0 || m_handle.progress == 1)
    {
        if (m_handle.speed != 0)
        {
            m_ball.scrub(m_handle.calcStroke());
        }
        m_handle.speed = 0.f;
    }
}

void ScrubGameState::ballCallback(cro::Entity e, float dt)
{
    switch (m_ball.state)
    {
    default:
    case Ball::State::Idle:
        break;
    case Ball::State::Insert:
    {
        auto pos = m_ball.entity.getComponent<cro::Transform>().getPosition();
        pos.x = std::min(0.f, pos.x + Ball::Speed * dt);
        m_ball.entity.getComponent<cro::Transform>().setPosition(pos);

        if (pos.x == 0)
        {
            m_handle.entity.getComponent<cro::Transform>().addChild(m_ball.entity.getComponent<cro::Transform>());
            m_handle.locked = false;
            m_handle.hasBall = true;
            m_ball.state = Ball::State::Clean;
        }
    }
    break;
    case Ball::State::Clean:
        m_handle.soap.lifeTime += dt;
        break;
    case Ball::State::Extract:
    {
        auto pos = m_ball.entity.getComponent<cro::Transform>().getPosition();
        pos.x += Ball::Speed * dt;

        if (pos.x > BallExitPos)
        {
            updateScore();

            m_ball.state = Ball::State::Idle;
            m_ball.filth = Ball::MaxFilth;
            pos.x = -BallOffsetPos;

            m_ball.animatedEntity.getComponent<cro::Model>().setMaterialProperty(0, "u_colour", CD32::Colours[m_ball.colourIndex]);
            m_ball.animatedEntity.getComponent<cro::Transform>().setPosition({ BallExitPos, 0.f, 0.f });
            m_ball.animatedEntity.getComponent<cro::Callback>().setUserData<BallAnimationData>(); //resets the animation

            m_ball.colourIndex += cro::Util::Random::value(1, 3);
            m_ball.colourIndex %= CD32::Colours.size();
            m_ball.entity.getComponent<cro::Model>().setMaterialProperty(0, "u_colour", CD32::Colours[m_ball.colourIndex]);
        }
        m_ball.entity.getComponent<cro::Transform>().setPosition(pos);
    }
    break;
    }
}

void ScrubGameState::updateScore()
{
    const float cleanliness = Ball::MaxFilth - m_ball.filth;

    if (cleanliness < m_score.threshold)
    {
        //display notification
        const auto& font = m_resources.fonts.get(FontID::UI);
        const auto size = glm::vec2(cro::App::getWindow().getSize());

        auto ent = m_uiScene.createEntity();
        ent.addComponent<cro::Transform>().setPosition({ size.x / 2.f, 40.f });
        ent.addComponent<cro::Drawable2D>();
        ent.addComponent<cro::Text>(font).setCharacterSize(8 * 3);
        ent.getComponent<cro::Text>().setAlignment(cro::Text::Alignment::Centre);
        ent.getComponent<cro::Text>().setFillColour(cro::Colour::Red);
        ent.getComponent<cro::Text>().setString("Premature Ejection!");

        ent.addComponent<cro::Callback>().active = true;
        ent.getComponent<cro::Callback>().setUserData<float>(3.f);
        ent.getComponent<cro::Callback>().function =
            [&](cro::Entity e, float dt)
            {
                auto& currTime = e.getComponent<cro::Callback>().getUserData<float>();
                currTime -= dt;

                std::int32_t flash = static_cast<std::int32_t>(std::ceil(currTime * 2.f)) % 2;
                if (flash)
                {
                    e.getComponent<cro::Text>().setFillColour(cro::Colour::Red);
                }
                else
                {
                    e.getComponent<cro::Text>().setFillColour(cro::Colour::Transparent);
                }

                if (currTime < 0)
                {
                    e.getComponent<cro::Callback>().active = false;
                    m_uiScene.destroyEntity(e);
                }
            };
        
        //don't forget to reset the streak
        if (m_score.bonusRun != 0)
        {
            showMessage("STREAK BROKEN");
        }
        m_score.bonusRun = 0;
        
        return;
    }

    m_score.ballsWashed++;
    m_score.cleanlinessSum += cleanliness;
    m_score.avgCleanliness = m_score.cleanlinessSum / m_score.ballsWashed;

    const auto ballScore = static_cast<std::int32_t>(std::floor(cleanliness));
    m_score.totalScore += ballScore;
    showMessage("+" + std::to_string(ballScore));


    //track bonus runs of 3x 100%, 5x 100% and 10x 100%
    if (cleanliness == 100.f)
    {
        m_score.bonusRun++;
        switch (m_score.bonusRun)
        {
            //this should never be 0, but just in case...
        case 0: break;
        default: 
            //every 10 after
            if (m_score.bonusRun % 10 == 0)
            {
                m_score.totalScore += 10000;
                m_score.remainingTime += 10.f;

                showMessage("10x STREAK!");
                showMessage("+10000");
                showMessage("+10s");
            }
            else
            {
                showMessage("PERFECT");
            }
            break;
        case 3:
            m_score.totalScore += 3000;
            m_score.remainingTime += 0.5f;

            showMessage("3x STREAK!");
            showMessage("+3000");
            break;
        case 5:
            m_score.totalScore += 5000;
            m_score.remainingTime += 2.f;

            showMessage("5x STREAK!");
            showMessage("+5000");
            showMessage("+2s");
            break;
        }
    }
    else
    {
        if (m_score.bonusRun != 0)
        {
            showMessage("STREAK BROKEN");
        }
        m_score.bonusRun = 0;
    }

    //this might happen just as the time runs out - we want to
    //keep the score but not add time in this case
    if (m_score.gameRunning)
    {
        float bonus = Score::TimeBonus * (cleanliness / 100.f);
        m_score.remainingTime += bonus;
        
        if (bonus != 0)
        {
            std::stringstream ss;
            ss.precision(2);
            ss.setf(std::ios::fixed);
            ss << "+" << bonus << "s";

            showMessage(ss.str());
        }
        const float bonusProgress = static_cast<float>(m_score.bonusRun) / 10.f;
        m_score.remainingTime += Score::TimeBonus * bonusProgress;

        if (bonusProgress != 0)
        {
            std::stringstream ss;
            ss.precision(2);
            ss.setf(std::ios::fixed);
            ss << "+" << bonusProgress * Score::TimeBonus << "s";

            showMessage(ss.str());
        }
    }



    if (m_score.ballsWashed % 5 == 0)
    {
        //new soap in 3.. 2.. 1..
        const auto& font = m_resources.fonts.get(FontID::UI);
        const auto size = glm::vec2(cro::App::getWindow().getSize());

        auto ent = m_uiScene.createEntity();
        ent.addComponent<cro::Transform>().setPosition({ size.x / 2.f, 60.f });
        ent.addComponent<cro::Drawable2D>();
        ent.addComponent<cro::Text>(font).setCharacterSize(8 * 3);
        ent.getComponent<cro::Text>().setAlignment(cro::Text::Alignment::Centre);
        ent.getComponent<cro::Text>().setFillColour(cro::Colour::Red);
        ent.getComponent<cro::Text>().setString("New Soap Bar In\n3");
        ent.getComponent<cro::Text>().setVerticalSpacing(4.f);

        ent.addComponent<cro::Callback>().active = true;
        ent.getComponent<cro::Callback>().setUserData<float>(3.f);
        ent.getComponent<cro::Callback>().function =
            [&](cro::Entity e, float dt)
            {
                auto& currTime = e.getComponent<cro::Callback>().getUserData<float>();
                currTime -= dt;

                const float count = std::ceil(currTime);
                std::stringstream ss;
                ss << "New Soap Bar In\n" << (int)count;
                e.getComponent<cro::Text>().setString(ss.str());

                if (currTime < 0)
                {
                    //TODO animate into soap bar counter

                    m_score.totalScore += 500;

                    m_handle.soap.count = std::min(MaxSoapBars, m_handle.soap.count + 1);
                    e.getComponent<cro::Callback>().active = false;
                    m_uiScene.destroyEntity(e);
                }
            };

        m_score.threshold = std::min(Ball::MaxFilth, m_score.threshold + 4.f);
        m_score.remainingTime += 0.5f;
    }
}

void ScrubGameState::showMessage(const std::string& str)
{
    const auto size = glm::vec2(cro::App::getWindow().getSize());
    const auto& font = m_resources.fonts.get(FontID::UI);

    static constexpr float MessageTime = 0.5f;

    auto entity = m_uiScene.createEntity();
    entity.addComponent<cro::Transform>().setPosition(size / 2.f);
    entity.getComponent<cro::Transform>().move({ 0.f, -40.f });
    entity.addComponent<cro::Drawable2D>();
    entity.addComponent<cro::Text>(font).setString(str);
    entity.getComponent<cro::Text>().setCharacterSize(16);
    entity.getComponent<cro::Text>().setFillColour(cro::Colour::Transparent);
    entity.getComponent<cro::Text>().setAlignment(cro::Text::Alignment::Centre);
    entity.addComponent<cro::Callback>().setUserData<float>(MessageTime);
    entity.getComponent<cro::Callback>().function =
        [&](cro::Entity e, float dt)
        {
            auto& currTime = e.getComponent<cro::Callback>().getUserData<float>();
            currTime = std::max(0.f, currTime - dt);

            const auto invTime = cro::Util::Easing::easeOutCirc(std::clamp(1.f - (currTime / MessageTime), 0.f, 1.f));
            const float scale = 1.f + invTime;

            e.getComponent<cro::Transform>().setScale(glm::vec2(scale));

            auto colour = cro::Colour::Yellow;
            colour.setAlpha(1.f - invTime);

            e.getComponent<cro::Text>().setFillColour(colour);

            if (currTime == 0)
            {
                e.getComponent<cro::Callback>().active = false;
                m_uiScene.destroyEntity(e);
            }
        };
    m_messageQueue.push_back(entity);
}

//handle funcs
float ScrubGameState::Handle::switchDirection(float d)
{
    CRO_ASSERT(d == Down || d == Up, "");

    float ret = 0.f;
    if (d != direction
        && !locked)
    {
        //do this first as it uses the current direction
        ret = calcStroke();

        direction = d;
        speed = MaxSpeed;

        if (hasBall)
        {
            soap.amount = std::max(Soap::MinSoap, soap.amount - soap.getReduction());
        }
    }
    return ret;
}

float ScrubGameState::Handle::calcStroke()
{
    const float currPos = entity.getComponent<cro::Transform>().getPosition().y;
    stroke = ((currPos - strokeStart) / StrokeDistance) * direction;
    strokeStart = currPos;

    if (hasBall)
    {
        return cro::Util::Easing::easeInQuad(stroke) * soap.amount;
    }
    return 0.f;
}