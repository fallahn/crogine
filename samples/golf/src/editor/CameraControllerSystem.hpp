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

#pragma once

#include <crogine/ecs/System.hpp>
#include <crogine/graphics/BoundingBox.hpp>

#include <crogine/detail/glm/gtc/quaternion.hpp>
#include <crogine/detail/glm/vec3.hpp>

#include <crogine/util/Constants.hpp>


//TODO this is duplicated from FpsCameraSystem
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

struct CameraController final
{
    static constexpr float MaxPitch = 1.4f;

    float cameraPitch = 0.f; //used to clamp camera
    float cameraYaw = 0.f; //used to calc forward vector

    float moveSpeed = 5.f; //units per second

    bool active = false;

    //call this to correct the internal pitch value
    //if manually setting orientation
    void correctPitch(const glm::quat rot)
    {
        static constexpr std::int32_t MaxIter = 6;

        auto pitch = glm::eulerAngles(rot).x;
        std::int32_t i = 0; //escape counter
        while (pitch > MaxPitch
            && i++ < MaxIter)
        {
            pitch -= cro::Util::Const::PI;
        }
        i = 0;
        while (pitch < -MaxPitch
            && i++ < MaxIter)
        {
            pitch += cro::Util::Const::PI;
        }
        cameraPitch = std::clamp(pitch, -MaxPitch, MaxPitch);
    }
};

struct EditorSettings;
class CameraControllerSystem final : public cro::System
{
public:
    CameraControllerSystem(cro::MessageBus&, const EditorSettings&, cro::Box clampBounds);

    void handleEvent(const cro::Event&);

    void process(float) override;

private:
    const EditorSettings& m_editorSettings;
    cro::Box m_clampBounds;

    struct Input final
    {
        enum Flags
        {
            Forward    = 0x1,
            Backward   = 0x2,
            Left       = 0x4,
            Right      = 0x8,
            LeftMouse  = 0x10,
            RightMouse = 0x20,
            Down       = 0x40,
            Up         = 0x80,
            ZoomIn     = 0x100,
            ZoomOut    = 0x200,
            Sprint     = 0x400,
            Walk       = 0x800,
        };

        RollingAvg xAvg;
        RollingAvg yAvg;

        std::int32_t wheel = 0;
        std::uint16_t buttonFlags = 0;
        std::uint16_t prevStick = 0; //previous flags used by left thumb stick
        std::int8_t xMove = 0;
        std::int8_t yMove = 0;
    }m_input;

    float m_sprintMultiplier;

    float m_forwardAmount;
    float m_sideAmount;
    float m_upAmount;
};