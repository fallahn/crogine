//Auto-generated source file for Scratchpad Stub 04/06/2026, 12:33:34

#include "PinballGameState.hpp"
#include "PinballSystem.hpp"
#include "PinballConsts.hpp"
#include "../PoissonDisk.hpp"

#include <box2d/box2d.h>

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

#include <crogine/graphics/Shape2D.hpp>
#include <crogine/detail/OpenGL.hpp>
#include <crogine/util/Constants.hpp>

namespace pd = thinks;

namespace
{

}

//later on I'm going to move this to the game scene
//so this is a pre-emtive hack
#define SCENE m_uiScene

PinballGameState::PinballGameState(cro::StateStack& stack, cro::State::Context context)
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
bool PinballGameState::handleEvent(const cro::Event& evt)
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
            spawnBall();
            break;
        case SDLK_LEFT:
        {
            auto j = SCENE.getSystem<PinballSystem>()->flipperLeft;
            b2MotorJoint_SetAngularOffset(j, FlipperActiveRotation);
            b2Joint_WakeBodies(j);
            break;
        }
        case SDLK_RIGHT:
        {
            auto j = SCENE.getSystem<PinballSystem>()->flipperRight;
            b2MotorJoint_SetAngularOffset(j, -FlipperActiveRotation);
            b2Joint_WakeBodies(j);
            break;
        }
        }
    }
    else if (evt.type == SDL_EVENT_KEY_UP)
    {
        switch (evt.key.key)
        {
        default: break;
        case SDLK_LEFT:
            b2MotorJoint_SetAngularOffset(SCENE.getSystem<PinballSystem>()->flipperLeft, 0.f);
            break;
        case SDLK_RIGHT:
            b2MotorJoint_SetAngularOffset(SCENE.getSystem<PinballSystem>()->flipperRight, 0.f);
            break;
        }
    }

    m_gameScene.forwardEvent(evt);
    m_uiScene.forwardEvent(evt);
    return true;
}

void PinballGameState::handleMessage(const cro::Message& msg)
{
    m_gameScene.forwardMessage(msg);
    m_uiScene.forwardMessage(msg);
}

bool PinballGameState::simulate(float dt)
{
    //moves the camera
    float move = 0.f;
    if (cro::Keyboard::isKeyPressed(SDLK_UP))
    {
        move += 1.f;
    }
    if (cro::Keyboard::isKeyPressed(SDLK_DOWN))
    {
        move -= 1.f;
    }
    if (move != 0.f)
    {
        m_gameScene.getActiveCamera().getComponent<cro::Transform>().rotate(cro::Transform::X_AXIS, (move / 2.f) * dt);
    }


    //moves the cross/verts test
    glm::vec2 movement = glm::vec2(0.f);
    if (cro::Keyboard::isKeyPressed(SDLK_KP_4))
    {
        movement.x -= 1.f;
    }
    if (cro::Keyboard::isKeyPressed(SDLK_KP_6))
    {
        movement.x += 1.f;
    }
    if (cro::Keyboard::isKeyPressed(SDLK_KP_2))
    {
        movement.y -= 1.f;
    }
    if (cro::Keyboard::isKeyPressed(SDLK_KP_8))
    {
        movement.y += 1.f;
    }
    if (glm::length2(movement) > 1)
    {
        movement = glm::normalize(movement);
    }
    m_vertEnt.getComponent<cro::Transform>().move(movement * dt);

    m_gameScene.simulate(dt);
    m_uiScene.simulate(dt);
    return true;
}

void PinballGameState::render()
{
    m_gameScene.render();

    glEnable(GL_PROGRAM_POINT_SIZE);
    m_uiScene.render();
    glDisable(GL_PROGRAM_POINT_SIZE);
}

