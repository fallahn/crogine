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

#include "SkyboxState.hpp"
#include "EditorUtils.hpp"
#include "../golf/GameConsts.hpp"

#include <crogine/ecs/systems/ModelRenderer.hpp>
#include <crogine/gui/Gui.hpp>

void SkyboxState::drawMenuBar()
{
    if (ImGui::BeginMainMenuBar())
    {
        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem("Return To Main Window", "Ctrl+W"))
            {
                //confirmAndSave();
                requestStackPop();
            }

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Help"))
        {
            if (ImGui::MenuItem("Documentation", "Ctrl+H "))
            {
                m_helpWindow.show(HelpWindow::TabIndex::SkyboxEditor);
            }
            helpMarker("View documentation for this window");

            ImGui::EndMenu();
        }

        ImGui::EndMainMenuBar();
    }
}

void SkyboxState::drawPropertiesPanel()
{
    beginPropertiesPanel("SkyboxProperties");

    if (ImGui::Button("Load Skybox"))
    {
        loadSkyboxFile();
    }
    ImGui::SameLine();
    if (ImGui::Button("Save Skybox"))
    {
        saveSkyboxFile();
    }

    //hacky but should be ok if there are not too many models in
    //the skybox scene.
    std::vector<cro::Entity> items;
    for (auto e : m_gameScene.getSystem<cro::ModelRenderer>()->getEntities())
    {
        if (!e.getLabel().empty())
        {
            items.push_back(e);
        }
    }
    int k = 0;
    for (auto item : items)
    {
        ImGui::Text("%s", item.getLabel().c_str());
        ImGui::SameLine();
        std::string label = "Remove##" + std::to_string(k++);
        if (ImGui::Button(label.c_str()))
        {
            m_gameScene.destroyEntity(item);
        }
    }
    if (ImGui::Button("Add Model"))
    {
        addSkyboxModel();
    }
    ImGui::NewLine();

    auto i = 0;
    ImGui::Text("Sky Top");
    for (const auto& swatch : m_palette.getSwatches())
    {
        for (const auto& colour : swatch.colours)
        {
            ImVec4 c(colour.colour.getVec4());
            std::string label = colour.name.toAnsiString() + "##" + std::to_string(i);
            if (ImGui::ColorButton(label.c_str(), c))
            {
                m_skyTop = cro::Colour(c.x, c.y, c.z);
                m_gameScene.setSkyboxColours(SkyBottom, m_skyMid, m_skyTop);
            }

            if ((i++ % 12) != 11)
            {
                ImGui::SameLine();
            }
        }
    }
    ImGui::Separator();
    i = 120;
    ImGui::Text("Sky Bottom");
    for (const auto& swatch : m_palette.getSwatches())
    {
        for (const auto& colour : swatch.colours)
        {
            ImVec4 c(colour.colour.getVec4());
            std::string label = colour.name.toAnsiString() + "##" + std::to_string(i);
            if (ImGui::ColorButton(label.c_str(), c))
            {
                m_skyMid = cro::Colour(c.x, c.y, c.z);
                m_gameScene.setSkyboxColours(SkyBottom, m_skyMid, m_skyTop);
            }

            if ((i++ % 12) != 11)
            {
                ImGui::SameLine();
            }
        }
    }

    ImGui::End();
}