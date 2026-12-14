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

#include <crogine/gui/detail/imgui.h>

#include <crogine/core/App.hpp>

static constexpr float MinPreviewFOV = 10.f;
static constexpr float MaxPreviewFOV = 90.f;

static constexpr std::size_t MaxProjectNameChars = 128; //maxmimum number of chars for the project name
static constexpr std::size_t MaxDescChar = 34; //maximum chars for title / desription strings
static constexpr float ToolBarSize = 19.f; //menu bar size at top of windows
static constexpr float InfoBarHeight = 32.f;
static constexpr float ProjectPanelWidth = 300.f; //project properties panel
static constexpr std::size_t MaxAudioFileSize = 1000000;

static constexpr std::uint32_t TerrainX = 30u;
static constexpr std::uint32_t TerrainY = 30u;
static constexpr std::size_t MaxTreesets = 4;

static constexpr float SkyboxExtents = 10.f; //this is +/-