//private
void PinballGameState::addSystems()
{
    auto& mb = getContext().appInstance.getMessageBus();
    //TODO if we want to render 3D move the pinball
    //system to the Game scene
    SCENE.addSystem<PinballSystem>(mb)->createTable();

    m_gameScene.addSystem<cro::CallbackSystem>(mb);
    m_gameScene.addSystem<cro::CameraSystem>(mb);
    m_gameScene.addSystem<cro::ModelRenderer>(mb);


    m_uiScene.addSystem<cro::CallbackSystem>(mb);
    m_uiScene.addSystem<cro::SpriteSystem2D>(mb);
    m_uiScene.addSystem<cro::CameraSystem>(mb);
    m_uiScene.addSystem<cro::RenderSystem2D>(mb);
}

void PinballGameState::loadAssets()
{
    m_gameScene.setCloudmap("assets/skybox/overcast/cubemap.ccm");
    m_gameScene.enableSkybox();
    m_gameScene.setSkyboxColours(cro::Colour::Blue, cro::Colour(0xfff8e1ff), cro::Colour(0x6b6f72ff));

    registerWindow([this]() 
        {
            ImGui::Begin("Skybox");
            static float amt = 0.f;
            if (ImGui::SliderFloat("Clouds", &amt, 0.f, 1.f))
            {
                amt = std::clamp(amt, 0.f, 1.f);
                m_gameScene.setCloudmapAmount(amt);
            }

            ImGui::End();
        });

    const auto resize = 
        [](cro::Camera& c)
        {
            const glm::vec2 winSize = cro::App::getWindow().getSize();
            c.setPerspective(70.f * cro::Util::Const::degToRad, winSize.x / winSize.y, 0.01f, 10.f);
        };

    auto& cam = m_gameScene.getActiveCamera().getComponent<cro::Camera>();
    cam.resizeCallback = resize;
    resize(cam);
}

