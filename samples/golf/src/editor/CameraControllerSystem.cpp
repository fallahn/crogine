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
#include "EditorConsts.hpp"
#include "SharedProjectData.hpp"

#include <crogine/ecs/components/Transform.hpp>
#include <crogine/detail/glm/gtx/norm.hpp>

namespace
{
    constexpr float MaxSprintMultiplier = 15.f;

    //TODO this is duplicated from FpsCameraSystem AND
    //shouldn't be static...
    struct RollingAvg final
    {
        static constexpr std::size_t AvgSize = 3;
        std::array<float, AvgSize> vals = {};

        std::int32_t idx = 0;
        float total = 0.f;

        RollingAvg()
        {
            std::fill(vals.begin(), vals.end(), 0.f);
        }

        float getAvg()
        {
            total += vals[idx];
            auto retVal = total / AvgSize;


            idx = (idx + 1) % AvgSize;
            total -= vals[idx];
            vals[idx] = 0;

            return retVal;
        }

        void addValue(std::int8_t v)
        {
            vals[idx] += v;
        }
    };
    RollingAvg xAvg;
    RollingAvg yAvg;
}

CameraControllerSystem::CameraControllerSystem(cro::MessageBus& mb, const EditorSettings& es, cro::Box bounds)
    : cro::System(mb, typeid(CameraControllerSystem)),
    m_editorSettings    (es),
    m_clampBounds       (bounds),
    m_sprintMultiplier  (1.f),
    m_forwardAmount     (1.f),
    m_sideAmount        (1.f),
    m_upAmount          (1.f)
{
    requireComponent<CameraController>();
    requireComponent<cro::Transform>();
}

//public
void CameraControllerSystem::handleEvent(const cro::Event& evt)
{
    switch (evt.type)
    {
    default: break;
    case SDL_EVENT_KEY_DOWN:
        switch (evt.key.scancode)
        {
        default: break;
        case SDL_SCANCODE_W:
        case SDL_SCANCODE_UP:
            //actually forward...
            m_input.buttonFlags |= Input::Forward;
            break;
        case SDL_SCANCODE_S:
        case SDL_SCANCODE_DOWN:
            //actually backward...
            m_input.buttonFlags |= Input::Backward;
            break;
        case SDL_SCANCODE_A:
        case SDL_SCANCODE_LEFT:
            m_input.buttonFlags |= Input::Left;
            break;
        case SDL_SCANCODE_D:
        case SDL_SCANCODE_RIGHT:
            m_input.buttonFlags |= Input::Right;
            break;
        case SDL_SCANCODE_Q:
        case SDL_SCANCODE_SPACE:
            //actually up...
            m_input.buttonFlags |= Input::Up;
            break;
        case SDL_SCANCODE_E:
        case SDL_SCANCODE_LCTRL:
            //actually down
            m_input.buttonFlags |= Input::Down;
            break;
        }
        /*else if (evt.key.scancode == m_sharedData.inputBinding.scancodes[InputBinding::NextClub])
        {
            m_input.buttonFlags |= Input::ZoomIn;
        }
        else if (evt.key.scancode == m_sharedData.inputBinding.scancodes[InputBinding::PrevClub])
        {
            m_input.buttonFlags |= Input::ZoomOut;
        }*/

        break;
    case SDL_EVENT_KEY_UP:
        switch (evt.key.scancode)
        {
        default: break;
        case SDL_SCANCODE_W:
        case SDL_SCANCODE_UP:
            //actually forward...
            m_input.buttonFlags &= ~Input::Forward;
            break;
        case SDL_SCANCODE_S:
        case SDL_SCANCODE_DOWN:
            //actually backward...
            m_input.buttonFlags &= ~Input::Backward;
            break;
        case SDL_SCANCODE_A:
        case SDL_SCANCODE_LEFT:
            m_input.buttonFlags &= ~Input::Left;
            break;
        case SDL_SCANCODE_D:
        case SDL_SCANCODE_RIGHT:
            m_input.buttonFlags &= ~Input::Right;
            break;
        case SDL_SCANCODE_Q:
        case SDL_SCANCODE_SPACE:
            //actually up...
            m_input.buttonFlags &= ~Input::Up;
            break;
        case SDL_SCANCODE_E:
        case SDL_SCANCODE_LCTRL:
            //actually down
            m_input.buttonFlags &= ~Input::Down;
            break;
        }

        /*else if (evt.key.scancode == m_sharedData.inputBinding.scancodes[InputBinding::NextClub])
        {
            m_input.buttonFlags &= ~Input::ZoomIn;
        }
        else if (evt.key.scancode == m_sharedData.inputBinding.scancodes[InputBinding::PrevClub])
        {
            m_input.buttonFlags &= ~Input::ZoomOut;
        }*/

        if (evt.key.key == SDLK_LSHIFT
            || evt.key.key == SDLK_RSHIFT)
        {
            if (m_input.buttonFlags & Input::Sprint)
            {
                m_input.buttonFlags &= ~Input::Sprint;
            }
            else
            {
                m_input.buttonFlags |= Input::Sprint;
            }
        }
        break;
    case SDL_EVENT_MOUSE_MOTION:
        m_input.xMove += evt.motion.xrel;
        m_input.yMove += evt.motion.yrel;

        xAvg.addValue(evt.motion.xrel);
        yAvg.addValue(evt.motion.yrel);
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        //if user lets go of mouse reset all input
        if (evt.button.button == SDL_BUTTON_RIGHT)
        {
            m_input.buttonFlags = 0;
        }
        break;
    /*case SDL_EVENT_MOUSE_WHEEL:
        m_input.wheel = evt.wheel.y * WheelZoomMultiplier;
        break;*/
    }
}

