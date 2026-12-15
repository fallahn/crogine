/*-----------------------------------------------------------------------

Matt Marchant 2017 - 2026
http://trederia.blogspot.com

crogine - Zlib license.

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

#ifdef _MSC_VER
#define NOMINMAX
#endif //_MSC_VER

#include "Constants.hpp"
#include <crogine/util/Spline.hpp>
#include <crogine/detail/Assert.hpp>
#include <crogine/detail/glm/gtx/norm.hpp>

#include <algorithm>
#include <type_traits>

namespace cro::Util::Maths
{
    template <typename T>
    T clamp(T value, T min, T max)
    {
        static_assert(std::is_trivial<T>::value, "Only available on POD");
        return std::min(max, std::max(min, value));
    }

    /*!
    \brief finds the shortest rotation, in radians, between the given start and end angles
    */
    static inline float shortestRotation(float start, float end)
    {
        float diff = end - start;
        if (diff > Const::PI) diff -= Const::TAU;
        else if (diff < -Const::PI) diff += Const::TAU;
        return diff;
    }

    /*!
    \brief Returns the normalised sign of the given value
    \param an int convertible value
    \returns -1 if the given value is negative, 1 if it is positive or 0
    if it has no value.
    */
    template <typename T>
    constexpr std::int32_t sgn(T val)
    {
        static_assert(std::is_convertible<T, std::int32_t>::value);
        return (T(0) < val) - (val < T(0));
    }


    /*!
    \brief Smoothly interpolate two vectors over the given time
    from Game Programming Gems 4 Chapter 1.10
    \param src The current value to start from
    \param dest The value to interpolate towards
    \param currVel The current velocity, to be kept between frames
    \param smoothTime The target amount of time to take to interpolate
    \param dt Current frame time
    \param maxSpeed Maximum velocity of movement
    */
    template <typename T>
    T smoothDamp(T src, T dst, T& currVel, float smoothTime, float dt, float maxSpeed = std::numeric_limits<float>::max())
    {
        smoothTime = std::max(0.0001f, smoothTime);
        const float omega = 2.f / smoothTime;
        const float x = omega * dt;
        const float exp = 1.f / (1.f + x + 0.48f * x * x + 0.235f * x * x * x);

        T diff = src - dst;
        //const T originalDst = dst;

        //clamp maximum speed - a bit of a fudge here depending
        //if T is float or a vector
        const float maxDiff = maxSpeed * smoothTime;

        if constexpr (std::is_same<T, float>::value)
        {
            diff = std::clamp(diff, -maxDiff, maxDiff);
        }
        else
        {
            const float maxDiff2 = maxDiff * maxDiff;
            float len2 = glm::length2(diff);
            if (len2 > maxDiff2)
            {
                auto len = glm::sqrt(len2);
                diff /= len;
                diff *= maxDiff;
            }
        }

        dst = src - diff;

        const T temp = (currVel + (diff * omega)) * dt;
        currVel = (currVel - (temp * omega)) * exp;
        return dst + (diff + temp) * exp;
    }

    /*
    \brief Takes normalised values outside of the -1 to 1 range
    and wraps them to fit.
    */
    static inline float wrapNormal(float v)
    {
        /*const auto s = Util::Maths::sgn(v);
        const auto vs = v * s;
        return (vs - std::floor(vs)) * s;*/
        return v - std::floor(v);
    }

    /*!
    \brief Converts the given floating point value to a normalised integer
    Note that this removes any whole part and works on the truncated fraction
    */
    template <typename T>
    constexpr T normaliseTo(float v)
    {
        static_assert(std::is_trivial<T>::value, "");
        if constexpr (std::is_unsigned<T>::value)
        {
            CRO_ASSERT(v >= 0, "");
            return static_cast<T>(static_cast<float>(std::numeric_limits<T>::max()) * v);
        }
        else
        {
            const auto s = Util::Maths::sgn(v);
            const auto vs = v * s;
            v = (vs - std::floor(vs));

            return static_cast<T>(static_cast<float>(std::numeric_limits<T>::max()) * v) * s;
        }
    }

    /*!
    \brief Returns the rotation required for start to align to end.
    \param start The initial direction. Must be normalised
    \param end The desitination direction. Must be normalised
    \return a quaternion representing the orientation through which
    start must go to align with end
    */
    static inline glm::quat axisRotation(glm::vec3 start, glm::vec3 end)
    {
        const float d = glm::dot(start, end);
        glm::vec3 rotationAxis = glm::vec3(0.f);

        //checks if start / end point in near opposite directions
        if (d < -1.f + 0.001f)
        {
            rotationAxis = glm::cross(glm::vec3(0.f, 0.f, 1.f), start);
            if (glm::length2(rotationAxis) < 0.01f)
            {
                rotationAxis = glm::cross(glm::vec3(1.f, 0.f, 0.f), start);
            }
            rotationAxis = glm::normalize(rotationAxis);
            return glm::angleAxis(glm::radians(180.f), rotationAxis);
        }

        rotationAxis = glm::cross(start, end);

        const float s = std::sqrt((1.f + d) * 2.f);
        const float invs = 1.f / s;

        return { s * 0.5f, rotationAxis.x * invs, rotationAxis.y * invs, rotationAxis.z * invs };
    }
}