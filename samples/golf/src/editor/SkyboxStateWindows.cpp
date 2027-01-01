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

#include "CameraControllerSystem.hpp"
#include "PropModelSystem.hpp"
#include "SharedMaterialData.hpp"
#include "SharedProjectData.hpp"
#include "SkyboxState.hpp"
#include "../golf/GameConsts.hpp"

#include <crogine/core/Keyboard.hpp>
#include <crogine/core/Mouse.hpp>
#include <crogine/ecs/components/Camera.hpp>
#include <crogine/ecs/systems/ModelRenderer.hpp>
#include <crogine/gui/Gui.hpp>

namespace
{

}

void SkyboxState::drawMenuBar()
{
    if (ImGui::BeginMainMenuBar())
    {
        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem("Save Skybox", "Ctrl+S"))
            {
                saveSkyboxFiles();
            }

            if (ImGui::MenuItem("Import Model", "Ctrl+I", &m_showImportModel))
            {
                //m_showImportModel = true;
            }

            if (ImGui::MenuItem("Return To Main Window", "Ctrl+W"))
            {
                if (confirmAndSave())
                {
                    requestStackPop();
                }
            }

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Edit"))
        {
            const bool available = !m_scenes[m_sceneIndex]->getSystem<PropModelSystem>()->getEntities().empty();
            if (ImGui::MenuItem("Copy Transform", "Ctrl+C ", nullptr, available))
            {
                copyTransform();
            }
            helpMarker("Copies the transform of the selected model");
            if (ImGui::MenuItem("Paste Transform", "Ctrl+V ", nullptr, available))
            {
                pasteTransform();
            }
            helpMarker("Pastes the last copied transform to the selected model");

            if (ImGui::MenuItem("Undo Transform", "Ctrl+Z "))
            {
                undo();
            }
            helpMarker("Undoes the last transform operation");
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

            ImGui::MenuItem("Show Controls", "Ctrl+Shift+C", &m_editorSettings.drawCameraSettings);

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

            //check if we requested a change via shortcut
            auto flags = m_skyProperties[t].requestedTab;
            m_skyProperties[t].requestedTab = 0;
            bool shortcutToggled = flags != 0;


            if ((m_sceneIndex == 0 && m_editorSettings.previewNightMode && t == 1u)
                || (m_sceneIndex == 1 && !m_editorSettings.previewNightMode && t == 0u)
                || shortcutToggled) //shortcut requested
            {
                flags = ImGuiTabItemFlags_SetSelected;

                //copy the camera settings from one scene to the other
                auto src = m_skyProperties[m_sceneIndex].cameras[CameraIndex::ThreeDee];
                auto tx = src.getComponent<cro::Transform>().getLocalTransform();

                auto dst = m_skyProperties[t].cameras[CameraIndex::ThreeDee];
                dst.getComponent<cro::Transform>().setLocalTransform(tx);
                dst.getComponent<CameraController>().correctPitch(dst.getComponent<cro::Transform>().getRotation());
                dst.getComponent<cro::Camera>().resizeCallback(dst.getComponent<cro::Camera>()); //applies the current FOV

                src = m_skyProperties[m_sceneIndex].cameras[CameraIndex::Top];
                tx = src.getComponent<cro::Transform>().getLocalTransform();

                dst = m_skyProperties[t].cameras[CameraIndex::Top];
                dst.getComponent<cro::Transform>().setLocalTransform(tx);
                dst.getComponent<cro::Camera>().resizeCallback(dst.getComponent<cro::Camera>());

                //update lens flare visibility
                m_skyProperties[t].lensFlare.getComponent<cro::Callback>().getUserData<LensFlareData>().visible = m_skyProperties[t].enableLensFlare;
                m_skyProperties[(t + 1) % 2].lensFlare.getComponent<cro::Callback>().getUserData<LensFlareData>().visible = false;

                //select active model
                m_sceneIndex = static_cast<std::int32_t>(t);
                auto& entities = m_scenes[t]->getSystem<PropModelSystem>()->getEntities();
                if (!entities.empty())
                {
                    selectModel(m_skyProperties[t].selectedModelIndex);
                }

                m_skyProperties[t].requestedCamera = m_editorSettings.skyboxCameraIndices[t];
            }



            if (ImGui::BeginTabItem(TabNames[t].c_str(), nullptr, flags))
            {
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
                        const auto visible = m_skyProperties[m_sceneIndex].enableLensFlare;
                        m_wireframeModels[m_sceneIndex][WireframeID::LensFlare].getComponent<cro::Model>().setHidden(!visible);
                        m_skyProperties[m_sceneIndex].lensFlare.getComponent<cro::Callback>().getUserData<LensFlareData>().visible = visible;
                    }
                    helpMarker("Note that this isn't obscured by skybox models - the lens flare is tested against the depth buffer of the main scene, not the skybox scene. Plan accordingly.");
                    if (m_skyProperties[m_sceneIndex].enableLensFlare)
                    {
                        ImGui::NewLine();
                        ImGui::SeparatorText("Lens Flare Source");

                        //sun position for lens flare source based on X/Y rotation
                        const auto updatePos = [this]()
                            {
                                const auto orientation = glm::quat(m_skyProperties[m_sceneIndex].lensFlareOrientation);
                                const auto pos = glm::vec3(orientation * glm::vec4(-cro::Transform::Z_AXIS, 0.f)) * SkyboxExtents;
                                m_wireframeModels[m_sceneIndex][WireframeID::LensFlare].getComponent<cro::Transform>().setPosition(pos);
                                m_skyProperties[m_sceneIndex].lensFlarePosition = pos;
                                m_skyProperties[m_sceneIndex].lensFlare.getComponent<cro::Callback>().getUserData<LensFlareData>().position = pos;
                            };

                        ImGui::Text("Elevation");
                        helpMarker("Set the position to that of the primary light source (eg the sun or moon). This is used as the source of the lens flare");
                        ImGui::SetNextItemWidth(-1.f);
                        if (ImGui::SliderFloat("##elev", &m_skyProperties[m_sceneIndex].lensFlareOrientation.x, 0.f, cro::Util::Const::PI, "%.2f", ImGuiSliderFlags_ClampOnInput))
                        {
                            updatePos();
                        }
                        ImGui::Text("Rotation");
                        ImGui::SetNextItemWidth(-1.f);
                        if (ImGui::SliderFloat("##rot", &m_skyProperties[m_sceneIndex].lensFlareOrientation.y, cro::Util::Const::PI, -cro::Util::Const::PI, "%.2f", ImGuiSliderFlags_ClampOnInput))
                        {
                            updatePos();
                        }
                        ImGui::NewLine();
                    }
                }

                ImGui::NewLine();
                if (ImGui::CollapsingHeader("Models", ImGuiTreeNodeFlags_DefaultOpen))
                {
                    auto& entities = m_scenes[m_sceneIndex]->getSystem<PropModelSystem>()->getEntities();
                    if (!entities.empty())
                    {
                        m_skyProperties[m_sceneIndex].selectedModelIndex = 
                            std::min(static_cast<std::uint32_t>(entities.size()) - 1, m_skyProperties[m_sceneIndex].selectedModelIndex);

                        if (ImGui::BeginListBox("##Models"))
                        {
                            for (auto i = 0u; i < entities.size(); ++i)
                            {
                                const auto& name = entities[i].getComponent<PropModel>().name;
                                if (!name.empty())
                                {
                                    const auto label = name + "##" + std::to_string(i);
                                    if (ImGui::Selectable(label.c_str(), i == m_skyProperties[m_sceneIndex].selectedModelIndex))
                                    {
                                        selectModel(i);
                                    }
                                }
                            }

                            ImGui::EndListBox();
                        }

                        ImGui::NewLine();
                        if (ImGui::Button("Duplicate Selected", { ProjectPanelWidth - 46.f, 0.f }))
                        {
                            duplicateSkyboxModel(false);
                        }
                        helpMarker("Shortcut: Ctrl+D");
                        if (ImGui::Button("Duplicate Selected To Other", { ProjectPanelWidth - 46.f, 0.f }))
                        {
                            duplicateSkyboxModel(true);
                        }
                        helpMarker("Duplicates the selected model to the other scene - Shortcut: Ctrl+Shift+D");
                        if (ImGui::Button("Remove Selected", { ProjectPanelWidth - 46.f, 0.f }))
                        {
                            removeModel(entities);
                        }
                        helpMarker("Removes the selected model - Shortcut: Delete");


                        ImGui::NewLine();
                        ImGui::SeparatorText("Selected Item");
                        ImGui::Text("%s", entities[m_skyProperties[m_sceneIndex].selectedModelIndex].getComponent<PropModel>().name.c_str());
                        //removing scale and rotate has kinda rendered this moot :)
                        /*ImGui::RadioButton("Translate", reinterpret_cast<int*>(&m_gizmoMode), (int)ImGuizmo::OPERATION::TRANSLATE);
                        toolTip("Shortcut: T");*/
                        //rotation is *mostly* OK but tends to mess with scale in wierd edge cases... :/
                        /*ImGui::SameLine();
                        ImGui::RadioButton("Rotate", reinterpret_cast<int*>(&m_gizmoMode), (int)ImGuizmo::OPERATION::ROTATE_Y);
                        toolTip("Shortcut: R");*/
                        //ImGuizmo scaling is broken.
                        /*ImGui::SameLine();
                        ImGui::RadioButton("Scale", reinterpret_cast<int*>(&m_gizmoMode), (int)ImGuizmo::OPERATION::SCALE);
                        toolTip("Shortcut: S");*/

                        ImGui::NewLine();
                        //draw the selected model properties

                        auto selectedEnt = entities[m_skyProperties[m_sceneIndex].selectedModelIndex];
                        auto& tx = selectedEnt.getComponent<cro::Transform>();
                        auto pos = tx.getPosition();
                        ImGui::Text("Position");
                        ImGui::SetNextItemWidth(ProjectPanelWidth - 80.f);
                        if (ImGui::InputFloat3("##position", &pos[0], "%.2f"))
                        {
                            pos = glm::clamp(pos, glm::vec3(-SkyboxExtents), glm::vec3(SkyboxExtents));
                            tx.setPosition(pos);
                            m_gizmoTransform = tx.getLocalTransform();
                        }
                        if (ImGui::IsItemActivated())
                        {
                            pushTransform();
                            m_gizmoMode = ImGuizmo::OPERATION::TRANSLATE;
                        }
                        ImGui::SameLine();
                        if (ImGui::Button("R##pos", {14.f, 0.f}))
                        {
                            pos = glm::vec3(0.f);
                            tx.setPosition(pos);
                            selectModel(m_skyProperties[m_sceneIndex].selectedModelIndex); //applies the reset trasnform to the gizmo
                        }
                        toolTip("Reset the position");
                        ImGui::SameLine();
                        if (ImGui::Button("C##pos", { 14.f, 0.f }))
                        {
                            m_transformClipboard.position = pos;
                            LogI << "Copied position " << pos << " from " << selectedEnt.getComponent<PropModel>().name << std::endl;
                        }
                        toolTip("Copy the position to paste on another model");
                        ImGui::SameLine();
                        if (ImGui::Button("P##pos", { 14.f, 0.f }))
                        {
                            tx.setPosition(m_transformClipboard.position);
                            selectModel(m_skyProperties[m_sceneIndex].selectedModelIndex);
                        }
                        toolTip("Paste a previously copied position");

                        //rotation is a special case...
                        ImGui::Text("Rotation");
                        ImGui::SetNextItemWidth(ProjectPanelWidth - 80.f);
                        //if (ImGui::InputFloat("##rotation", &m_skyProperties[m_sceneIndex].selectedModelOrientation[1]))
                        if (ImGui::SliderFloat("##rotation", &m_skyProperties[m_sceneIndex].selectedModelOrientation[1], 
                            -cro::Util::Const::PI, cro::Util::Const::PI, "%.2f", ImGuiSliderFlags_ClampOnInput))
                        {
                            tx.setRotation(glm::quat(m_skyProperties[m_sceneIndex].selectedModelOrientation));
                            //m_gizmoTransform = tx.getLocalTransform();
                        }
                        if (ImGui::IsItemActivated())
                        {
                            pushTransform();
                            //m_gizmoMode = ImGuizmo::OPERATION::ROTATE_Y;
                        }
                        toolTip("NOTE: this is +/- PI radians. Ctrl+Click for manual input");
                        ImGui::SameLine();
                        if (ImGui::Button("R##rot", { 14.f, 0.f }))
                        {
                            m_skyProperties[m_sceneIndex].selectedModelOrientation = glm::vec3(0.f);
                            tx.setRotation(cro::Transform::QUAT_IDENTITY);
                            selectModel(m_skyProperties[m_sceneIndex].selectedModelIndex);
                        }
                        toolTip("Reset the rotation");
                        ImGui::SameLine();
                        if (ImGui::Button("C##rot", { 14.f, 0.f }))
                        {
                            m_transformClipboard.rotation = tx.getRotation();
                            LogI << "Copied rotation " << m_skyProperties[m_sceneIndex].selectedModelOrientation[1] << " from " << selectedEnt.getComponent<PropModel>().name << std::endl;
                        }
                        toolTip("Copy the rotation to paste on another model");
                        ImGui::SameLine();
                        if (ImGui::Button("P##rot", { 14.f, 0.f }))
                        {
                            tx.setRotation(m_transformClipboard.rotation);
                            selectModel(m_skyProperties[m_sceneIndex].selectedModelIndex);
                        }
                        toolTip("Paste a previously copied rotation");


                        auto scale = tx.getScale();
                        ImGui::Text("Scale");
                        ImGui::SetNextItemWidth(ProjectPanelWidth - 80.f);
                        if (ImGui::SliderFloat("##scale", &scale[0], 0.f, MaxSkyboxScale, "%.2f", ImGuiSliderFlags_ClampOnInput))
                        {
                            scale[0] = std::clamp(scale[0], 0.f, MaxSkyboxScale);
                            scale = glm::vec3(scale[0]);
                            tx.setScale(scale);
                        }
                        if (ImGui::IsItemActivated())
                        {
                            pushTransform();
                        }
                        toolTip("Ctrl+Click for manual input");
                        ImGui::SameLine();
                        if (ImGui::Button("R##sca", { 14.f, 0.f }))
                        {
                            scale = glm::vec3(1.f);
                            tx.setScale(scale);
                            selectModel(m_skyProperties[m_sceneIndex].selectedModelIndex);
                        }
                        toolTip("Reset the scale");
                        ImGui::SameLine();
                        if (ImGui::Button("C##sca", { 14.f, 0.f }))
                        {
                            m_transformClipboard.scale = scale;
                            LogI << "Copied scale " << scale.x << " from " << selectedEnt.getComponent<PropModel>().name << std::endl;
                        }
                        toolTip("Copy the scale to paste on another model");
                        ImGui::SameLine();
                        if (ImGui::Button("P##sca", { 14.f, 0.f }))
                        {
                            tx.setScale(m_transformClipboard.scale);
                            selectModel(m_skyProperties[m_sceneIndex].selectedModelIndex);
                        }
                        toolTip("Paste a previously copied scale");

                        ImGui::NewLine();
                        if (selectedEnt.hasComponent<cro::Skeleton>())
                        {
                            const auto& animations = selectedEnt.getComponent<cro::Skeleton>().getAnimations();
                            if (animations.empty())
                            {
                                ImGui::PushStyleColor(ImGuiCol_Text, {1.f, 0.5f, 0.f, 1.f});
                                ImGui::Text("Model has skeleton, but no animations!");
                                ImGui::PopStyleColor();
                            }
                            else
                            {
                                ImGui::Text("Animations");
                                if (ImGui::BeginListBox("##anims", {-1., 0.f}))
                                {
                                    for (const auto& anim : animations)
                                    {
                                        ImGui::Selectable(anim.name.c_str());
                                    }
                                    ImGui::EndListBox();
                                }
                                /*if (ImGui::Button("Play"))
                                {
                                    selectedEnt.getComponent<cro::Skeleton>().play(0);
                                    LogI << animations[0].frameCount << std::endl;
                                }*/
                                if (animations.size() > 1)
                                {
                                    ImGui::Text("Note that skybox models only support the first animation!");
                                }
                            }
                        }
                        else
                        {
                            ImGui::Text("Rotation Speed");
                            helpMarker("This model automatically rotates around its centre point, depending on the current wind speed in game - for clouds or balloons. This ignores any rotation property set above");
                            ImGui::SetNextItemWidth(-1.f);
                            if (ImGui::SliderFloat("##rot_speed", &selectedEnt.getComponent<PropModel>().rotation, 0.f, 8.f, "%.1f", ImGuiSliderFlags_ClampOnInput))
                            {
                                //this is automatically updated by the callback installed when loading the model
                            }

                            //toggle if this model should get darker at night or 'self illuminate' - NOTE skinned models are always darker
                            ImGui::NewLine();
                            if (ImGui::Checkbox("Illuminate From Sky", &selectedEnt.getComponent<PropModel>().skylight))
                            {
                                //switch material - don't forget we need to update the textures
                                for (auto idx : selectedEnt.getComponent<PropModel>().materialIndices)
                                {
                                    const auto matID = selectedEnt.getComponent<PropModel>().skylight ? MaterialID::HorizonSun : MaterialID::Horizon;
                                    auto material = m_resources.materials.get(m_sharedMaterials.materialIDs[matID]);

                                    auto oldMat = selectedEnt.getComponent<cro::Model>().getMaterialData(cro::Mesh::IndexData::Pass::Final, idx);
                                    if (oldMat.properties.count("u_diffuseMap"))
                                    {
                                        material.setProperty("u_diffuseMap", cro::TextureID(oldMat.properties.at("u_diffuseMap").second.textureID));
                                    }
                                    selectedEnt.getComponent<cro::Model>().setMaterial(idx, material);
                                }
                            }
                            helpMarker("Uses the sky light for illumination, eg gets darker at night. Uncheck this for illuminated models such as buildings or street lights. Ignored by models with skeletal animation, which always use the sky light");
                        }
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
            toolTip("Ctrl+N to toggle");

            if (ImGui::IsItemClicked()
                || shortcutToggled)
            {
                m_editorSettings.previewNightMode = t != 0u;
            }
        }

        ImGui::EndTabBar();
    }

    ImGui::End();
}

