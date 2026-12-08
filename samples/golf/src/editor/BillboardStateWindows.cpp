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

#include <crogine/ecs/components/Drawable2D.hpp>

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
        if (ImGui::BeginMenu("Help"))
        {
            if (ImGui::MenuItem("Documentation", "Ctrl+H "))
            {
                m_helpWindow.show(HelpWindow::TabIndex::BillboardEditor);
            }
            helpMarker("View documentation for this window");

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

    ImGui::Begin("BillboardProperties", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoDecoration);
    ImGui::BeginTabBar("##tabs");
    if (ImGui::BeginTabItem("Regular"))
    {
        drawPanelDetails();
        ImGui::EndTabItem();
    }
    if (ImGui::IsItemClicked())
    {
        m_activeIndex = 0;
        m_spriteDetails[0].previewNode.getComponent<cro::Transform>().setScale(glm::vec3(m_spriteDetails[0].zoomScale));
        m_spriteDetails[1].previewNode.getComponent<cro::Transform>().setScale(glm::vec3(0.f));
        selectBillboard(m_spriteDetails[0].selectedIndex);
    }
    if (m_activeIndex != 0)
    {
        toolTip("These billboards are displayed when the tree quality is set to \'low\' in Super Video Golf");
    }


    if (ImGui::BeginTabItem("Classic"))
    {
        drawPanelDetails();
        ImGui::EndTabItem();
    }
    if (ImGui::IsItemClicked())
    {
        m_activeIndex = 1;
        m_spriteDetails[0].previewNode.getComponent<cro::Transform>().setScale(glm::vec3(0.f));
        m_spriteDetails[1].previewNode.getComponent<cro::Transform>().setScale(glm::vec3(m_spriteDetails[1].zoomScale));
        selectBillboard(m_spriteDetails[1].selectedIndex);
    }
    if (m_activeIndex != 1)
    {
        toolTip("These billboards are displayed when the tree quality is set to \'classic\' in Super Video Golf");
    }
    ImGui::EndTabBar();
    ImGui::End();
}

