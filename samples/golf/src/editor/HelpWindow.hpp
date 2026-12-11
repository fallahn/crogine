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

#include "../PlayerGuide.hpp"

#include <crogine/graphics/TextureResource.hpp>

#include <array>
#include <cstdint>
#include <filesystem>

class HelpWindow final
{
public:
    HelpWindow();
    
    void draw();

    struct TabIndex final
    {
        enum
        {
            CourseEditor, BillboardEditor,
            TreesetEditor, SkyboxEditor,
            HoleEditor,

            None
        };
    };
    void show(std::int32_t tabIndex);

private:
    std::array<std::vector<pg::Item>, TabIndex::None> m_tabItems = {};
    cro::TextureResource m_textures;
    std::int32_t m_tabIndex;
    bool m_visible;

    void drawTab(std::int32_t index);

    void readFile(const std::filesystem::path&, std::int32_t idx);
};
