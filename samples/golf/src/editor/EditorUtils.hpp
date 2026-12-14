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

#include "EditorConsts.hpp"
#include "SharedProjectData.hpp"

#include <crogine/core/Console.hpp>
#include <crogine/graphics/Colour.hpp>
#include <crogine/gui/detail/imgui.h>

namespace
{
    std::string popupMessage;
}

static inline void showMessage(const std::string& msg)
{
    popupMessage = msg;
    ImGui::OpenPopup("show_message");
}

static inline void displayMessage()
{
    if (ImGui::BeginPopupModal(popupMessage.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        if (ImGui::Button("OK"))
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

//displays a tool tip when hovering an item
static inline void toolTip(const std::string& desc)
{
    if (ImGui::IsItemHovered())
    {
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 34.f);
        ImGui::TextUnformatted(desc.c_str());
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

//displays the tooltip but creates a ? icon to hover over
static inline void helpMarker(const std::string& desc)
{
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    toolTip(desc);
}

//sets the fixed size for modal pop-ups
static inline void setModalSizeAndPos(glm::vec2 displaySize = glm::vec2(380.f, 170.f))
{
    const auto winSize = glm::vec2(cro::App::getWindow().getSize());
    const auto displayPos = (winSize - displaySize) / 2.f;

    ImGui::SetNextWindowSize({ displaySize.x, displaySize.y });
    ImGui::SetNextWindowPos({ displayPos.x, displayPos.y });
}

static inline void drawInfoBar(ImVec4 colour)
{
    const auto winSize = glm::vec2(cro::App::getWindow().getSize());

    ImGui::SetNextWindowSize({ winSize.x, InfoBarHeight });
    ImGui::SetNextWindowPos({ 0.f, ToolBarSize });
    ImGui::Begin("##infoBar", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove);
    const auto& str = cro::Console::getLastOutput();
    ImGui::Text("Console Message:");
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Text, colour);
    if (ImGui::Button(str.c_str(), { -1.f, 0.f }))
    {
        cro::Console::show(cro::Console::TabIndex::Console);
    }
    ImGui::PopStyleColor();

    ImGui::End();
}

static inline void beginPropertiesPanel(const std::string& title)
{
    const auto windowSize = glm::vec2(cro::App::getWindow().getSize());
    ImGui::SetNextWindowPos({ 0.f, ToolBarSize + InfoBarHeight });
    ImGui::SetNextWindowSize({ ProjectPanelWidth, windowSize.y - ToolBarSize - InfoBarHeight });
    ImGui::Begin(title.c_str(), nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDecoration);
}

static inline void drawBackgroundColour(cro::Colour& dst, bool* visible)
{
    if (*visible)
    {
        ImGui::OpenPopup("Background Colour");

        setModalSizeAndPos({380.f, 380.f});
        ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, { 0.f,0.f,0.f,0.f });
        if (ImGui::BeginPopupModal("Background Colour", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize))
        {
            ImVec4 c = dst;
            if (ImGui::ColorPicker3("##cc", &c.x))
            {
                dst = cro::Colour(c.x, c.y, c.z, 1.f);
                cro::App::getInstance().setClearColour(dst);
            }

            if (ImGui::Button("Close##bgCol"))
            {
                *visible = false;
                ImGui::CloseCurrentPopup();
            }

            ImGui::EndPopup();
        }
        ImGui::PopStyleColor();
    }
}

static inline void drawMouseControls(EditorSettings& editorSettings, bool* visible)
{
    if (*visible)
    {
        if (ImGui::OpenPopup("Mouse Controls"))
        {

        }

        setModalSizeAndPos({ 380.f, 160.f });
        if (ImGui::BeginPopupModal("Mouse Controls", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize))
        {
            ImGui::Text("Mouse Speed");
            ImGui::SetNextItemWidth(-1.f);
            ImGui::SliderFloat("##speed", &editorSettings.mouseSpeed, 0.1f, 2.f, "%.2f", ImGuiSliderFlags_ClampOnInput);

            bool invertX = editorSettings.invertX < 0;
            if (ImGui::Checkbox("Invert X Axis", &invertX))
            {
                editorSettings.invertX = invertX ? -1.f : 1.f;
            }

            bool invertY = editorSettings.invertY < 0;
            if (ImGui::Checkbox("Invert Y Axis", &invertY))
            {
                editorSettings.invertY = invertY ? -1.f : 1.f;
            }

            ImGui::NewLine();
            if (ImGui::Button("Close##mouse"))
            {
                *visible = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }
}