void BillboardState::drawPanelDetails()
{
    auto& details = m_spriteDetails[m_activeIndex];

    //select texture
    ImGui::NewLine();
    if (ImGui::Button("Select Texture", { -1.f, 0.f }))
    {
        const auto path = cro::FileSystem::openFileDialogue(m_editorSettings.lastFilePath / "untitled.png", "png;jpg;bmp");
        if (!path.empty())
        {
            //TODO some sort of validation such as channel count
            std::error_code ec;
            std::filesystem::copy_file(path, details.texturePath, std::filesystem::copy_options::overwrite_existing, ec);
            if (ec)
            {
                cro::FileSystem::showMessageBox("Error", "Failed to open image file");
                LogE << ec.message() << std::endl;
            }
            else
            {
                details.texture.loadFromFile(details.texturePath);
                m_editorSettings.lastFilePath = path.parent_path();

                //for (auto& preview : details.sprites)
                //{
                //    preview.sprite.setTexture(details.texture, false);
                //    //TODO for each sprite clamp size / position to new texture size?
                //}
            }
        }
    }
    toolTip("Select a texture atlas containing all of the images used to render each of the billboard items in the list below. The treeset editor contains a billboard image exporter which can be used to create images for this atlas.");

    ImGui::NewLine();
    ImGui::Text("Billboards");
    helpMarker("Click on a billboard name to edit its properties");
    if (ImGui::BeginListBox("##sprites", { -1.f, 200.f }))
    {
        for (auto i = 0u; i < details.sprites.size(); ++i)
        {
            if (ImGui::Selectable(details.sprites[i].sprite.getName().c_str(), i == details.selectedIndex))
            {
                selectBillboard(i);
            }
            toolTip("tree01-tree04 are placed as treeset 1-4 when the tree quality is set to low, so should be made to look similar. Use the billboard exporter in the treeset editor to create images from treesets.");
        }

        ImGui::EndListBox();
    }

    ImGui::NewLine();
    ImGui::Text("Billboard Properties");
    
    auto& preview = details.sprites[m_spriteDetails[m_activeIndex].selectedIndex];
    auto& sprite = preview.sprite;
    
    //checkbox to reset the wind colour to none
    if (ImGui::Checkbox("Apply Wind", &preview.useWind))
    {
        if (preview.useWind)
        {
            sprite.setColour(SpriteColours[m_spriteDetails[m_activeIndex].selectedIndex]);
        }
        else
        {
            const cro::Colour c(1.f, 1.f, 1.f, SpriteColours[m_spriteDetails[m_activeIndex].selectedIndex].getAlpha());
            sprite.setColour(c);
        }
    }
    helpMarker("If enabled this billboard will sway in the wind");

    //manual input for bounds coords
    ImGui::NewLine();
    ImGui::Text("Bounding Box");
    helpMarker("Shift Click to place the selected bounding box on the texture atlas");
    auto bounds = sprite.getTextureRect();
    const auto texSize = glm::vec2(details.texture.getSize());
    auto intBounds = cro::IntRect(bounds);
    ImGui::SetNextItemWidth(96.f);
    if (ImGui::InputInt("Left", &intBounds.left))
    {
        //intBounds.left = std::clamp(intBounds.left, 0, static_cast<std::int32_t>(texSize.x) - (intBounds.width - 1));
        bounds = cro::FloatRect(intBounds);
        sprite.setTextureRect(bounds);
        preview.updateBounds();
    }
    helpMarker("Use the arrow keys to nudge the position of this billboard");
    ImGui::SetNextItemWidth(96.f);
    if (ImGui::InputInt("Bottom", &intBounds.bottom))
    {
        //intBounds.bottom = std::clamp(intBounds.bottom, 0, static_cast<std::int32_t>(texSize.y) - (intBounds.height - 1));
        bounds = cro::FloatRect(intBounds);
        sprite.setTextureRect(bounds);
        preview.updateBounds();
    }
    helpMarker("Use the arrow keys to nudge the position of this billboard");
    ImGui::SetNextItemWidth(96.f);
    if (ImGui::InputInt("Width", &intBounds.width))
    {
        //intBounds.width = std::clamp(intBounds.width, 0, static_cast<std::int32_t>(texSize.x) - (intBounds.left - 1));
        bounds = cro::FloatRect(intBounds);
        sprite.setTextureRect(bounds);
        preview.updateBounds();
    }
    helpMarker("Use Shift+arrow keys to nudge the size of this billboard");
    ImGui::SetNextItemWidth(96.f);
    if (ImGui::InputInt("Height", &intBounds.height))
    {
        //intBounds.height = std::clamp(intBounds.height, 0, static_cast<std::int32_t>(texSize.y) - (intBounds.bottom - 1));
        bounds = cro::FloatRect(intBounds);
        sprite.setTextureRect(bounds);
        preview.updateBounds();
    }
    helpMarker("Use Shift+arrow keys to nudge the size of this billboard");


    //texture preview of cropped area    
    ImGui::NewLine();
    ImGui::Text("Preview");

    const ImVec2 uv0(bounds.left / texSize.x, ((bounds.bottom + bounds.height) / texSize.y));
    const ImVec2 uv1((bounds.left + bounds.width) / texSize.x, (bounds.bottom / texSize.y));

    const float ratio = bounds.height / bounds.width;
    ImVec2 size(std::min(bounds.width, ProjectPanelWidth - 18.f), 0.f);
    size.y = size.x * ratio;
    
    ImGui::PushStyleColor(ImGuiCol_ChildBg, { 0.f, 0.f, 0.f, 0.2f });
    ImGui::BeginChild("##tex", ImVec2(ProjectPanelWidth - 18.f, size.y + 16.f));
    ImGui::Image(details.texture, size, uv0, uv1);
    ImGui::EndChild();
    ImGui::PopStyleColor();
}