void SkyboxState::drawManipulator()
{
    ImGuizmo::SetOrthographic(m_editorSettings.skyboxCameraIndices[m_sceneIndex] == CameraIndex::Top);
    const auto BrowserHeight = getBrowserHeight(static_cast<float>(cro::App::getWindow().getSize().y));

    ImGuiIO& io = ImGui::GetIO();
    ImGuizmo::SetRect(ProjectPanelWidth, InfoBarHeight + ToolBarHeight , io.DisplaySize.x - ProjectPanelWidth, io.DisplaySize.y - (InfoBarHeight + ToolBarHeight + BrowserHeight));
    
    const auto& entities = m_scenes[m_sceneIndex]->getSystem<PropModelSystem>()->getEntities();

    if (!entities.empty())
    {
        auto selectedEnt = entities[m_skyProperties[m_sceneIndex].selectedModelIndex];
        float* tx = m_gizmoMode == ImGuizmo::OPERATION::SCALE ? &m_gizmoScale[0][0] : &m_gizmoTransform[0][0];

        const auto windowSize = glm::vec2(cro::App::getWindow().getSize());
        const auto& cam = m_scenes[m_sceneIndex]->getActiveCamera().getComponent<cro::Camera>();
        if (ImGuizmo::Manipulate(&cam.getActivePass().viewMatrix[0][0], &cam.getProjectionMatrix()[0][0], m_gizmoMode, ImGuizmo::MODE::WORLD, tx))
        {

            //clamp translation and scale
            auto& txComponent = selectedEnt.getComponent<cro::Transform>();
            switch (m_gizmoMode)
            {
            default: break;
                case ImGuizmo::OPERATION::SCALE:
                {
                    /*auto scale = txComponent.getScale();
                    scale = glm::clamp(scale, glm::vec3(0.001f), glm::vec3(10.f));
                    txComponent.setScale(scale);*/
                }
                break;
                case ImGuizmo::OPERATION::ROTATE_Y:
                {
                    const auto rot = glm::quat_cast(m_gizmoTransform);
                    txComponent.setRotation(rot);
                    m_skyProperties[m_sceneIndex].selectedModelOrientation = glm::eulerAngles(rot);
                }
                break;
                case ImGuizmo::OPERATION::TRANSLATE:
                {
                    txComponent.setPosition(glm::vec3(m_gizmoTransform[3]));
                }
                break;
            }
        }
    }
}

