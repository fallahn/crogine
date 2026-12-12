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
#include "SharedProjectData.hpp"
#include "../golf/GameConsts.hpp"

#include <crogine/ecs/systems/ModelRenderer.hpp>
#include <crogine/gui/Gui.hpp>

void SkyboxState::drawMenuBar()
{
    if (ImGui::BeginMainMenuBar())
    {
        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem("Save", "Ctrl+S"))
            {
                saveSkyboxFiles();
            }

            if (ImGui::MenuItem("Return To Main Window", "Ctrl+W"))
            {
                confirmAndSave();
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

    static const std::array TabNames = { std::string("Day"), std::string("Night") };

    if (ImGui::BeginTabBar("##tabs"))
    {
        for (auto t = 0u; t < TabNames.size(); ++t)
        {
            std::int32_t flags = 0;
            if ((m_sceneIndex == 0 && m_editorSettings.previewNightMode && t == 1u)
                || (m_sceneIndex == 1 && !m_editorSettings.previewNightMode && t == 0u))
            {
                flags = ImGuiTabItemFlags_SetSelected;
            }

            if (ImGui::BeginTabItem(TabNames[t].c_str(), nullptr, flags))
            {
                m_sceneIndex = static_cast<std::int32_t>(t);

                std::int32_t invokeCount = 0;
                const auto drawPaletteChooser =
                    [this, &invokeCount](cro::Colour& dst, const std::string& title)
                    {
                        ImGui::SeparatorText(title.c_str());
                        {
                            bool applyColours = false;
                            auto i = 0;
                            for (const auto& swatch : m_palette.getSwatches())
                            {
                                for (const auto& colour : swatch.colours)
                                {
                                    const ImVec4 c(colour.colour.getVec4());
                                    const std::string label = "##" + std::to_string(i + (invokeCount * 100));
                                    if (ImGui::ColorButton(label.c_str(), c))
                                    {
                                        dst = cro::Colour(c.x, c.y, c.z);
                                        applyColours = true;
                                    }

                                    if ((i++ % 11) != 10)
                                    {
                                        ImGui::SameLine();
                                    }
                                }
                            }

                            //append night sky colour
                            const ImVec4 n(SkyTopNight.getVec4());
                            std::string label = "##" + std::to_string(i + (invokeCount * 100));
                            if (ImGui::ColorButton(label.c_str(), n))
                            {
                                dst = cro::Colour(n.x, n.y, n.z, 1.f);
                                applyColours = true;
                            }

                            ImGui::NewLine();

                            auto c = dst.asArray();
                            label = "Custom##" + std::to_string((i * 100) + (invokeCount * 100));
                            if (ImGui::ColorEdit3(label.c_str(), c))
                            {
                                dst = cro::Colour(c[0], c[1], c[2]);
                                applyColours = true;
                            }

                            if (applyColours)
                            {
                                m_scenes[m_sceneIndex]->setSkyboxColours(m_skyColours[m_sceneIndex]);
                                m_skyProperties[m_sceneIndex].clouds.getComponent<cro::Model>().setMaterialProperty(0, "u_skyColourTop", m_skyColours[m_sceneIndex].top);
                                m_skyProperties[m_sceneIndex].clouds.getComponent<cro::Model>().setMaterialProperty(0, "u_skyColourBottom", m_skyColours[m_sceneIndex].middle);
                            }


                            ImGui::NewLine();
                        }
                        invokeCount++;
                    };

                if (ImGui::CollapsingHeader("Sky", ImGuiTreeNodeFlags_DefaultOpen))
                {
                    drawPaletteChooser(m_skyColours[m_sceneIndex].top, "Sky Top");

                    ImGui::NewLine();
                    drawPaletteChooser(m_skyColours[m_sceneIndex].middle, "Sky Bottom");

                    float starsAmount = m_scenes[m_sceneIndex]->getStarsAmount();
                    if (ImGui::SliderFloat("Stars", &starsAmount, 0.f, 1.f, "%.1f", ImGuiSliderFlags_ClampOnInput))
                    {
                        m_scenes[m_sceneIndex]->setStarsAmount(starsAmount);
                    }


                    //draw clouds or not
                    if (ImGui::Checkbox("Draw Clouds", &m_skyProperties[m_sceneIndex].loadClouds))
                    {
                        //show / hide the model
                        m_skyProperties[m_sceneIndex].clouds.getComponent<cro::Model>().setHidden(!m_skyProperties[m_sceneIndex].loadClouds);
                    }

                    if (ImGui::Checkbox("Draw Water Plane", &m_skyProperties[m_sceneIndex].showWater))
                    {
                        //TODO show hide water plane
                    }

                    //TODO sun position for lens flare source based on X/Y rotation
                }

                ImGui::NewLine();
                if (ImGui::CollapsingHeader("Models", ImGuiTreeNodeFlags_DefaultOpen))
                {
                    auto& entities = m_scenes[m_sceneIndex]->getSystem<cro::ModelRenderer>()->getEntities();
                    if (entities.size() > 1) //hmm this only works until we add more wireframes... should enumerate this or something
                    {
                        static std::uint32_t selectedIndex = 0u;
                        selectedIndex = std::min(static_cast<std::uint32_t>(entities.size()) - 1, selectedIndex);

                        if (ImGui::BeginListBox("##Models"))
                        {
                            for (auto i = 0u; i < entities.size(); ++i)
                            {
                                const auto& name = entities[i].getLabel();
                                if (!name.empty())
                                {
                                    const auto label = name + "##" + std::to_string(i);
                                    if (ImGui::Selectable(label.c_str(), i == selectedIndex))
                                    {
                                        selectedIndex = i;

                                        //TODO only pick the euler rotation here, once
                                        //so that we're always applying it from the UI copy
                                    }
                                }
                            }

                            ImGui::EndListBox();
                        }

                        ImGui::NewLine();
                        ImGui::SeparatorText("Selected Item");

                        //draw the selected model properties
                        //ImGui::PushStyleColor(ImGuiCol_Text, { 0.8f, 0.8f, 1.f, 1.f }); //hmm the text colour isn't very visible on the slider...

                        auto& tx = entities[selectedIndex].getComponent<cro::Transform>();
                        auto pos = tx.getPosition();
                        ImGui::Text("Position");
                        ImGui::SetNextItemWidth(-1.f);
                        if (ImGui::SliderFloat3("##position", &pos[0], -10.f, 10.f, "%.2f", ImGuiSliderFlags_ClampOnInput))
                        {
                            tx.setPosition(pos);
                        }

                        //TODO rotation is a special case...


                        auto scale = tx.getScale();
                        ImGui::Text("Scale");
                        ImGui::SetNextItemWidth(-1.f);
                        if (ImGui::SliderFloat3("##scale", &scale[0], 0.f, 10.f, "%.2f", ImGuiSliderFlags_ClampOnInput))
                        {
                            tx.setScale(scale);
                        }

                        //ImGui::PopStyleColor();


                        //TODO add a rotation property (eg allow cloud / balloons to rotate around the centre of the skybox by setting rotation > 360
                        //TODO toggle if this model should get darker at night or 'self illuminate' - NOTE skinned models are always darker

                        ImGui::NewLine();
                        ImGui::Separator();
                    }
                    else
                    {
                        ImGui::Text("No models in the scene.");
                    }
                }
                ImGui::EndTabItem();
            }

            if (ImGui::IsItemClicked())
            {
                m_editorSettings.previewNightMode = t != 0u;
            }
        }

        ImGui::EndTabBar();
    }

    //TODO this should only browse available models
    //or only be done through drag / drop
    ImGui::NewLine();
    if (ImGui::Button("Add Model", {-1.f, 0.f}))
    {
        addSkyboxModel();
    }


    ImGui::End();
}