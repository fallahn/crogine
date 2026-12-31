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

#include <crogine/core/App.hpp>
#include <crogine/gui/detail/imgui.h>
#include <crogine/detail/glm/vec3.hpp>

static constexpr float MinPreviewFOV = 10.f;
static constexpr float MaxPreviewFOV = 90.f;

static constexpr std::size_t MaxProjectNameChars = 128; //maxmimum number of chars for the project name
static constexpr std::size_t MaxDescChar = 34; //maximum chars for title / desription strings
static constexpr float ToolBarHeight = 19.f; //menu bar size at top of windows
static constexpr float InfoBarHeight = 32.f; //height of the last console output
static constexpr float CameraBarHeight = 30.f; //height of the camera selection tab bar
static constexpr float ProjectPanelWidth = 300.f; //project properties panel
static constexpr std::size_t MaxAudioFileSize = 1000000;

static constexpr std::uint32_t TerrainX = 30u;
static constexpr std::uint32_t TerrainY = 30u;
static constexpr std::size_t MaxTreesets = 4;

static constexpr float SkyboxExtents = 10.f; //this is +/-
static constexpr float MaxSkyboxScale = 3.f;

static inline float getBrowserHeight(float windowHeight)
{
    return std::floor(windowHeight * 0.24f);
}

namespace cro
{
    class Scene;
}

struct LensFlareData final
{
    glm::vec3 position = glm::vec3(0.f);
    glm::vec2 targetSize = glm::vec2(0.f); //render target size
    bool visible = false;
};

struct LensFlareCallback final
{
    LensFlareCallback(cro::Scene& s, std::uint32_t sh, std::int32_t u) 
        : skyScene(s), shaderID(sh), positionUniform(u) {}

    cro::Scene& skyScene;
    std::uint32_t shaderID = 0u;
    std::int32_t positionUniform = -1;
    void operator()(cro::Entity, float);
};