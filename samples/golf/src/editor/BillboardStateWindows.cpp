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

#include "BillboardState.hpp"
#include "EditorUtils.hpp"

#include <crogine/core/App.hpp>

void BillboardState::drawMenuBar()
{
    if (ImGui::BeginMainMenuBar())
    {
        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem("Save", "Ctrl+S"))
            {
                saveFiles();
            }

            if (ImGui::MenuItem("Return To Main Window", "Ctrl+W"))
            {
                confirmAndSave();
            }
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }
}

void BillboardState::drawSidePanel()
{
    const auto WindowSize = glm::vec2(cro::App::getWindow().getSize());
    const auto PanelSize = ImVec2(ProjectPanelWidth, WindowSize.y - ToolBarSize - InfoBarHeight);
    const auto PanelPos = ImVec2(0.f, ToolBarSize + InfoBarHeight);

    ImGui::SetNextWindowPos(PanelPos);
    ImGui::SetNextWindowSize(PanelSize);

    ImGui::Begin("BillboardProperties", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);
    ImGui::BeginTabBar("##tabs");
    if (ImGui::BeginTabItem("Regular"))
    {
        drawPanelDetails(m_sprites);
        ImGui::EndTabItem();
    }
    if (ImGui::BeginTabItem("Classic"))
    {
        drawPanelDetails(m_spritesLow);
        ImGui::EndTabItem();
    }
    ImGui::EndTabBar();
    ImGui::End();
}

void BillboardState::drawPanelDetails(SpriteDetails& sprites)
{
    ImGui::Text("Sprites");
    if (ImGui::BeginListBox("##sprites", { -1.f, 0.f }))
    {
        for (auto i = 0u; i < sprites.sprites.size(); ++i)
        {
            if (ImGui::Selectable(sprites.sprites[i].getName().c_str(), i == sprites.selectedIndex))
            {
                sprites.selectedIndex = i;
            }
        }

        ImGui::EndListBox();
    }

    //TODO texture preview of cropped area
    //TODO checkbox to reset the wind colour to none
    //TODO manual input for bounds coords?
}