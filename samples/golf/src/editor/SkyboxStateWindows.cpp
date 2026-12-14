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

#include "EditorUtils.hpp"
#include "SharedProjectData.hpp"
#include "SkyboxModelSystem.hpp"
#include "SkyboxState.hpp"
#include "../golf/GameConsts.hpp"

#include <crogine/core/Keyboard.hpp>
#include <crogine/core/Mouse.hpp>
#include <crogine/ecs/components/Camera.hpp>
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

        if (ImGui::BeginMenu("Options"))
        {
            if (ImGui::MenuItem("Mouse Settings"))
            {
                m_editorSettings.drawMouseSettings = true;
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
                        //show / hide water plane
                        m_skyProperties[m_sceneIndex].water.getComponent<cro::Model>().setHidden(!m_skyProperties[m_sceneIndex].showWater);
                    }

                    if (ImGui::Checkbox("Enable Lens Flare", &m_skyProperties[m_sceneIndex].enableLensFlare))
                    {
                        m_wireframeModels[m_sceneIndex][WireframeID::LensFlare].getComponent<cro::Model>().setHidden(!m_skyProperties[m_sceneIndex].enableLensFlare);
                    }
                    if (m_skyProperties[m_sceneIndex].enableLensFlare)
                    {
                        //TODO sun position for lens flare source based on X/Y rotation
                        //helpMarker("Set the position to that of  the primary light source (eg the sun or moon)");
                    }
                }

                ImGui::NewLine();
                if (ImGui::CollapsingHeader("Models", ImGuiTreeNodeFlags_DefaultOpen))
                {
                    auto& entities = m_scenes[m_sceneIndex]->getSystem<SkyboxModelSystem>()->getEntities();
                    if (!entities.empty())
                    {
                        m_skyProperties[m_sceneIndex].selectedModelIndex = 
                            std::min(static_cast<std::uint32_t>(entities.size()) - 1, m_skyProperties[m_sceneIndex].selectedModelIndex);

                        if (ImGui::BeginListBox("##Models"))
                        {
                            for (auto i = 0u; i < entities.size(); ++i)
                            {
                                const auto& name = entities[i].getLabel();
                                if (!name.empty())
                                {
                                    const auto label = name + "##" + std::to_string(i);
                                    if (ImGui::Selectable(label.c_str(), i == m_skyProperties[m_sceneIndex].selectedModelIndex))
                                    {
                                        m_skyProperties[m_sceneIndex].selectedModelIndex = i;

                                        //TODO only pick the euler rotation here, once
                                        //so that we're always applying it from the UI copy
                                    }
                                }
                            }

                            ImGui::EndListBox();
                        }

                        ImGui::NewLine();
                        if (ImGui::Button("Duplicate Selected", {ProjectPanelWidth - 46.f, 0.f}))
                        {
                            if (duplicateSkyboxModel(entities[m_skyProperties[m_sceneIndex].selectedModelIndex]))
                            {
                                cro::FileSystem::showMessageBox("Success", "Duplicated Model Successfully");
                            }
                        }
                        helpMarker("Duplicates the selected model into the night scene if this is the day scene and vice versa");
                        if (ImGui::Button("Duplicate All", { ProjectPanelWidth - 46.f, 0.f }))
                        {
                            bool success = true;
                            for (auto e : entities)
                            {
                                if (!duplicateSkyboxModel(e))
                                {
                                    success = false;
                                }
                            }
                            if (success)
                            {
                                cro::FileSystem::showMessageBox("Success", "All Models Duplicated");
                            }
                            else
                            {
                                cro::FileSystem::showMessageBox("Warning", "Some or all models failed to duplicate.\nSee console output for more information");
                            }
                        }
                        helpMarker("Duplicates all the models into the night scene if this is the day scene and vice versa");
                        if (ImGui::Button("Remove Selected", { ProjectPanelWidth - 46.f, 0.f }))
                        {
                            m_scenes[m_sceneIndex]->destroyEntity(entities[m_skyProperties[m_sceneIndex].selectedModelIndex]);
                            if (m_skyProperties[m_sceneIndex].selectedModelIndex > 0u)
                            {
                                m_skyProperties[m_sceneIndex].selectedModelIndex--;
                            }
                        }
                        helpMarker("Removes the selected model");


                        ImGui::NewLine();
                        ImGui::SeparatorText("Selected Item");

                        //draw the selected model properties
                        //ImGui::PushStyleColor(ImGuiCol_Text, { 0.8f, 0.8f, 1.f, 1.f }); //hmm the text colour isn't very visible on the slider...

                        auto& tx = entities[m_skyProperties[m_sceneIndex].selectedModelIndex].getComponent<cro::Transform>();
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

void SkyboxState::drawCameraControls()
{
    const auto WindowSize = glm::vec2(cro::App::getWindow().getSize());

    constexpr auto DisplaySize = glm::vec2(ProjectPanelWidth, 276.f);
    const auto DisplayPos = glm::vec2(WindowSize.x - DisplaySize.x, InfoBarHeight + ToolBarSize);

    ImGui::SetNextWindowSize(DisplaySize);
    ImGui::SetNextWindowPos(DisplayPos);

    if (ImGui::Begin("Camera Controls", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize))
    {
        ImGui::Text("Hold Right Mouse Button To Activate");
        ImGui::NewLine();

        //TODO it's unlikely the keyboard layout will change in the middle
        //of using the editor so we could do this once on construction...
        const auto q = SDL_GetKeyName(SDL_GetKeyFromScancode(SDL_SCANCODE_Q, SDL_KMOD_NONE, false));
        const auto w = SDL_GetKeyName(SDL_GetKeyFromScancode(SDL_SCANCODE_W, SDL_KMOD_NONE, false));
        const auto e = SDL_GetKeyName(SDL_GetKeyFromScancode(SDL_SCANCODE_E, SDL_KMOD_NONE, false));
        const auto a = SDL_GetKeyName(SDL_GetKeyFromScancode(SDL_SCANCODE_A, SDL_KMOD_NONE, false));
        const auto s = SDL_GetKeyName(SDL_GetKeyFromScancode(SDL_SCANCODE_S, SDL_KMOD_NONE, false));
        const auto d = SDL_GetKeyName(SDL_GetKeyFromScancode(SDL_SCANCODE_D, SDL_KMOD_NONE, false));

        ImGui::Text(" %s: Up\n %s: Down\n %s: Left\n %s: Right\n %s: Forwards\n %s: Backwards", q, e, a, d, w, s);
        ImGui::Text("Shift (Toggle): Increase move speed\nMouse Move: Look around");

        ImGui::NewLine();
        ImGui::Text("FOV");
        ImGui::SetNextItemWidth(-1.f);
        if (ImGui::SliderFloat("##fov", &m_editorSettings.fov, MinPreviewFOV, MaxPreviewFOV))
        {
            m_editorSettings.fov = std::clamp(m_editorSettings.fov, MinPreviewFOV, MaxPreviewFOV);

            for (auto* scene : m_scenes)
            {
                auto& cam = scene->getActiveCamera().getComponent<cro::Camera>();
                cam.resizeCallback(cam);
            }
        }

        ImGui::NewLine();
        //TODO this needs to read the real ACTIVE state as we might
        //not always toggle this on mouse click, eg when we're over a menu
        if (cro::App::getWindow().getMouseCaptured())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, { 0.f ,1.f, 0.f, 1.f });
            ImGui::Text("Active");
        }
        else
        {
            ImGui::PushStyleColor(ImGuiCol_Text, { 1.f ,0.f, 0.f, 1.f });
            ImGui::Text("Not Active");
        }
        ImGui::PopStyleColor();
        ImGui::End();
    }
}