void CameraControllerSystem::process(float dt)
{
    for (auto entity : getEntities())
    {
        auto& controller = entity.getComponent<CameraController>();
        if (controller.active)
        {
            {
                //check zoom buttons - we need to do this first so we can create a zoom speed multiplier for cam rotation
                /*float zoom = 0.f;
                if ((m_input.buttonFlags & Input::ZoomIn)
                    || m_input.wheel > 0)
                {
                    zoom = dt * std::max(1, m_input.wheel);
                }
                else if ((m_input.buttonFlags & Input::ZoomOut)
                    || m_input.wheel < 0)
                {
                    zoom = -dt * std::max(1, std::abs(m_input.wheel));
                }
                m_input.wheel = 0;

                if (zoom)
                {
                    controller.zoomProgress = std::clamp(controller.zoomProgress + zoom, 0.f, 1.f);
                    controller.fov = glm::mix(FpsCamera::MinZoom, FpsCamera::MaxZoom, cro::Util::Easing::easeOutExpo(cro::Util::Easing::easeInQuad(controller.zoomProgress)));
                    entity.getComponent<cro::Camera>().resizeCallback(entity.getComponent<cro::Camera>());
                }
                float zoomSpeed = 1.f - controller.zoomProgress;
                zoomSpeed = 0.2f + (0.8f * zoomSpeed);*/

                auto& tx = entity.getComponent<cro::Transform>();

                //do mouselook if there's any recorded movement
                auto yMove = -yAvg.getAvg(); //this makes sure to reset and increment the current frame
                auto xMove = -xAvg.getAvg();

                if (m_input.xMove + m_input.yMove != 0)
                {
                    static constexpr float MoveScale = 0.002f;
                    float pitchMove = yMove * MoveScale * m_editorSettings.mouseSpeed;//* zoomSpeed;
                    pitchMove *= m_editorSettings.invertY;

                    float yawMove = xMove * MoveScale * m_editorSettings.mouseSpeed;//* zoomSpeed;
                    yawMove *= m_editorSettings.invertX;

                    m_input.xMove = m_input.yMove = 0;

                    //clamp pitch
                    float newPitch = controller.cameraPitch + pitchMove;

                    if (newPitch > CameraController::MaxPitch)
                    {
                        pitchMove -= (newPitch - CameraController::MaxPitch);
                        controller.cameraPitch = CameraController::MaxPitch;
                    }
                    else if (newPitch < -CameraController::MaxPitch)
                    {
                        pitchMove -= (newPitch + CameraController::MaxPitch);
                        controller.cameraPitch = -CameraController::MaxPitch;
                    }
                    else
                    {
                        controller.cameraPitch = newPitch;
                    }

                    //we need to clamp this to TAU (or ideally +- PI) else more than one rotation
                    //introduces very visible jitter

                    controller.cameraYaw += yawMove;
                    if (controller.cameraYaw < -cro::Util::Const::PI)
                    {
                        controller.cameraYaw += cro::Util::Const::TAU;
                    }
                    else if (controller.cameraYaw > cro::Util::Const::PI)
                    {
                        controller.cameraYaw -= cro::Util::Const::TAU;
                    }

                    glm::quat pitch = glm::rotate(glm::quat(1.f, 0.f, 0.f, 0.f), pitchMove, glm::vec3(1.f, 0.f, 0.f));
                    glm::quat yaw = glm::rotate(glm::quat(1.f, 0.f, 0.f, 0.f), yawMove, glm::vec3(0.f, 1.f, 0.f));

                    auto rotation = tx.getRotation();
                    rotation = yaw * rotation * pitch;
                    tx.setRotation(rotation);
                }

                //walking speed in metres per second
                float moveSpeed = controller.moveSpeed * dt;

                if (m_input.buttonFlags & Input::Flags::Walk)
                {
                    moveSpeed *= 0.05f;
                }



                //move in the direction we're facing
                auto forwardVector = tx.getForwardVector() * m_forwardAmount;
                auto rightVector = tx.getRightVector() * m_sideAmount;// *zoomSpeed;
                glm::vec3 movement(0.f);

                if (m_input.buttonFlags & Input::Forward)
                {
                    movement += forwardVector;
                }
                if (m_input.buttonFlags & Input::Backward)
                {
                    movement -= forwardVector;
                }

                if (m_input.buttonFlags & Input::Left)
                {
                    movement -= rightVector;
                }
                if (m_input.buttonFlags & Input::Right)
                {
                    movement += rightVector;
                }


                auto vMovement = glm::vec3(0.f);
                if (m_input.buttonFlags & Input::Up)
                {
                    vMovement += cro::Transform::Y_AXIS;
                }
                if (m_input.buttonFlags & Input::Down)
                {
                    vMovement -= cro::Transform::Y_AXIS;
                }

                //apply acceleration if *any* movement
                if (glm::length2(movement + vMovement) != 0)
                {
                    static constexpr float SprintAcceleration = 25.f;
                    //smooth sprint multiplier
                    if (m_input.buttonFlags & Input::Sprint)
                    {
                        m_sprintMultiplier = std::min(MaxSprintMultiplier, m_sprintMultiplier + (dt * SprintAcceleration));
                    }
                    else
                    {
                        m_sprintMultiplier = std::max(1.f, m_sprintMultiplier - ((dt * SprintAcceleration) * 3.f));
                    }
                }
                else
                {
                    m_sprintMultiplier = 1.f;
                }


                if (glm::length2(movement) != 0)
                {
                    movement = glm::normalize(movement) * moveSpeed * m_sprintMultiplier;
                    tx.move(movement);
                }

                if (glm::length2(vMovement) != 0)
                {
                    tx.move(vMovement * moveSpeed * m_upAmount * m_sprintMultiplier);
                }

                //clamp within the map
                auto pos = tx.getPosition();

                pos.x = std::clamp(pos.x, m_clampBounds[0].x, m_clampBounds[1].x);
                pos.y = std::clamp(pos.y, m_clampBounds[0].y, m_clampBounds[1].y);
                pos.z = std::clamp(pos.z, m_clampBounds[0].z, m_clampBounds[1].z);
                tx.setPosition(pos);
            }
        }
    }
}