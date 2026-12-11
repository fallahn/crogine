/*-----------------------------------------------------------------------

Matt Marchant 2022 - 2026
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

#include "HelpWindow.hpp"
#include "EditorUtils.hpp"

#include <crogine/detail/IOStream.hpp>
#include <crogine/gui/Gui.hpp>

namespace
{
    const std::array<std::string, HelpWindow::TabIndex::None> TabNames =
    {
        std::string("Course Editor"),
        std::string("Billboard Editor"),
        std::string("Treeset Editor"),
        std::string("Skybox Editor"),
        std::string("Hole Editor"),
    };
}

HelpWindow::HelpWindow()
    : m_tabIndex(TabIndex::None),
    m_visible   (false)
{
    readFile("assets/editor/docs/course_window.txt", m_tabStrings[TabIndex::CourseEditor]);
    readFile("assets/editor/docs/billboard_window.txt", m_tabStrings[TabIndex::BillboardEditor]);
    readFile("assets/editor/docs/treeset_window.txt", m_tabStrings[TabIndex::TreesetEditor]);
    readFile("assets/editor/docs/skybox_window.txt", m_tabStrings[TabIndex::SkyboxEditor]);
    readFile("assets/editor/docs/hole_window.txt", m_tabStrings[TabIndex::HoleEditor]);
}

void HelpWindow::operator()()
{
    if (m_visible)
    {
        if (ImGui::OpenPopup("Documentation"))
        {

        }

        const auto WindowSize = glm::vec2(cro::App::getWindow().getSize());
        static constexpr glm::vec2 DisplayOffset(ToolBarSize * 2.f, ((ToolBarSize * 2.f)+ InfoBarHeight) * 2.f);
        setModalSizeAndPos(WindowSize - DisplayOffset);
        if (ImGui::BeginPopupModal("Documentation", &m_visible, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove))
        {
            if (ImGui::BeginTabBar("##tabs"))
            {
                for (auto i = 0; i < TabIndex::None; ++i)
                {
                    drawTab(i);
                }

                ImGui::EndTabBar();
            }
            ImGui::EndPopup();
        }

        m_tabIndex = TabIndex::None;
    }
}

void HelpWindow::show(std::int32_t tabIndex)
{
    m_tabIndex = tabIndex;
    m_visible = true;
}

//private
void HelpWindow::drawTab(std::int32_t idx) const
{
    const auto flags = idx == m_tabIndex ? ImGuiTabItemFlags_SetSelected : 0;
    if (ImGui::BeginTabItem(TabNames[idx].c_str(), nullptr, flags))
    {
        if (!m_tabStrings[idx].empty())
        {
            ImGui::TextWrapped("%s", reinterpret_cast<const char*>(m_tabStrings[idx].c_str()));
        }

        ImGui::EndTabItem();
    }
}

void HelpWindow::readFile(const std::filesystem::path& path, std::u8string& dst)
{
    //TODO this should be parsed as the guide files in the main game via xml

    cro::IOStream file;
    if (file.open(path, "r"))
    {
        const auto size = SDL_GetIOSize(file.filePtr());
        dst.resize(size);
        SDL_ReadIO(file.filePtr(), dst.data(), size);
    }
    else
    {
        dst.clear();
    }
}