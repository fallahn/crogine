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
#include "SharedMaterialData.hpp"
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
            std::int32_t flags = 0;
            if ((m_sceneIndex == 0 && m_editorSettings.previewNightMode && t == 1u)
                || (m_sceneIndex == 1 && !m_editorSettings.previewNightMode && t == 0u))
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
                auto& entities = m_scenes[m_sceneIndex]->getSystem<SkyboxModelSystem>()->getEntities();
                if (!entities.empty())
                {
                    selectModel(m_skyProperties[t].selectedModelIndex);
                }

                m_skyProperties[t].requestedCamera = m_editorSettings.skyboxCameraIndices[t];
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
                        const auto visible = m_skyProperties[m_sceneIndex].enableLensFlare;
                        m_wireframeModels[m_sceneIndex][WireframeID::LensFlare].getComponent<cro::Model>().setHidden(!visible);
                        m_skyProperties[m_sceneIndex].lensFlare.getComponent<cro::Callback>().getUserData<LensFlareData>().visible = visible;
                    }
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
                                        selectModel(i);
                                    }
                                }
                            }

                            ImGui::EndListBox();
                        }

                        ImGui::NewLine();
                        /*if (ImGui::Button("Duplicate Selected", {ProjectPanelWidth - 46.f, 0.f}))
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
                        helpMarker("Duplicates all the models into the night scene if this is the day scene and vice versa");*/
                        if (ImGui::Button("Remove Selected", { ProjectPanelWidth - 46.f, 0.f }))
                        {
                            if (cro::FileSystem::showMessageBox("Confirm", "Are you sure you want to remove this model?", cro::FileSystem::YesNo))
                            {
                                m_scenes[m_sceneIndex]->destroyEntity(entities[m_skyProperties[m_sceneIndex].selectedModelIndex]);
                                if (m_skyProperties[m_sceneIndex].selectedModelIndex > 0u)
                                {
                                    m_skyProperties[m_sceneIndex].selectedModelIndex--;
                                }
                            }
                        }
                        helpMarker("Removes the selected model");


                        ImGui::NewLine();
                        ImGui::SeparatorText("Selected Item");
                        ImGui::Text("%s", entities[m_skyProperties[m_sceneIndex].selectedModelIndex].getLabel().c_str());
                        ImGui::RadioButton("Translate", reinterpret_cast<int*>(&m_gizmoMode), (int)ImGuizmo::OPERATION::TRANSLATE);
                        toolTip("Shortcut: T");
                        ImGui::SameLine();
                        ImGui::RadioButton("Rotate", reinterpret_cast<int*>(&m_gizmoMode), (int)ImGuizmo::OPERATION::ROTATE_Y);
                        toolTip("Shortcut: R");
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
                            LogI << "Copied position " << pos << std::endl;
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
                            m_gizmoTransform = tx.getLocalTransform();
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
                            LogI << "Copied rotation " << m_skyProperties[m_sceneIndex].selectedModelOrientation[1] << std::endl;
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
                        if (ImGui::SliderFloat("##scale", &scale[0], 0.f, 10.f, "%.2f", ImGuiSliderFlags_ClampOnInput))
                        {
                            //scale = glm::clamp(scale, glm::vec3(0.f), glm::vec3(10.f));
                            scale = glm::vec3(scale[0]);
                            tx.setScale(scale);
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
                            LogI << "Copied scale " << scale.x << std::endl;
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
                        ImGui::Text("Rotation Speed");
                        helpMarker("This model automatically rotates around its centre point, depending on the current wind speed in game - for clouds or balloons. This ignores any rotation property set above");
                        ImGui::SetNextItemWidth(-1.f);
                        if (ImGui::SliderFloat("##rot_speed", &selectedEnt.getComponent<SkyboxModel>().rotation, 0.f, 8.f, "%.1f", ImGuiSliderFlags_ClampOnInput))
                        {
                            //this is automatically updated by the callback installed when loading the model
                        }
                        
                        //toggle if this model should get darker at night or 'self illuminate' - NOTE skinned models are always darker
                        ImGui::NewLine();
                        if (ImGui::Checkbox("Illuminate From Sky", &selectedEnt.getComponent<SkyboxModel>().skylight))
                        {
                            //switch material - don't forget we need to update the textures
                            for (auto idx : selectedEnt.getComponent<SkyboxModel>().materialIndices)
                            {
                                const auto matID = selectedEnt.getComponent<SkyboxModel>().skylight ? MaterialID::HorizonSun : MaterialID::Horizon;
                                auto material = m_resources.materials.get(m_sharedMaterials.materialIDs[matID]);

                                auto oldMat = selectedEnt.getComponent<cro::Model>().getMaterialData(cro::Mesh::IndexData::Pass::Final, idx);
                                material.properties = oldMat.properties; //hmm is this safe?
                                selectedEnt.getComponent<cro::Model>().setMaterial(idx, material);
                            }
                        }
                        helpMarker("Uses the sky light for illumination, eg gets darker at night. Uncheck this for illuminated models such as buildings or street lights. Ignored by models with skeletal animation");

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

void SkyboxState::drawManipulator()
{
    ImGuizmo::SetOrthographic(m_editorSettings.skyboxCameraIndices[m_sceneIndex] == CameraIndex::Top);
    const auto BrowserHeight = getBrowserHeight(static_cast<float>(cro::App::getWindow().getSize().y));

    ImGuiIO& io = ImGui::GetIO();
    ImGuizmo::SetRect(ProjectPanelWidth, InfoBarHeight + ToolBarHeight , io.DisplaySize.x - ProjectPanelWidth, io.DisplaySize.y - (InfoBarHeight + ToolBarHeight + BrowserHeight));
    
    const auto& entities = m_scenes[m_sceneIndex]->getSystem<SkyboxModelSystem>()->getEntities();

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

void SkyboxState::selectModel(std::uint32_t index)
{
    auto& entities = m_scenes[m_sceneIndex]->getSystem<SkyboxModelSystem>()->getEntities();
    if (!entities.empty())
    {
        //unselect old
        //entities[m_skyProperties[m_sceneIndex].selectedModelIndex].getComponent<cro::Model>().setMaterialProperty(0, "u_editorColour", cro::Colour::Black);
        entities[m_skyProperties[m_sceneIndex].selectedModelIndex].getComponent<SkyboxModel>().selected = false;
        m_skyProperties[m_sceneIndex].selectedModelIndex = index;
        entities[m_skyProperties[m_sceneIndex].selectedModelIndex].getComponent<SkyboxModel>().selected = true;
        //entities[m_skyProperties[m_sceneIndex].selectedModelIndex].getComponent<cro::Model>().setMaterialProperty(0, "u_editorColour", cro::Colour::Red);

        //only pick the euler rotation here, once
        //so that we're always applying it from the UI copy
        m_skyProperties[m_sceneIndex].selectedModelOrientation = glm::eulerAngles(entities[index].getComponent<cro::Transform>().getRotation());
        m_gizmoTransform = entities[index].getComponent<cro::Transform>().getLocalTransform();

        //we keep the scale separate (as it isin the component anyway) to make it easier
        //to extract and apply to the model when the gizmo has rotation
        m_gizmoScale = glm::scale(glm::mat4(1.f), entities[index].getComponent<cro::Transform>().getScale());
    }
}

void SkyboxState::refreshModelLists()
{
    const std::array<std::filesystem::path, ModelInfo::Count> BasePaths =
    {
        "assets/golf/models/skybox",
        m_projectSettings.workingDirectory / "golf/models/skybox" / m_projectSettings.id
    };

    for (auto i = 0; i < ModelInfo::Count; ++i)
    {
        m_modelLists[i].clear();

        auto files = cro::FileSystem::listFiles(BasePaths[i]);
        files.erase(std::remove_if(files.begin(), files.end(), 
            [](const std::filesystem::path& p)
            {
                return p.extension() != ".cmt";
            }), files.end());

        std::sort(files.begin(), files.end());

        for (const auto f : files)
        {
            auto& info = m_modelLists[i].emplace_back();
            info.path = f;
            info.thumbnail = &m_resources.textures.get("assets/editor/images/no_thumb.png"); //TODO generate thumbnails somewhere along the line...
            info.type = i; //hmm not sure if t his is necessary, we could infer from the vector index
        }
    }
}

void SkyboxState::checkModelDragDrop()
{
    auto* vp = ImGui::GetMainViewport();
    if (ImGui::BeginDragDropTargetViewport(vp))
    {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("MODEL"))
        {
            const auto sceneRect = cro::FloatRect(m_renderTargetNode.getComponent<cro::Transform>().getPosition(), glm::vec2(m_sharedMaterials.sceneBuffer.getSize()));
            auto mousePos = cro::Mouse::getPosition();
            mousePos.y = cro::App::getWindow().getSize().y - mousePos.y;

            if (sceneRect.contains(mousePos))
            {
                glm::vec3 worldPos = glm::vec3(0.f);
                switch (m_editorSettings.skyboxCameraIndices[m_sceneIndex])
                {
                default: return;
                case CameraIndex::ThreeDee:
                {
                    //const auto previewPos = m_renderTargetNode.getComponent<cro::Transform>().getPosition();
                    //worldPos = m_skyProperties[m_sceneIndex].cameras[CameraIndex::ThreeDee].getComponent<cro::Camera>().pixelToCoords(cro::Mouse::getPosition()/* - previewPos*/, m_sharedMaterials.sceneBuffer.getSize());

                    //hmmm two problems: one is that we clear the depth buffer that pixelToCoords relies on, the other is that, in what is technically a bug, the function only reads the depth
                    //buffer from the default render buffer, not the one we're actually using on the MRT
                }
                break;
                case CameraIndex::Top:
                    worldPos = mouseToOrthoCoords(m_skyProperties[m_sceneIndex].cameras[CameraIndex::Top], m_sharedMaterials.sceneBuffer.getSize(), m_renderTargetNode.getComponent<cro::Transform>().getPosition());
                    break;
                }
                worldPos.y = 0.f;

                CRO_ASSERT(payload->DataSize == sizeof(ModelInfo), "");
                const auto* data = reinterpret_cast<ModelInfo*>(payload->Data);
                LogI << worldPos << ", " << data->path << std::endl;

                //TODO prepend the source path based on model type eg built in or project
                //TODO add the file to the scene at the location
            }
        }
        ImGui::EndDragDropTarget();
    }
}