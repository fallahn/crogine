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

#include "HelpWindow.hpp"

#include <crogine/gui/Gui.hpp>
#include <crogine/detail/glm/mat4x4.hpp>

struct ProjectSettings final
{
    std::string name;
    std::string id;
    std::string author;

    //this is an absolute path to the project directory
    //so that it can be mounted / unmounted in the virtual FS
    std::filesystem::path workingDirectory;

    //used for console message output, updated by EditorApp
    ImVec4 messageColour = { 1.f, 1.f, 1.f, 1.f };
};

struct EditorSettings final
{
    std::filesystem::path lastSaveDirectory;
    std::filesystem::path lastLoadDirectory;

    cro::Colour backgroundColour = cro::Colour::CornflowerBlue;

    std::int32_t treeQuality = 0;
    float fov = 60.f;

    float mouseSpeed = 1.f;
    float invertX = 1.f;
    float invertY = 1.f;

    glm::mat4 skyboxCameraTransform = glm::mat4(1.f); //for 3D
    glm::vec3 skyboxPan = glm::vec3(0.f); //2D
    float skyboxZoom = 1.f;
    std::array<std::int32_t, 2u> skyboxCameraIndices = { 0,0 };

    std::filesystem::path lastSkyboxImportPath;

    bool previewNightMode = false;
    bool audioscapeChanged = true; //updated when selecting a new audioscape so we know if we need to rebuild on play
    bool audioscapePlaying = false;

    bool drawBackgroundPicker = false;
    bool drawMouseSettings = false;
    bool drawCameraSettings = false;

    bool duplicateSkyboxModels = true; //when loading skybox models from browser these are duplicated to both day and night
};

struct SharedProjectData final
{
    HelpWindow helpWindow;
    ProjectSettings projectSettings;
    EditorSettings editorSettings;
};

void applyEgaStyle();