void SkyboxState::drawCameraSelection()
{
    const auto camID = drawCameraBar(m_skyProperties[m_sceneIndex].requestedCamera);
    m_skyProperties[m_sceneIndex].requestedCamera = -1;

    if (camID != -1)
    {
        m_editorSettings.skyboxCameraIndices[m_sceneIndex] = camID;

        //switch camera based on ID
        auto oldCam = m_scenes[m_sceneIndex]->getActiveCamera();
        oldCam.getComponent<cro::Camera>().active = false;
        //when starting up this might actually be the same camera
        //so disable it first just in case we want to enable it again...
        m_skyProperties[m_sceneIndex].cameras[camID].getComponent<cro::Camera>().active = true;
        m_scenes[m_sceneIndex]->setActiveCamera(m_skyProperties[m_sceneIndex].cameras[camID]);

    }
}

void SkyboxState::drawModelImporter()
{
    if (m_showImportModel)
    {
        ImGui::OpenPopup("Import Model");

        const auto WindowSize = glm::vec2(cro::App::getWindow().getSize());
        static constexpr glm::vec2 DisplayOffset(ToolBarHeight * 2.f, ((ToolBarHeight * 2.f) + InfoBarHeight) * 2.f);
        const auto DisplaySize = WindowSize - DisplayOffset;
        static bool fileExists = false;

        const auto getDestPath = [this]()
            {
                auto path =  m_projectSettings.workingDirectory / "golf/models/skybox" / m_projectSettings.id / m_importFilename;
                path.replace_extension(".cmt");
                return path;
            };

        setModalSizeAndPos(DisplaySize);
        if (ImGui::BeginPopupModal("Import Model", &m_showImportModel, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse))
        {
            if (ImGui::Button("Open glTF"))
            {
                const auto path = cro::FileSystem::openFileDialogue(m_editorSettings.lastSkyboxImportPath, "glb");
                if (!path.empty())
                {
                    if (!m_gltfImporter.getNodes().empty())
                    {
                        m_gltfImporter.closeFile();
                    }

                    if (m_gltfImporter.openFromFile(path))
                    {
                        for (auto& mat : m_materialSlots)
                        {
                            mat.texture.create(2, 2);
                        }
                        m_editorSettings.lastSkyboxImportPath = path;
                        m_thumbnailPath.clear();

                        const auto& nodes = m_gltfImporter.getNodes();
                        m_importNodeIndex = std::min(m_importNodeIndex, static_cast<std::int32_t>(nodes.size()) - 1);
                        const auto selectedMeshCount = m_gltfImporter.getSubmeshCount(m_importNodeIndex);
                        m_importFilename = cro::Util::String::toLower(nodes[m_importNodeIndex].name);
                        cro::Util::String::replace(m_importFilename, ' ', '_');

                        fileExists = cro::FileSystem::fileExists(getDestPath());
                    }
                    else
                    {
                        LogW << "failed to open " << path.filename();
                    }
                }
            }

            const auto& nodes = m_gltfImporter.getNodes();
            const auto selectedMeshCount = m_gltfImporter.getSubmeshCount(m_importNodeIndex);

            ImGui::BeginChild("##node_list", { (DisplaySize.x / 2.f) - 16.f, DisplaySize.y / 2.f }, ImGuiChildFlags_Borders);
            if (nodes.empty())
            {
                ImGui::Text("No glTF file open.");
            }
            else
            {
                m_importNodeIndex = std::min(m_importNodeIndex, static_cast<std::int32_t>(nodes.size()) - 1);
                ImGui::Text("glTF Contents");
                ImGui::NewLine();
                for (auto i = 0u; i < nodes.size(); ++i)
                {
                    const auto& node = nodes[i];
                    if (node.mesh != -1)
                    {
                        if (ImGui::RadioButton(node.name.c_str(), &m_importNodeIndex, static_cast<std::int32_t>(i)))
                        {
                            m_importFilename = cro::Util::String::toLower(node.name);
                            cro::Util::String::replace(m_importFilename, ' ', '_');
                            fileExists = cro::FileSystem::fileExists(getDestPath());
                        }
                        ImGui::SameLine();
                        const auto meshCount = m_gltfImporter.getSubmeshCount(i);
                        if (meshCount > MaxMaterials)
                        {
                            ImGui::PushStyleColor(ImGuiCol_Text, { 1.f, 0.5f, 0.f, 1.f });
                        }
                        ImGui::Text(" - Submesh count: %u", meshCount);
                        ImGui::SameLine();
                        if (node.skin == -1)
                        {
                            ImGui::Text(" (Static)");
                        }
                        else
                        {
                            ImGui::Text(" (Animated)");
                        }
                        if (meshCount > MaxMaterials)
                        {
                            ImGui::PopStyleColor();
                        }
                    }
                }
                ImGui::Text("Maximum submesh count is 4");
            }
            ImGui::EndChild(); //node_list
            ImGui::SameLine();
            ImGui::BeginChild("##material_options", { (DisplaySize.x / 2.f) - 8.f, DisplaySize.y / 2.f }, ImGuiChildFlags_Borders);
            if (selectedMeshCount)
            {
                ImGui::Text("Materials");
                if (nodes[m_importNodeIndex].skin == -1)
                {
                    const auto drawMaterialSlot = 
                        [this](std::uint32_t idx)
                        {
                            m_materialSlots[idx].type = std::min(1, m_materialSlots[idx].type);
                            
                            const std::string uid = std::to_string(idx);
                            ImGui::BeginChild(uid.c_str(), { -1.f, 240.f }, ImGuiChildFlags_Borders);

                            //choose horizon sun material or glass material
                            //potentially also moon material
                            static std::array<std::string, 2u> Labels = { "Textured", "Glass" };
                            ImGui::Text("Shader");
                            const auto label = "##shader" + uid;
                            if (ImGui::BeginCombo(label.c_str(), Labels[m_materialSlots[idx].type].c_str()))
                            {
                                for (auto i = 0; i < 2; ++i)
                                {
                                    if (ImGui::Selectable(Labels[i].c_str(), i == m_materialSlots[idx].type))
                                    {
                                        m_materialSlots[idx].type = i;
                                    }
                                }
                                ImGui::EndCombo();
                            }

                            //choose texture if horizon or colour if glass
                            if (m_materialSlots[idx].type == MaterialSlot::Horizon)
                            {
                                ImGui::NewLine();
                                ImGui::Text("Choose Texture");
                                ImGui::Image(m_materialSlots[idx].texture, { 128.f, 128.f }, { 0.f, 1.f }, { 1.f, 0.f });
                                ImGui::SameLine();
                                const auto label = "Browse##tex" + uid;
                                if (ImGui::Button(label.c_str()))
                                {
                                    const auto path = cro::FileSystem::openFileDialogue(m_materialSlots[idx].texturePath, "png;ktx2");
                                    if (!path.empty() && m_materialSlots[idx].texture.loadFromFile(path))
                                    {
                                        m_materialSlots[idx].texturePath = path;
                                    }
                                }
                            }
                            else
                            {
                                ImGui::NewLine();
                                ImGui::Text("Choose Glass Colour");
                                const auto label = "##col" + uid;
                                ImGui::ColorEdit4(label.c_str(), &m_materialSlots[idx].glassColour[0]);
                            }

                            ImGui::EndChild();
                        };

                    for (auto i = 0u; i < selectedMeshCount && i < MaxMaterials; ++i)
                    {
                        drawMaterialSlot(i);
                    }
                }
                else
                {
                    const auto drawMaterialSlotSkinned = 
                        [this](std::uint32_t idx)
                        {
                            m_materialSlots[idx].type = MaterialSlot::Skinned;

                            const std::string uid = std::to_string(idx);
                            ImGui::BeginChild(uid.c_str(), { -1.f, 240.f }, ImGuiChildFlags_Borders);
                            //choose texture for skinned material
                            ImGui::Text("Choose Texture");
                            ImGui::Image(m_materialSlots[idx].texture, { 128.f, 128.f }, { 0.f, 1.f }, { 1.f, 0.f });
                            ImGui::SameLine();
                            const auto label = "Browse##tex" + uid;
                            if (ImGui::Button(label.c_str()))
                            {
                                const auto path = cro::FileSystem::openFileDialogue(m_materialSlots[idx].texturePath, "png;ktx2");
                                if (!path.empty() && m_materialSlots[idx].texture.loadFromFile(path))
                                {
                                    m_materialSlots[idx].texturePath = path;
                                }
                            }
                            ImGui::EndChild();
                        };

                    for (auto i = 0u; i < selectedMeshCount && i < MaxMaterials; ++i)
                    {
                        drawMaterialSlotSkinned(i);
                    }
                }
            }
            ImGui::EndChild(); //material_options


            if (selectedMeshCount)
            {
                ImGui::Text("Materials can be edited after import by double clicking the model in the browser");
                ImGui::NewLine();
                ImGui::Text("Choose Thumbnail");
                helpMarker("The editor will attempt to automatically create a thumbnail for new models, however it can vary in quality so you can choose a custom thumbnail here if you prefer. Should be square, automatically resized to 96x96 px");
                ImGui::SameLine();
                if (ImGui::Button("Browse##thumbnail"))
                {
                    const auto path = cro::FileSystem::openFileDialogue(m_thumbnailPath, "png");
                    if (!path.empty())
                    {
                        m_customThumbnail.loadFromFile(path);
                        m_thumbnailPath = path;
                    }
                }
                if (!m_thumbnailPath.empty())
                {
                    ImGui::Image(m_customThumbnail, { 96.f, 96.f }, { 0.f, 1.f }, { 1.f, 0.f });
                }
                ImGui::NewLine();

                ImGui::Text("Animation Sample Rate");
                helpMarker("Number of keyframes per second to resample the animation on import.\nLower values create smaller model files but may lose detail.\n15-20 is usually reasonable.");
                static float sampleRate = 15.f;
                const auto flags = nodes[m_importNodeIndex].skin == -1 ? ImGuiInputTextFlags_ReadOnly : 0;
                ImGui::SetNextItemWidth((DisplaySize.x / 4.f) - 24.f);
                if (ImGui::InputFloat("##samplerate", &sampleRate, 1.f, 5.f, "%.2f", flags))
                {
                    m_gltfImporter.setAnimationSampleRate(std::clamp(sampleRate, 2.f, 60.f));
                    sampleRate = m_gltfImporter.getAnimationSampleRate();
                }

                static bool addToScene = false;
                ImGui::Checkbox("Add to scene after Import", &addToScene);
                helpMarker("Automatically add this to the skybox once the model is imported");

                ImGui::Checkbox("Duplicate on import", &m_editorSettings.duplicateSkyboxModels);
                helpMarker("If this model is selected to be automatically added to the scene (above) then also import to both day and night scenes, rather than just the active scene");
                
                ImGui::NewLine();
                ImGui::Text("Imported File Name");
                helpMarker("Unique name for the imported file. Existing files with the same name are overwritten! (Existing names are highlighted in orange)");
                ImGui::SetNextItemWidth((DisplaySize.x / 4.f) - 24.f);

                int popcount = 0;
                if (fileExists)
                {
                    popcount++;
                    ImGui::PushStyleColor(ImGuiCol_Text, { 1.f, 0.5f, 0.f, 1.f });
                }
                if (ImGui::InputText("##filename", &m_importFilename, ImGuiInputTextFlags_CallbackCharFilter, filterTextCallback))
                {
                    fileExists = cro::FileSystem::fileExists(getDestPath());
                }
                ImGui::PopStyleColor(popcount);

                if (ImGui::Button("Import Selected Model", {0.f, 80.f}))
                {
                    auto path = importModel();

                    if (addToScene
                        && !path.empty())
                    {
                        addSkyboxModel(path, glm::vec3(0.f));
                    }
                }
            }
            ImGui::EndPopup();
        }
        
        //close button was pressed
        if (!m_showImportModel)
        {
            m_gltfImporter.closeFile();
        }
    }
}