void PinballGameState::createScene()
{
    //table border
    auto entity = SCENE.createEntity();
    entity.addComponent<cro::Transform>().setOrigin(TableSize / 2.f);
    entity.addComponent<cro::Drawable2D>().setVertexData(cro::Shape::rectangle(TableSize, cro::Colour::Green));
    entity.getComponent<cro::Drawable2D>().setPrimitiveType(GL_LINE_STRIP);


    const auto halfBox = 
        [](glm::vec2 halfSize)
        {
            std::vector<cro::Vertex2D> ret;
            ret.emplace_back(glm::vec2(-halfSize.x, halfSize.y), cro::Colour::Red);
            ret.emplace_back(halfSize, cro::Colour::Red);
            ret.emplace_back(glm::vec2(halfSize.x, -halfSize.y), cro::Colour::Red);
            ret.emplace_back(-halfSize, cro::Colour::Red);

            ret.push_back(ret.front());
            return ret;
        };

    const auto arcSeg =
        [this, &halfBox](glm::vec2 pos, float rotation)
        {
            auto entity = SCENE.createEntity();
            entity.addComponent<cro::Transform>().setPosition(pos);
            entity.getComponent<cro::Transform>().setRotation(rotation);
            entity.addComponent<cro::Drawable2D>().setVertexData(halfBox(ArcSegmentSize));
            entity.getComponent<cro::Drawable2D>().setPrimitiveType(GL_LINE_STRIP);
        };

    const auto capsule =
        [this](glm::vec2 pos0, glm::vec2 pos1, float rad)
        {
            auto circle0 = cro::Shape::circle(rad, cro::Colour::Magenta);
            for (auto& v : circle0)
            {
                v.position += pos0;
            }

            auto circle1 = cro::Shape::circle(rad, cro::Colour::Magenta);
            for (auto& v : circle1)
            {
                v.position += pos1;
            }

            circle0.insert(circle0.end(), circle1.begin(), circle1.end());
            return circle0;
        };

    ////walls
    //for (const auto& [pos, size] : WallPosSize)
    //{
    //    entity = SCENE.createEntity();
    //    entity.addComponent<cro::Transform>().setPosition(pos);
    //    entity.addComponent<cro::Drawable2D>().setVertexData(halfBox(size));
    //    entity.getComponent<cro::Drawable2D>().setPrimitiveType(GL_LINE_STRIP);
    //}


    //table arc
    entity = SCENE.createEntity();
    entity.addComponent<cro::Transform>();
    entity.addComponent<cro::Drawable2D>().setPrimitiveType(GL_LINE_STRIP);
    
    const auto arc = getArc();
    std::vector<cro::Vertex2D> verts;
    for (const auto& p : arc)
    {
        verts.emplace_back(p, cro::Colour::Green);
    }

    entity.getComponent<cro::Drawable2D>().setVertexData(verts);


    //channel wall
    entity = SCENE.createEntity();
    entity.addComponent<cro::Transform>().setPosition(ChannelWallPos);
    entity.addComponent<cro::Drawable2D>().setVertexData(halfBox(ChannelWallSize));
    entity.getComponent<cro::Drawable2D>().setPrimitiveType(GL_LINE_STRIP);


    //bottom funnel
    entity = SCENE.createEntity();
    entity.addComponent<cro::Transform>().setPosition(FunnelLeftPos);
    entity.addComponent<cro::Drawable2D>().setPrimitiveType(GL_LINE_STRIP);
    entity.getComponent<cro::Drawable2D>().setVertexData({
        cro::Vertex2D(glm::vec2(0.f), cro::Colour::Red),
        cro::Vertex2D(glm::vec2(FunnelSize.x, 0.f), cro::Colour::Red),
        cro::Vertex2D(glm::vec2(0.f, FunnelSize.y), cro::Colour::Red),
        cro::Vertex2D(glm::vec2(0.f), cro::Colour::Red),
        });

    entity = SCENE.createEntity();
    entity.addComponent<cro::Transform>().setPosition(FunnelRightPos);
    entity.addComponent<cro::Drawable2D>().setPrimitiveType(GL_LINE_STRIP);
    entity.getComponent<cro::Drawable2D>().setVertexData({
        cro::Vertex2D(glm::vec2(0.f), cro::Colour::Red),
        cro::Vertex2D(glm::vec2(FunnelSize.x, 0.f), cro::Colour::Red),
        cro::Vertex2D(FunnelSize, cro::Colour::Red),
        cro::Vertex2D(glm::vec2(0.f), cro::Colour::Red),
        });


    //ramp on the left
    verts.clear();
    for (const auto& p : RampPoints)
    {
        verts.emplace_back(p, cro::Colour::Red);
    }
    entity = SCENE.createEntity();
    entity.addComponent<cro::Transform>();
    entity.addComponent<cro::Drawable2D>().setPrimitiveType(GL_LINE_STRIP);
    entity.getComponent<cro::Drawable2D>().setVertexData(verts);



    //bumpers
    verts.clear();
    for (const auto p : BumperPoints)
    {
        verts.emplace_back(p, cro::Colour::Blue);
    }
    verts.push_back(verts.front());

    entity = SCENE.createEntity();
    entity.addComponent<cro::Transform>();
    entity.addComponent<cro::Drawable2D>().setPrimitiveType(GL_LINE_STRIP);
    entity.getComponent<cro::Drawable2D>().setVertexData(verts);

    std::reverse(verts.begin(), verts.end());
    for (auto& p : verts)
    {
        p.position.x *= -1.f;
        p.position.x -= ((TableSize.x / 2.f) - PlayAreaCentre) * 2.f;
    }
    entity = SCENE.createEntity();
    entity.addComponent<cro::Transform>();
    entity.addComponent<cro::Drawable2D>().setPrimitiveType(GL_LINE_STRIP);
    entity.getComponent<cro::Drawable2D>().setVertexData(verts);



    //flipper chute
    entity = SCENE.createEntity();
    entity.addComponent<cro::Transform>().setPosition(FlipperChutePosLarge);
    entity.getComponent<cro::Transform>().setRotation(FlipperChuteLargeRotation);
    entity.addComponent<cro::Drawable2D>().setVertexData(halfBox(FlipperChuteSizeLarge / 2.f));
    entity.getComponent<cro::Drawable2D>().setPrimitiveType(GL_LINE_STRIP);


    auto flippedPos = FlipperChutePosLarge;
    flippedPos.x *= -1.f;
    flippedPos.x -= ((TableSize.x / 2.f) - PlayAreaCentre) * 2.f;

    entity = SCENE.createEntity();
    entity.addComponent<cro::Transform>().setPosition(flippedPos);
    entity.getComponent<cro::Transform>().setRotation(-FlipperChuteLargeRotation);
    entity.addComponent<cro::Drawable2D>().setVertexData(halfBox(FlipperChuteSizeLarge / 2.f));
    entity.getComponent<cro::Drawable2D>().setPrimitiveType(GL_LINE_STRIP);




    entity = SCENE.createEntity();
    entity.addComponent<cro::Transform>().setPosition(FlipperChutePosSmall);
    entity.addComponent<cro::Drawable2D>().setVertexData(halfBox(FlipperChuteSizeSmall / 2.f));
    entity.getComponent<cro::Drawable2D>().setPrimitiveType(GL_LINE_STRIP);


    flippedPos = FlipperChutePosSmall;
    flippedPos.x *= -1.f;
    flippedPos.x -= ((TableSize.x / 2.f) - PlayAreaCentre) * 2.f;

    entity = SCENE.createEntity();
    entity.addComponent<cro::Transform>().setPosition(flippedPos);
    entity.addComponent<cro::Drawable2D>().setVertexData(halfBox(FlipperChuteSizeSmall / 2.f));
    entity.getComponent<cro::Drawable2D>().setPrimitiveType(GL_LINE_STRIP);




    //flippers
    const auto flipperFunc = 
        [](cro::Entity e, float)
        {
            const auto& body = e.getComponent<cro::Callback>().getUserData<b2BodyId>();
            const b2Rot rotation = b2Body_GetRotation(body);
            const auto rads = b2Rot_GetAngle(rotation);
            e.getComponent<cro::Transform>().setRotation(rads);

            const b2Vec2 position = b2Body_GetPosition(body);
            e.getComponent<cro::Transform>().setPosition({ position.x, position.y });
        };

    entity = SCENE.createEntity();
    entity.addComponent<cro::Transform>();
    entity.addComponent<cro::Drawable2D>().setVertexData(capsule({0.f, 0.f},{FlipperLength, 0.f}, FlipperRadius));
    entity.getComponent<cro::Drawable2D>().setPrimitiveType(GL_LINE_STRIP);
    entity.addComponent<cro::Callback>().active = true;
    entity.getComponent<cro::Callback>().setUserData<b2BodyId>(SCENE.getSystem<PinballSystem>()->flipperLeftBody);
    entity.getComponent<cro::Callback>().function = flipperFunc;
        
    entity = SCENE.createEntity();
    entity.addComponent<cro::Transform>();
    entity.addComponent<cro::Drawable2D>().setVertexData(capsule({ 0.f, 0.f }, { FlipperLength, 0.f }, FlipperRadius));
    entity.getComponent<cro::Drawable2D>().setPrimitiveType(GL_LINE_STRIP);
    entity.addComponent<cro::Callback>().active = true;
    entity.getComponent<cro::Callback>().setUserData<b2BodyId>(SCENE.getSystem<PinballSystem>()->flipperRightBody);
    entity.getComponent<cro::Callback>().function = flipperFunc;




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

void PinballGameState::createUI()
{
    //camera has 0,0 at centre of screen
    //TODO change this when we move to 3D rendering
    auto resize = [](cro::Camera& cam)
    {
        const float height = TableSize.y + 0.1f;
        glm::vec2 size(cro::App::getWindow().getSize());
        size.x *= height / size.y; //scale vertical height to that of the table
        size.y = height;

        cam.viewport = {0.f, 0.f, 1.f, 1.f};
        cam.setOrthographic(-size.x / 2.f, size.x / 2.f, -size.y / 2.f, size.y / 2.f, -0.1f, 10.f);
    };

    auto& cam = m_uiScene.getActiveCamera().getComponent<cro::Camera>();
    cam.resizeCallback = resize;
    resize(cam);

    m_uiScene.getActiveCamera().getComponent<cro::Transform>().setPosition({ TableSize.x / 2.f, 0.f, 0.f });




    //stuff for wrapping vertices - note we're using metres as units *sigh*
    auto entity = m_uiScene.createEntity();
    entity.addComponent<cro::Transform>();// .setPosition({ 300.f, 300.f });
    entity.addComponent<cro::Drawable2D>().setPrimitiveType(GL_LINES);
    entity.getComponent<cro::Drawable2D>().setVertexData({
        cro::Vertex2D(glm::vec2(0.f, 0.1f), cro::Colour::Yellow),
        cro::Vertex2D(glm::vec2(0.f, -0.1f), cro::Colour::Yellow),
        cro::Vertex2D(glm::vec2(-0.1f, 0.f), cro::Colour::Yellow),
        cro::Vertex2D(glm::vec2(0.1f, 0.f), cro::Colour::Yellow),
        });
    m_vertEnt = entity;


    const std::string vertShader =
R"(
uniform mat4 u_worldMatrix;
uniform mat4 u_viewProjectionMatrix;

ATTRIBUTE vec2 a_position;
ATTRIBUTE MED vec2 a_texCoord0;
ATTRIBUTE LOW vec4 a_colour;

VARYING_OUT LOW vec4 v_colour;

const vec2 MinBounds = vec2(-0.25);
const vec2 MaxBounds = vec2(0.25);

void main()
{
    vec3 txPos = u_worldMatrix[3].xyz;

    vec2 position = a_position;
    position -= txPos.xy;

    vec2 bounds = MaxBounds - MinBounds;
    position += floor(-(position + MinBounds) / bounds) * bounds;

    gl_Position = u_viewProjectionMatrix * u_worldMatrix * vec4(position, 0.0, 1.0);
    v_colour = a_colour;
    gl_PointSize = 5.0;
}
)";

    const auto shaderID = 1000;
    m_resources.shaders.loadFromString(shaderID, vertShader, cro::RenderSystem2D::getDefaultFragmentShader());
    auto& shader = m_resources.shaders.get(shaderID);


    static constexpr std::array<float, 2U> MaxBounds = { 0.25f, 0.25f };
    static constexpr std::array<float, 2U> MinBounds = { -0.25f, -0.25f };
    const auto points = pd::PoissonDiskSampling(0.05f, MinBounds, MaxBounds);

    entity = m_uiScene.createEntity();
    entity.addComponent<cro::Transform>();// .setPosition({ 300.f, 300.f });
    entity.addComponent<cro::Drawable2D>().setPrimitiveType(GL_POINTS);
    entity.getComponent<cro::Drawable2D>().setShader(&shader);

    std::vector<cro::Vertex2D> verts;// (points.size());
    for (auto i = 0u; i < points.size(); ++i)
    {
        const auto pos = glm::vec2(points[i][0], points[i][1]);
        //if (glm::length(pos) < 0.25f)
        {
            verts.emplace_back(pos, cro::Colour::Cyan);
        }
    }
    entity.getComponent<cro::Drawable2D>().setVertexData(verts);

    m_vertEnt.getComponent<cro::Transform>().addChild(entity.getComponent<cro::Transform>());
}

void PinballGameState::spawnBall()
{
    auto entity = SCENE.createEntity();
    entity.addComponent<cro::Transform>().setPosition(PinballSpawn);
    entity.addComponent<cro::Drawable2D>().setVertexData(cro::Shape::circle(PinballRadius, cro::Colour::Magenta));
    entity.getComponent<cro::Drawable2D>().getVertexData().emplace_back(glm::vec2(0.f), cro::Colour::Magenta);
    entity.getComponent<cro::Drawable2D>().setPrimitiveType(GL_LINE_STRIP);
    entity.addComponent<Pinball>();
}