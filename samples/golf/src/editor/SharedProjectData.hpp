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


struct SharedProjectData final
{
    ProjectSettings projectSettings;
    HelpWindow helpWindow;
};