void SkyboxState::showContextMenu(std::int32_t id)
{
    assert(id < ContextID::Count);
    m_contextMenus[id] = true;
    m_waitFrameMenu = true;

    //TODO pick the position here too?
}

void SkyboxState::drawContextMenus()
{
    const auto getCursorPos = 
        [](glm::vec2 displaySize)
        {
            auto mousePos = cro::Mouse::getPosition();
            mousePos -= displaySize / 2.f;// glm::vec2(16.f);

            const auto windowSize = glm::vec2(cro::App::getWindow().getSize());
            mousePos = glm::clamp(mousePos, glm::vec2(0.f), windowSize);

            return mousePos;
        };

    const auto getActiveEntity = 
        [this]()->cro::Entity
        {
            const auto& entities = m_scenes[m_sceneIndex]->getSystem<PropModelSystem>()->getEntities();
            if (!entities.empty())
            {
                return entities[m_skyProperties[m_sceneIndex].selectedModelIndex];
            }
            else
            {
                return {};
            }
        };

    if (m_contextMenus[ContextID::Model])
    {
        //displays a context menu if a model is selected
        auto entity = getActiveEntity();
        if (!entity.isValid())
        {
            m_contextMenus[ContextID::Model] = false;
        }
        else
        {
            static constexpr glm::vec2 DisplaySize = { 266.f, 128.f };
            const auto pos = getCursorPos(DisplaySize);
            ImGui::SetNextWindowPos(pos, ImGuiCond_Appearing);
            ImGui::SetNextWindowSize(DisplaySize);
            ImGui::Begin("##model_window", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoResize);
            ImGui::Text("%s", entity.getComponent<PropModel>().name.c_str());

            //hmmm Selectable only seems to return true when wrapped in a listbox
            if (ImGui::BeginListBox("##funt", {-1.f, -2.f}))
            {
                if (ImGui::Selectable("Copy Transform             (Ctrl+C)"))
                {
                    copyTransform();
                    m_contextMenus[ContextID::Model] = false;
                }
                if (ImGui::Selectable("Paste Transform            (Ctrl+V)"))
                {
                    pasteTransform();
                    m_contextMenus[ContextID::Model] = false;
                }

                if (ImGui::Selectable("Duplicate                  (Ctrl+D)"))
                {
                    duplicateSkyboxModel(false);
                    m_contextMenus[ContextID::Model] = false;
                }

                if (ImGui::Selectable("Duplicate to Other   (Ctrl+Shift+D)"))
                {
                    duplicateSkyboxModel(true);
                    m_contextMenus[ContextID::Model] = false;
                }
                if (ImGui::Selectable("Remove                     (Delete)"))
                {
                    removeModel(m_scenes[m_sceneIndex]->getSystem<PropModelSystem>()->getEntities());
                    m_contextMenus[ContextID::Model] = false;
                }
                ImGui::EndListBox();
            }

            if (!(ImGui::IsItemHovered() || ImGui::IsWindowHovered())
                && !m_waitFrameMenu)
            {
                m_contextMenus[ContextID::Model] = false;
            }
            m_waitFrameMenu = false;
            ImGui::End();
        }
    }

    static constexpr glm::vec2 TxDisplaySize = { ProjectPanelWidth, 70.f };

    if (m_contextMenus[ContextID::Rotation])
    {
        auto entity = getActiveEntity();
        if (!entity.isValid())
        {
            m_contextMenus[ContextID::Rotation] = false;
        }
        else
        {
            const auto pos = getCursorPos(TxDisplaySize);
            ImGui::SetNextWindowPos(pos, ImGuiCond_Appearing);
            ImGui::SetNextWindowSize(TxDisplaySize);
            ImGui::Begin("##rotate_window", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoResize);

            auto& tx = entity.getComponent<cro::Transform>();
            auto scale = tx.getScale();
            ImGui::Text("Rotate %s", entity.getComponent<PropModel>().name.c_str());
            ImGui::SetNextItemWidth(-1.f);
            if (ImGui::SliderFloat("##rotation_quick", &m_skyProperties[m_sceneIndex].selectedModelOrientation[1],
                -cro::Util::Const::PI, cro::Util::Const::PI, "%.2f", ImGuiSliderFlags_ClampOnInput))
            {
                tx.setRotation(glm::quat(m_skyProperties[m_sceneIndex].selectedModelOrientation));
            }
            if (ImGui::IsItemActive())
            {
                m_waitFrameMenu = true;
            }
            if (ImGui::IsItemActivated())
            {
                pushTransform();
            }

            if (!ImGui::IsWindowHovered()
                && !m_waitFrameMenu)
            {
                m_contextMenus[ContextID::Rotation] = false;
            }
            m_waitFrameMenu = false;
            ImGui::End();
        }
    }

    if (m_contextMenus[ContextID::Scale])
    {
        auto entity = getActiveEntity();
        if (!entity.isValid())
        {
            m_contextMenus[ContextID::Scale] = false;
        }
        else
        {
            const auto pos = getCursorPos(TxDisplaySize);
            ImGui::SetNextWindowPos(pos, ImGuiCond_Appearing);
            ImGui::SetNextWindowSize(TxDisplaySize);
            ImGui::Begin("##scale_window", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoResize);

            auto& tx = entity.getComponent<cro::Transform>();
            auto scale = tx.getScale();
            ImGui::Text("Scale %s", entity.getComponent<PropModel>().name.c_str());
            ImGui::SetNextItemWidth(-1.f);
            if (ImGui::SliderFloat("##scale_quick", &scale[0], 0.f, MaxSkyboxScale, "%.2f", ImGuiSliderFlags_ClampOnInput))
            {
                scale[0] = std::clamp(scale[0], 0.f, MaxSkyboxScale);
                scale = glm::vec3(scale[0]);
                tx.setScale(scale);
            }
            if (ImGui::IsItemActive())
            {
                m_waitFrameMenu = true;
            }
            if (ImGui::IsItemActivated())
            {
                pushTransform();
            }

            if (!ImGui::IsWindowHovered()
                && !m_waitFrameMenu)
            {
                m_contextMenus[ContextID::Scale] = false;
            }
            m_waitFrameMenu = false;
            ImGui::End();
        }
    }
}