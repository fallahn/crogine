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

#include "BushState.hpp"
#include "BushStateConsts.hpp"
#include "EditorUtils.hpp"
#include "SharedMaterialData.hpp"
#include "SharedProjectData.hpp"

#include <crogine/ecs/components/Camera.hpp>
#include <crogine/ecs/systems/ModelRenderer.hpp>

#include <crogine/detail/OpenGL.hpp>

//define this to enable drawing the colliosn object editing
//#define ENABLE_COLLISION

namespace
{
    //TODO is this the same as the value in EditorConsts?
    constexpr float MenuBarHeight = 18.f;
    const std::filesystem::path ConfigFile = "bush_window_states.cfg";

    //TODO move to consts file
    static constexpr float MinRadius = 0.1f;
    static constexpr float MaxRadius = 3.f;
    static constexpr float MaxHeight = 3.5f;
    static constexpr float MaxPos = 6.f;

    static constexpr std::int32_t LabelCount = 4;
}

namespace pv
{
    static constexpr glm::vec2 Size = PreviewTargetSize;
    static constexpr float UVWidth = 1.f / (AtlasSize.x / PreviewTargetSize.x);
    static constexpr float UVHeight = 1.f / (AtlasSize.y / PreviewTargetSize.y);
}

void BushState::drawMenuBar()
{
    if (ImGui::BeginMainMenuBar())
    {
        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem("Import glTF", "Ctrl+I "))
            {
                menuImportModel();
            }
            helpMarker("Import a .glb file to use as a tree model");

            if (ImGui::MenuItem("Open Model", "Ctrl+M "))
            {
                menuOpenModel();
            }
            helpMarker("Open an existing model previously imported from a .glb file");

            if (ImGui::MenuItem("Open Preset", "Ctrl+O "))
            {
                menuOpenPreset();
            }
            helpMarker("Open a previously created preset");

            if (ImGui::MenuItem("Save Preset", "Ctrl+S ", false, m_models[0].isValid()))
            {
                menuSavePreset();
            }
            helpMarker("Save the currently open preset");

            ImGui::Separator();
            if (ImGui::MenuItem("Return To Main Window", "Ctrl+W "))
            {
                menuQuit();
            }
            helpMarker("Return to the course editor window");

            ImGui::EndMenu();
        }


        if (ImGui::BeginMenu("Tools"))
        {
            if (ImGui::MenuItem("Export Billboard", "Ctrl+B ", &m_windows[m_windowIndices[WindowIndex::Billboard]].visible))
            {
                saveWindowStates();
            }
            helpMarker("Render the current tree to a 2D image for use in creating billboards");
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Options"))
        {
            if (ImGui::MenuItem("Change Background Colour"))
            {
                m_editorSettings.drawBackgroundPicker = true;
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Help"))
        {
            if (ImGui::MenuItem("Documentation", "Ctrl+H "))
            {
                m_helpWindow.show(HelpWindow::TabIndex::TreesetEditor);
            }
            helpMarker("View documentation for this window");

            ImGui::MenuItem("Controls", nullptr, &m_windows[m_windowIndices[WindowIndex::Help]].visible);

            ImGui::EndMenu();
        }

        ImGui::EndMainMenuBar();
    }

    //do this here as we assume menu bar is always updated
    handleFileDialogues();
    m_helpWindow.draw();
}

void BushState::drawProperties(bool*)
{
    const glm::vec2 WindowSize = cro::App::getWindow().getSize();
    const float PanelHeight = WindowSize.y - MenuBarHeight - InfoBarHeight;

    ImGui::SetNextWindowSize({ PropertiesPanelWidth, PanelHeight });
    ImGui::SetNextWindowPos({ 0.f, MenuBarHeight + InfoBarHeight });
    if (ImGui::Begin("Properties", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoDecoration))
    {
        ImGui::BeginChild("##properties");
        if (m_models[0].isValid())
        {
            if (m_editorMode.mode == EditorMode::Model)
            {
                ImGui::Text("Model View, Slot %d", m_editorMode.activeSlot + 1);
            }
            else
            {
                ImGui::Text("Preset View, Slot %d", m_editorMode.activeSlot + 1);
            }
            ImGui::NewLine();

            ImGui::Text("Properties");
            if (ImGui::SliderFloat("Leaf Size", &m_treeset.leafSize, 0.01f, 1.f))
            {
                glUseProgram(m_shaderUniforms[BushShaderID::Bush].shaderID);
                glUniform1f(m_shaderUniforms[BushShaderID::Bush].size, m_treeset.leafSize);
            }

            if (ImGui::SliderFloat("Randomness", &m_treeset.randomAmount, 0.f, 1.f))
            {
                glUseProgram(m_shaderUniforms[BushShaderID::Bush].shaderID);
                glUniform1f(m_shaderUniforms[BushShaderID::Bush].randomness, m_treeset.randomAmount);
            }

            if (ImGui::SliderFloat("Scale", &m_treeset.scale, MinModelScale, 3.f))
            {
                m_treeset.scale = std::max(MinModelScale, m_treeset.scale);
                for (auto e : m_models)
                {
                    if (e.isValid())
                    {
                        e.getComponent<cro::Transform>().setScale(glm::vec3(m_treeset.scale));
                    }
                }
            }

            if (ImGui::SliderFloat("Colour Rotation", &m_treeset.colourRotation, 0.f, 1.f))
            {
                glUseProgram(m_shaderUniforms[BushShaderID::Bush].shaderID);
                glUniform1f(m_shaderUniforms[BushShaderID::Bush].colourRotation, m_treeset.colourRotation);
            }

            if (ImGui::ColorEdit3("Colour", &m_treeset.colour[0]))
            {
                glUseProgram(m_shaderUniforms[BushShaderID::Bush].shaderID);
                glUniform3f(m_shaderUniforms[BushShaderID::Bush].colour, m_treeset.colour.r, m_treeset.colour.g, m_treeset.colour.b);
            }

            ImGui::NewLine();
            if (ImGui::Button("Load Palette"))
            {
                showPaletteOpenDialogue();
            }
            auto i = 0;
            for (const auto& swatch : m_palette.getSwatches())
            {
                for (const auto& colour : swatch.colours)
                {
                    ImVec4 c(colour.colour.getVec4());
                    std::string label = colour.name.toAnsiString() + "##" + std::to_string(i);
                    if (ImGui::ColorButton(label.c_str(), c))
                    {
                        m_treeset.colour = { c.x, c.y, c.z };
                        glUseProgram(m_shaderUniforms[BushShaderID::Bush].shaderID);
                        glUniform3f(m_shaderUniforms[BushShaderID::Bush].colour, c.x, c.y, c.z);
                    }

                    if ((i++ % 12) != 11)
                    {
                        ImGui::SameLine();
                    }
                }
            }
            ImGui::NewLine();

            if (m_editorMode.mode == EditorMode::Model)
            {
                ImGui::NewLine();
                if (ImGui::Button("Load Branch Texture", { PropertiesPanelWidth * 0.75f , 0.f }))
                {
                    const auto path = cro::FileSystem::openFileDialogue(m_openFilePaths[OpenDialogueState::Texture], "png;ktx2;jpg;bmp");
                    if (!path.empty())
                    {
                        importBranchTexture(path);
                    }
                }
                helpMarker("Choose the texture to use with the branch material for this model. As this is per-model then this option is only available when loading or importing a model, not a preset");
            }
            ImGui::NewLine();
            if (ImGui::Button("Load Leaf Texture", { PropertiesPanelWidth * 0.75f , 0.f}))
            {
                showTextureOpenDialogue();
            }
            helpMarker("Choose a texture to use for the leaves. Should be greyscale, square and no more than 128px (64px or less is ideal)");
            ImGui::SameLine();
            ImGui::Image(m_leafTexture, { 32.f, 32.f }, { 0.f, 0.f }, { 1.f, 1.f });

            ImGui::NewLine();
            ImGui::SeparatorText("Materials");
            static const std::array<std::string, 2u> Labels = { "Branch", "Leaf" };
            for (i = 0u; i < m_materials.size(); ++i)
            {
                const auto label = "Slot " + std::to_string(i+1);
                if (ImGui::BeginCombo(label.c_str(), Labels[m_materials[i].activeMaterial].c_str()))
                {
                    for (auto j = 0u; j < Labels.size(); ++j)
                    {
                        if (ImGui::Selectable(Labels[j].c_str(), j == m_materials[i].activeMaterial))
                        {
                            m_materials[i].activeMaterial = j;
                            applyMaterial(i);
                        }
                    }

                    ImGui::EndCombo();
                }

                helpMarker("Choose a material for this sub-mesh");
            }



            ImGui::NewLine();
            ImGui::SeparatorText("Preview");
            ImGui::SliderFloat("Wind Strength", &m_windData.direction[1], 0.1f, 1.f);
            if (ImGui::SliderFloat("Wind Direction", &m_windRotation, 0.f, cro::Util::Const::PI))
            {
                auto dir = glm::rotate(glm::quat(0.f, 0.f, 0.f, 1.f), m_windRotation, cro::Transform::Y_AXIS) * glm::vec3(-1.f, 0.f, 0.f);
                m_windData.direction[0] = dir.x;
                m_windData.direction[2] = dir.z;
            }

            if (ImGui::SliderFloat("Rotation", &m_rotation, 0.f, cro::Util::Const::TAU))
            {
                for (auto model : m_models)
                {
                    model.getComponent<cro::Transform>().setRotation(cro::Transform::Y_AXIS, m_rotation);
                }
            }

            static bool showInstanced = false;
            if (ImGui::Checkbox("Instanced", &showInstanced))
            {
                m_models[1].getComponent<cro::Model>().setHidden(showInstanced);
                m_models[2].getComponent<cro::Model>().setHidden(!showInstanced);
            }
#ifdef ENABLE_COLLISION
            if (showInstanced)
            {
                ImGui::PushStyleColor(ImGuiCol_Text, { 1.f, 0.f, 0.f, 1.f });
                ImGui::TextWrapped("%s", "Collision object preview is not available in instanced view.");
                ImGui::PopStyleColor();
            }
            drawCollisionPanel();            
#endif
        }
        else
        {
            //this should never show if we have a model
            //loaded so there's no reason to ask if we want
            //to save the current preset first.
            if (ImGui::Button("Import glTF", {-1.f, 0.f}))
            {
                showImportModelDialogue();
            }
            if (ImGui::Button("Open Model", { -1.f, 0.f }))
            {
                //showModelOpenDialogue();
                m_windows[m_windowIndices[WindowIndex::OpenModel]].visible = true;
            }
            //ImGui::SameLine();
            if (ImGui::Button("Open Preset", { -1.f, 0.f }))
            {
                //showPresetOpenDialogue();
                m_windows[m_windowIndices[WindowIndex::OpenPreset]].visible = true;
            }
        }
        ImGui::EndChild();

    }
    ImGui::End();
}

void BushState::drawCollisionPanel()
{
    ImGui::NewLine();
    ImGui::SeparatorText("Collision");
    if (ImGui::Button("Add Object##col"))
    {
        if (m_collisionObjects.size() < MaxCollisionObjects)
        {
            m_selectedCollisionObject = m_collisionObjects.size();
            auto& obj = m_collisionObjects.emplace_back();
            obj.preview = m_gameScene.createEntity();
            obj.preview.addComponent<cro::Transform>();
            m_collisionDefs[CollisionObject::Sphere]->createModel(obj.preview);
            obj.preview.getComponent<cro::Model>().setRenderFlags(~RenderFlagsBillboard);
            m_models[1].getComponent<cro::Transform>().addChild(obj.preview.getComponent<cro::Transform>());

            obj.preview.addComponent<cro::Callback>().active = true;
            obj.preview.getComponent<cro::Callback>().function =
                [this](cro::Entity e, float)
                {
                    e.getComponent<cro::Model>().setHidden(m_models[1].getComponent<cro::Model>().isHidden());
                };

            selectCollisionObject(m_selectedCollisionObject);
        }
        else
        {
            //TODO show modal saying we reached max objects
        }
    }
    if (!m_collisionObjects.empty())
    {
        ImGui::SameLine();
        if (ImGui::Button("Remove Object##col"))
        {
            //remove selected
            m_gameScene.destroyEntity(m_collisionObjects[m_selectedCollisionObject].preview);
            m_collisionObjects.erase(m_collisionObjects.begin() + m_selectedCollisionObject);

            m_selectedCollisionObject = m_collisionObjects.empty() ? 0 : std::min(m_selectedCollisionObject, m_collisionObjects.size() - 1);
            selectCollisionObject(m_selectedCollisionObject);
        }

        //we have to check this again because we may have removed all the objects with the above button
        if (!m_collisionObjects.empty())
        {
            ImGui::Text("G: Move, R: Rotate, S: Scale");

            //draw listbox
            static const std::array<std::string, CollisionObject::TypeCount> Labels =
            {
                "Sphere", "Cylinder"
            };
            ImGui::NewLine();
            ImGui::Text("Collision Objects");
            ImGui::BeginListBox("##Objects");
            for (auto i = 0u; i < m_collisionObjects.size(); ++i)
            {
                const std::string label = Labels[m_collisionObjects[i].type] + "##" + std::to_string(i);
                if (ImGui::Selectable(label.c_str(), i == m_selectedCollisionObject))
                {
                    selectCollisionObject(i);
                    recentreCamera(m_collisionObjects[i].preview.getComponent<cro::Transform>().getWorldPosition());
                }
            }
            ImGui::EndListBox();

            //draw properties of selected collision object
            ImGui::NewLine();
            ImGui::Text("Shape");
            if (ImGui::BeginCombo("##type", Labels[m_collisionObjects[m_selectedCollisionObject].type].c_str()))
            {
                for (auto i = 0u; i < Labels.size(); ++i)
                {
                    if (ImGui::Selectable(Labels[i].c_str(), i == m_collisionObjects[m_selectedCollisionObject].type))
                    {
                        m_collisionObjects[m_selectedCollisionObject].type = i;

                        auto ent = m_collisionObjects[m_selectedCollisionObject].preview;
                        auto tx = ent.getComponent<cro::Transform>().getLocalTransform();

                        m_gameScene.destroyEntity(ent);

                        ent = m_gameScene.createEntity();
                        ent.addComponent<cro::Transform>().setLocalTransform(tx);
                        m_collisionDefs[i]->createModel(ent);
                        ent.getComponent<cro::Model>().setRenderFlags(~RenderFlagsBillboard);
                        ent.getComponent<cro::Model>().setMaterialProperty(0, "u_colour", CollisionHighlightColour);
                        m_models[1].getComponent<cro::Transform>().addChild(ent.getComponent<cro::Transform>());
                        m_collisionObjects[m_selectedCollisionObject].preview = ent;

                        //TODO ideally we want to keep a separate radius property for cylinders somewhere
                        auto scale = ent.getComponent<cro::Transform>().getScale();
                        scale.y = scale.x;
                        ent.getComponent<cro::Transform>().setScale(scale);

                        //make sureto update the selection highlight
                        selectCollisionObject(m_selectedCollisionObject);
                    }
                }
                ImGui::EndCombo();
            }

            auto& tx = m_collisionObjects[m_selectedCollisionObject].preview.getComponent<cro::Transform>();

            auto pos = tx.getPosition();
            ImGui::NewLine();
            ImGui::Text("Position");
            if (ImGui::SliderFloat3("##Position", &pos[0], -MaxPos, MaxPos))
            {
                pos.x = std::clamp(pos.x, -MaxPos, MaxPos);
                pos.y = std::clamp(pos.y, -MaxPos, MaxPos);
                pos.z = std::clamp(pos.z, -MaxPos, MaxPos);
                tx.setPosition(pos);
            }
            ImGui::SameLine();
            if (ImGui::Button("Reset##pos"))
            {
                pos = glm::vec3(0.f);
                tx.setPosition(pos);
            }
            ImGui::NewLine();

            ImGui::Text("Rotation");
            const auto rotation = tx.getRotation();
            ImGui::Text("%3.2f,%3.2f,%3.2f,%3.2f", rotation.x, rotation.y, rotation.z, rotation.w);
            ImGui::SameLine();
            if (ImGui::Button("Reset##rot"))
            {
                tx.setRotation(cro::Transform::QUAT_IDENTITY);
            }

            ImGui::NewLine();

            //scale X sets the radius, Y the half height
            auto scale = tx.getScale();
            if (m_collisionObjects[m_selectedCollisionObject].type == CollisionObject::Sphere)
            {
                ImGui::Text("Radius");
                if (ImGui::SliderFloat("##Radius", &scale[0], MinRadius, MaxRadius))
                {
                    scale.x = std::clamp(scale.x, 0.1f, MaxRadius);
                    scale.z = scale.y = scale.x;
                    tx.setScale(scale);
                }
            }
            else
            {
                ImGui::Text("Radius");
                if (ImGui::SliderFloat("##Radius", &scale[0], MinRadius, MaxRadius))
                {
                    scale.x = std::clamp(scale.x, 0.1f, MaxRadius);
                    scale.z = scale.x;
                    tx.setScale(scale);
                }
                ImGui::NewLine();
                ImGui::Text("Height");
                if (ImGui::SliderFloat("##Height", &scale[1], MinRadius, MaxHeight))
                {
                    scale.y = std::clamp(scale.y, 0.1f, MaxHeight);
                    tx.setScale(scale);
                }
            }
        }
    }
}

void BushState::drawBillboard(bool* visible)
{
    const glm::vec2 WindowSize = cro::App::getWindow().getSize();
    static constexpr float PanelWidth = 396.f;
    const float PanelHeight = std::min(WindowSize.y - MenuBarHeight - InfoBarHeight, 560.f);

    ImGui::SetNextWindowSize({ PanelWidth, PanelHeight });
    ImGui::SetNextWindowPos({ std::floor(WindowSize.x - PanelWidth), MenuBarHeight + InfoBarHeight});
    if (ImGui::Begin("Create Billboard", visible, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize))
    {
        //check if window was closed
        if (!m_windows[m_windowIndices[WindowIndex::Billboard]].visible)
        {
            saveWindowStates();
        }

        glm::vec2 size(BillboardTargetSize);
        ImGui::Image(m_billboardTexture.getTexture(), { size.x, size.y }, { 0.f, 1.f }, { 1.f, 0.f });

        ImGui::SliderFloat("Leaf Scale", &m_billboardScaleMultiplier, 0.1f, 1.f);

        if (ImGui::SliderFloat("Rotation", &m_rotation, 0.f, cro::Util::Const::TAU))
        {
            for (auto model : m_models)
            {
                model.getComponent<cro::Transform>().setRotation(cro::Transform::Y_AXIS, m_rotation);
            }
        }

        if (ImGui::Button("Save Image"))
        {
            if (!m_saveFilePaths[SaveDialogueState::Billboard].empty())
            {
                m_saveFileBrowser.SetPwd(m_saveFilePaths[SaveDialogueState::Billboard]);
            }
            m_saveFileBrowser.SetTypeFilters({ ".png" });
            m_saveFileBrowser.SetTitle("Save Billboard");
            m_saveFileBrowser.SetInputName("untitled.png");

            m_saveFileBrowser.Open();
            m_saveDialogueState = SaveDialogueState::Billboard;
        }
        helpMarker("Click to save this image to disk. Using the image editor of your choice combine images of each tree, grass and flower into an atlas which can be loaded into the billboard editor.");
    }
    ImGui::End();
}

//void BushState::drawThumbnail(bool* visible)
//{
//    if (ImGui::Begin("Thumbnail", visible))
//    {
//        ImGui::Image(m_thumbnailTexture.getTexture(), { static_cast<float>(ThumbnailSize.x), static_cast<float>(ThumbnailSize.y) }, { 0.f, 1.f }, { 1.f, 0.f });
//    }
//    ImGui::End();
//}

void BushState::drawHelp(bool* visible)
{
    constexpr glm::vec2 WindowSize = { 300.f, 200.f };
    const glm::vec2 WindowPos = glm::vec2(glm::vec2(cro::App::getWindow().getSize()).x - WindowSize.x, MenuBarHeight + InfoBarHeight);

    ImGui::SetNextWindowSize({ WindowSize.x, WindowSize.y });
    ImGui::SetNextWindowPos({ WindowPos.x, WindowPos.y });
    if (ImGui::Begin("Viewport Controls", visible, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize))
    {
        ImGui::Text("Ctrl+Click: Retarget Camera");
        ImGui::Text("Middle Mouse: Pan");
        ImGui::Text("Shift+Middle Mouse: Rotate");
        ImGui::Text("Mouse Wheel: Zoom");
#ifdef ENABLE_COLLISION
        ImGui::NewLine();
        ImGui::Text("G: Translate Collision Object");
        ImGui::Text("R: Rotate Collision Object");
        ImGui::Text("S: Scale Collision Object");
#endif
    }
    ImGui::End();
}

void BushState::selectCollisionObject(std::size_t idx)
{
    idx = std::min(idx, m_collisionObjects.size() - 1);
    m_selectedCollisionObject = idx;

    if (!m_collisionObjects.empty())
    {
        for (auto& o : m_collisionObjects)
        {
            o.preview.getComponent<cro::Model>().setMaterialProperty(0, "u_colour", cro::Colour::White);
        }
        m_collisionObjects[idx].preview.getComponent<cro::Model>().setMaterialProperty(0, "u_colour", CollisionHighlightColour);
    }
}

void BushState::drawCollisionManipulator()
{
    //DEAR FUTURE ME: if this isn't matching the current viewport make sure
    //to update ImGuizmo::SetRect() in drawUI()
    if (!m_collisionObjects.empty())
    {
        auto mode = m_gizmoMode;
        //if we know we only adjust one axis we cam make sure
        //the other 3 always match to maintain radius
        if(mode == ImGuizmo::OPERATION::SCALE
            && m_collisionObjects[m_selectedCollisionObject].type == CollisionObject::Sphere)
        { 
            mode = ImGuizmo::OPERATION::SCALE_Y;
        }

        auto selectedEnt = m_collisionObjects[m_selectedCollisionObject].preview;

        const auto windowSize = glm::vec2(cro::App::getWindow().getSize());
        const auto& cam = m_gameScene.getActiveCamera().getComponent<cro::Camera>();
        auto tx = selectedEnt.getComponent<cro::Transform>().getWorldTransform();
        if (ImGuizmo::Manipulate(&cam.getActivePass().viewMatrix[0][0], &cam.getProjectionMatrix()[0][0], mode, ImGuizmo::MODE::LOCAL, &tx[0][0]))
        {
            selectedEnt.getComponent<cro::Transform>().setLocalTransform(cro::Util::Matrix::getRelativeTransform(selectedEnt.getComponent<cro::Transform>().getParentTransform(), tx));

            //clamp translation and scale
            auto& txComponent = selectedEnt.getComponent<cro::Transform>();
            switch (m_gizmoMode)
            {
            default: break;
            case ImGuizmo::OPERATION::SCALE:
            {
                //This makes weird scalings happen...
                /*auto scale = txComponent.getScale();
                if (m_collisionObjects[m_selectedCollisionObject].type == CollisionObject::Sphere)
                {
                    scale.x = scale.z = std::clamp(scale.y, MinRadius, MaxRadius);
                }
                else
                {
                    scale.x = std::clamp(scale.x, MinRadius, MaxRadius);
                    scale.z = scale.x;
                    scale.y = std::clamp(scale.y, MinRadius, MaxHeight);
                }
                txComponent.setScale(scale);*/
            }
            break;
            case ImGuizmo::OPERATION::TRANSLATE:
            {
                auto pos = txComponent.getPosition();
                pos = glm::clamp(pos, glm::vec3(-MaxPos), glm::vec3(MaxPos));
                txComponent.setPosition(pos);
            }
            break;
            }
        }
    }
}

void BushState::drawViewMainpulator()
{
    static constexpr float ManipSize = 96.f;

    //auto tx = /*glm::inverse*/(m_arcBall.getComponent<cro::Transform>().getLocalTransform());
    //ImGuizmo::ViewManipulate(&tx[0][0], 10.f, ImVec2(ImGui::GetIO().DisplaySize.x - ManipSize, 22.f), {ManipSize, ManipSize}, 0/*x10101010*/);
    //m_arcBall.getComponent<cro::Transform>().setRotation(/*glm::inverse*/(tx));
}

void BushState::drawImportModal(bool* visible)
{
    //static bool fileExists = false;
    static std::int32_t destIdx = 0;
    static std::vector<std::pair<std::string, std::filesystem::path>> labels;

    if (ImGui::OpenPopup("Import Model"))
    {
        createPathList(labels, ".cmb");

        //this is only true on first open
        if (!m_gltfImporter.openFromFile(m_openFilePaths[OpenDialogueState::ImportModel]))
        {
            LogE << "Failed  to import " << m_openFilePaths[OpenDialogueState::ImportModel].filename() << std::endl;
        }
        
        //fileExists = cro::FileSystem::fileExists(labels[destIdx].second);
    }

    static constexpr auto DisplaySize = glm::vec2(580.f, 360.f);
    setModalSizeAndPos(DisplaySize);
    if (ImGui::BeginPopupModal("Import Model", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove))
    {
        const auto& nodes = m_gltfImporter.getNodes();
        if (nodes.empty())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, { 1.f, 0.f , 0.f, 1.f });
            ImGui::Text("No objects were found in the *.glb file");
            ImGui::PopStyleColor();
        }
        else
        {
            static constexpr float PreviewSize = static_cast<float>(PreviewTargetSize.x) * 1.5f;
            //left side
            ImGui::BeginChild("##import", { DisplaySize.x - PreviewSize, DisplaySize.y / 2.f }, ImGuiChildFlags_Borders);
            static std::int32_t selected = 0;
            //ugh because this is static we need to ensure it's always
            //up to date for any given node array size...
            selected = std::min(selected, static_cast<std::int32_t>(nodes.size()) - 1);

            for (auto i = 0u; i < nodes.size(); ++i)
            {
                const auto& node = nodes[i];
                //if (node.mesh != -1)
                {
                    ImGui::RadioButton(node.name.c_str(), &selected, static_cast<std::int32_t>(i));
                    ImGui::SameLine();
                    const auto meshCount = m_gltfImporter.getSubmeshCount(i);
                    if (meshCount > 2)
                    {
                        ImGui::PushStyleColor(ImGuiCol_Text, { 1.f, 0.5f, 0.f, 1.f });
                    }
                    ImGui::Text(" - Submesh count: %u", meshCount);
                    if (meshCount > 2)
                    {
                        ImGui::PopStyleColor();
                        toolTip("Tree models cannot have more than 2 submeshes");
                    }
                }
            }
            ImGui::EndChild();

            ImGui::SameLine();
            //right side
            ImGui::BeginChild("##Preview", { PreviewSize, DisplaySize.y / 2.f });
            ImGui::Image(m_previewAtlas, pv::Size, { destIdx * pv::UVWidth, pv::UVHeight }, { (destIdx * pv::UVWidth) + pv::UVWidth, 0.f });
            toolTip("This model is currently saved in the active slot");
            /*ImGui::PushStyleColor(ImGuiCol_Text, { 1.f, 0.5f, 0.f, 1.f });
            ImGui::Text("Model in this slot will be overwritten!");
            ImGui::PopStyleColor();*/
            ImGui::EndChild(); //preview


            ImGui::NewLine();
            ImGui::Text("Destination:");

            ImGui::SetNextItemWidth(320.f);
            if (ImGui::BeginCombo("##output_slot", labels[destIdx].first.c_str()))
            {
                for (auto i = 0u; i < MaxTreesets; ++i)
                {
                    if (ImGui::Selectable(labels[i].first.c_str(), i == destIdx))
                    {
                        destIdx = i;
                        //fileExists = cro::FileSystem::fileExists(/*createFilePath(i, ".cmt")*/labels[i].second);
                    }
                    helpImage(m_previewAtlas, pv::Size, { i * pv::UVWidth, pv::UVHeight }, { (i * pv::UVWidth) + pv::UVWidth, 0.f });
                }
                ImGui::EndCombo();
            }
            helpMarker("Treesets have up to 4 models - though not necessarily trees (they could be rocks for example). Select which ID this model should be imported to.");

            /*if (fileExists)
            {
                ImGui::SameLine();
                ImGui::PushStyleColor(ImGuiCol_Text, { 1.f, 0.f, 0.f, 1.f });
                ImGui::Text("!! File Exists !!");
                ImGui::PopStyleColor();
            }*/

            static bool convertColour = true;
            if (ImGui::Checkbox("Convert from sRGB", &convertColour))
            {
                m_gltfImporter.setConvertColourspace(convertColour);
            }
            helpMarker("Models exported from Blender will have colours converted to sRGB space. This option will convert the values back to linear space (which we want). Check your modelling software's export options to see if this needs to be applied");

            static bool generateBend = false;
            ImGui::Checkbox("Generate Bend Values", &generateBend);
            helpMarker("Automatically calculates the bend value of branches based on model height, and overwrites values in the vertex blue channel. Best for tall trees (unless manually painted in your 3D editor) rather than models such as rocks which generally don't bend in the wind.");

            static const std::array<std::string, 3u> Options = { "Submesh 1", "Submesh 2", "All" };
            static std::int32_t submeshIndex = 0;
            if (m_gltfImporter.getSubmeshCount(selected) > 1)
            {
                ImGui::SameLine();
                ImGui::SetNextItemWidth(120.f);
                if (ImGui::BeginCombo("##Submesh Selection", Options[submeshIndex].c_str()))
                {
                    for (auto i = 0u; i < Options.size(); ++i)
                    {
                        if (ImGui::Selectable(Options[i].c_str(), i == submeshIndex))
                        {
                            submeshIndex = i;
                        }
                    }

                    ImGui::EndCombo();
                }
                helpMarker("Choose which submeshes to apply this to. Usually this should only be applied to branches and not leaves or solid items such as rocks.");
            }
            else
            {
                submeshIndex = 0;
            }

            ImGui::NewLine();
            if (ImGui::Button("Import##tree"))
            {
                bool doExport = true;
                if (/*fileExists*/cro::FileSystem::fileExists(createFilePath(destIdx, ".cmb")))
                {
                    doExport = cro::FileSystem::showMessageBox("Confirm", "A model at this index already exists, overwrite?", cro::FileSystem::ButtonType::YesNo) == cro::DialogueResult::Yes;
                }


                if (doExport)
                {
                    static constexpr std::uint16_t neededFlags = cro::VertexProperty::UV0 | cro::VertexProperty::Colour;

                    cro::GltfImport::ImportResult output;
                    const auto result = m_gltfImporter.parseGLTFNode(selected, false, output);

                    if (result)
                    {
                        if ((output.attributeFlags & neededFlags) != neededFlags)
                        {
                            cro::FileSystem::showMessageBox("Error", "Model is missing UV or vertex colour information.\nIf this model doesn't move in the wind it should\nstill have colour values, set to black (zero)");
                        }
                        else if (output.indices.size() > 2)
                        {
                            cro::FileSystem::showMessageBox("Error", "Model should have no more than 2 sub-meshes.");
                        }
                        else
                        {
                            if (generateBend)
                            {
                                //calculate the bend colour based on the the vertex height
                                const float bottom = output.aabb[0].y;
                                const float top = output.aabb[1].y;
                                const float height = std::max(top - bottom, 1.8f); //stretching this out effectively means shorter models receive less max bend

                                const auto calcColours =
                                    [&output, height, bottom](const std::vector<std::uint32_t>& indices)
                                    {
                                        //we've checked that the colour property exists
                                        //and we always assume position exists - so here
                                        //we're making yet another assumption that this is
                                        //the correct Y coord and blue channel index...
                                        for (auto index : indices)
                                        {
                                            const auto i = index * output.vertexStride;
                                            const auto y = output.vertexData[i + 1] - bottom;
                                            output.vertexData[i + 5] = /*cro::Util::Easing::easeInSine*/(std::clamp(y / height, 0.f, 1.f));
                                        }
                                    };

                                switch (submeshIndex)
                                {
                                default:
                                    //all
                                    calcColours(output.indices[0]);
                                    calcColours(output.indices[1]);
                                    break;
                                case 0:
                                    calcColours(output.indices[0]);
                                    break;
                                case 1:
                                    calcColours(output.indices[1]);
                                    break;
                                }
                            }

                            exportModel(destIdx, output);
                            //fileExists = true;
                            m_editorMode.activeSlot = destIdx;

                            m_gltfImporter.closeFile();

                            *visible = false;
                            ImGui::CloseCurrentPopup();

                            //hmmm we have to delay this by 1 frame for everything to be updated
                            //TODO as this is common occurrance maybe the delay should be in updatePreview()
                            auto entity = m_gameScene.createEntity();
                            entity.addComponent<cro::Callback>().active = true;
                            entity.getComponent<cro::Callback>().setUserData<std::int32_t>(2);
                            entity.getComponent<cro::Callback>().function =
                                [this](cro::Entity e, float) 
                                {
                                    auto& count = e.getComponent<cro::Callback>().getUserData<std::int32_t>();
                                    count--;

                                    if (count == 0)
                                    {
                                        updatePreview();
                                        e.getComponent<cro::Callback>().active = false;
                                        m_gameScene.destroyEntity(e);
                                    }
                                };
                        }
                    }
                }
            }
            ImGui::SameLine();
        }


        if (ImGui::Button("Close##import"))
        {
            m_gltfImporter.closeFile();

            *visible = false;
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

void BushState::drawOpenModal(bool* visible)
{
    static std::int32_t selectedIndex = 0;
    static std::vector<std::pair<std::string, std::filesystem::path>> pathLabels;



    if (ImGui::OpenPopup("Open Model"))
    {
        createPathList(pathLabels, ".cmt");
    }

    static constexpr auto DisplaySize = glm::vec2(480.f, 320.f);
    setModalSizeAndPos(DisplaySize);
    if (ImGui::BeginPopupModal("Open Model", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove))
    {
        ImGui::TextWrapped("%s", "Choose a model slot to open. If there are no models available then first select the Import Model from the file menu, to import a model to a slot. Note that opening a model is not the same as opening a preset - a single model can be assigned to multiple presets, and loading a model does not contain the material settings saved by a preset.");
        ImGui::NewLine();
        if (ImGui::BeginCombo("##open_model", pathLabels[selectedIndex].first.c_str()))
        {
            for (auto i = 0; i < LabelCount; ++i)
            {
                if (ImGui::Selectable(pathLabels[i].first.c_str(), i == selectedIndex))
                {
                    selectedIndex = i;
                }
                helpImage(m_previewAtlas, pv::Size, { i * pv::UVWidth, pv::UVHeight }, { (i * pv::UVWidth) + pv::UVWidth, 0.f });
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (ImGui::Button("Open Model##tree"))
        {
            if (!pathLabels[selectedIndex].second.empty())
            {
                loadModel(pathLabels[selectedIndex].second);
                setWindowTitle(TitleType::ModelOpened, selectedIndex);
                m_editorMode.activeSlot = selectedIndex;
                *visible = false;
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel##model"))
        {
            *visible = false;
            ImGui::CloseCurrentPopup();
        }

        ImGui::NewLine();
        ImGui::Image(m_previewAtlas, pv::Size, { selectedIndex * pv::UVWidth, pv::UVHeight }, { (selectedIndex * pv::UVWidth) + pv::UVWidth, 0.f });

        ImGui::EndPopup();
    }
}

void BushState::drawSaveModal(bool* visible)
{
    static std::int32_t selectedIndex = 0;
    static std::vector<std::pair<std::string, std::filesystem::path>> pathLabels;

    if (ImGui::OpenPopup("Save Preset"))
    {
        createPathList(pathLabels, ".tst");
        selectedIndex = m_editorMode.activeSlot;
    }


    const auto closeWindow = [this, &visible]()
        {
            //when closing check the dialogue flags and open the new dialogue (or quit) when done
            switch (m_pendingDialogueState)
            {
            default: break;
            case OpenDialogueState::Model:
                m_windows[m_windowIndices[WindowIndex::OpenModel]].visible = true;
                break;
            case OpenDialogueState::ImportModel:
                showImportModelDialogue();
                break;
            case OpenDialogueState::Treeset:
                m_windows[m_windowIndices[WindowIndex::OpenPreset]].visible = true;
                break;
            case OpenDialogueState::Quit:
                requestStackPop();
                break;
            }
            m_pendingDialogueState = OpenDialogueState::None;

            *visible = false;
            ImGui::CloseCurrentPopup();
        };


    static constexpr auto DisplaySize = glm::vec2(480.f, 320.f);
    setModalSizeAndPos(DisplaySize);
    if (ImGui::BeginPopupModal("Save Preset", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove))
    {
        ImGui::TextWrapped("Save the current settings to a preset at the selected slot. Presets include the leaf texture, colour and size, but the branch texture is saved with the model, not the preset. Note that if this slot is not empty the current preset will be overwritten in that slot!");
        ImGui::NewLine();
        if (ImGui::BeginCombo("##open_model", pathLabels[selectedIndex].first.c_str()))
        {
            for (auto i = 0; i < LabelCount; ++i)
            {
                if (ImGui::Selectable(pathLabels[i].first.c_str(), i == selectedIndex))
                {
                    selectedIndex = i;
                }
                helpImage(m_previewAtlas, pv::Size, { i * pv::UVWidth, 1.f }, { (i * pv::UVWidth) + pv::UVWidth, pv::UVHeight });
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (ImGui::Button("Save Preset##tree"))
        {
            if (pathLabels[selectedIndex].second.empty())
            {
                pathLabels[selectedIndex].second = createFilePath(selectedIndex, ".tst");
            }

            savePreset(pathLabels[selectedIndex].second);
            setWindowTitle(TitleType::PresetOpened, selectedIndex);
            m_editorMode.activeSlot = selectedIndex;
            closeWindow();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel##model"))
        {
            closeWindow();
        }

        ImGui::NewLine();
        ImGui::Image(m_previewAtlas, pv::Size, { selectedIndex * pv::UVWidth, 1.f }, { (selectedIndex * pv::UVWidth) + pv::UVWidth, pv::UVHeight });
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Text, { 1.f, 0.5f, 0.f, 1.f });
        ImGui::Text("This will be overwritten if it is not empty!");
        ImGui::PopStyleColor();

        ImGui::EndPopup();
    }
}

void BushState::drawPresetModal(bool* visible)
{
    static std::int32_t selectedIndex = 0;
    static std::vector<std::pair<std::string, std::filesystem::path>> pathLabels;

    if (ImGui::OpenPopup("Open Preset"))
    {
        createPathList(pathLabels, ".tst");
    }

    static constexpr auto DisplaySize = glm::vec2(480.f, 260.f);
    setModalSizeAndPos(DisplaySize);
    if (ImGui::BeginPopupModal("Open Preset", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove))
    {
        ImGui::TextWrapped("Opens a previously saved preset which can then be configured and saved in an existing slot or a new one.");
        ImGui::NewLine();
        if (ImGui::BeginCombo("##open_model", pathLabels[selectedIndex].first.c_str()))
        {
            for (auto i = 0; i < LabelCount; ++i)
            {
                if (ImGui::Selectable(pathLabels[i].first.c_str(), i == selectedIndex))
                {
                    selectedIndex = i;
                }
                helpImage(m_previewAtlas, pv::Size, { i * pv::UVWidth, 1.f }, { (i * pv::UVWidth) + pv::UVWidth, pv::UVHeight });
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (ImGui::Button("Open Preset##tree"))
        {
            if (!pathLabels[selectedIndex].second.empty())
            {
                loadPreset(pathLabels[selectedIndex].second);
                setWindowTitle(TitleType::PresetOpened, selectedIndex);
                m_editorMode.activeSlot = selectedIndex;
                *visible = false;
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel##model"))
        {
            *visible = false;
            ImGui::CloseCurrentPopup();
        }
        
        ImGui::NewLine();
        ImGui::Image(m_previewAtlas, pv::Size, { selectedIndex * pv::UVWidth, 1.f }, { (selectedIndex * pv::UVWidth) + pv::UVWidth, pv::UVHeight });
        ImGui::EndPopup();
    }
}

std::filesystem::path BushState::createFilePath(std::int32_t index, const std::string& extension) const
{
    return m_projectSettings.workingDirectory / "golf/treesets" / m_projectSettings.id / (std::to_string(index) + extension);
}

void BushState::createPathList(std::vector<std::pair<std::string, std::filesystem::path>>& pathLabels, const std::string& extension) const
{
    pathLabels.clear();
    for (auto i = 0; i < LabelCount; ++i)
    {
        const auto path = createFilePath(i, extension);
        const auto idxStr = std::to_string(i + 1);
        if (cro::FileSystem::fileExists(path))
        {
            pathLabels.emplace_back("Slot " + idxStr, path);
        }
        else
        {
            pathLabels.emplace_back("Slot " + idxStr + " (empty)", std::filesystem::path());
        }
    }
}

void BushState::showImportModelDialogue()
{
    const auto path = cro::FileSystem::openFileDialogue(m_openFilePaths[OpenDialogueState::ImportModel], "glb");
    if (!path.empty())
    {
        //note that this path is read by the import dialogue!!
        m_openFilePaths[OpenDialogueState::ImportModel] = path;
        m_windows[m_windowIndices[WindowIndex::ImportModel]].visible = true;
    }
}

void BushState::showModelOpenDialogue()
{
    //track path of last opened model
    if (!m_openFilePaths[OpenDialogueState::Model].empty())
    {
        m_openFileBrowser.SetPwd(m_openFilePaths[OpenDialogueState::Model]);
    }
    m_openFileBrowser.SetTypeFilters({ ".cmt" });
    m_openFileBrowser.SetTitle("Open Model");

    m_openFileBrowser.Open();
    m_openDialogueState = OpenDialogueState::Model;
}

void BushState::showPresetOpenDialogue()
{
    if (!m_openFilePaths[OpenDialogueState::Treeset].empty())
    {
        m_openFileBrowser.SetPwd(m_openFilePaths[OpenDialogueState::Treeset]);
    }
    m_openFileBrowser.SetTypeFilters({ ".tst" });
    m_openFileBrowser.SetTitle("Open Preset");

    m_openFileBrowser.Open();
    m_openDialogueState = OpenDialogueState::Treeset;
}

void BushState::showPaletteOpenDialogue()
{
    if (!m_openFilePaths[OpenDialogueState::Palette].empty())
    {
        m_openFileBrowser.SetPwd(m_openFilePaths[OpenDialogueState::Palette]);
    }

    m_openFileBrowser.SetTypeFilters({ ".ase" });
    m_openFileBrowser.SetTitle("Load Palette");

    m_openFileBrowser.Open();
    m_openDialogueState = OpenDialogueState::Palette;
}

void BushState::showTextureOpenDialogue()
{
    if (!m_openFilePaths[OpenDialogueState::Texture].empty())
    {
        m_openFileBrowser.SetPwd(m_openFilePaths[OpenDialogueState::Texture]);
    }

    m_openFileBrowser.SetTypeFilters({ ".png", ".ktx2", ".jpg" });
    m_openFileBrowser.SetTitle("Load Texture");

    m_openFileBrowser.Open();
    m_openDialogueState = OpenDialogueState::Texture;
}

void BushState::showPresetSaveDialogue(std::int32_t dialogueToOpen)
{
    cro::FileSystem::showMessageBox("Whoops!", "Replace this with the preset modal\n(or remove this message if you've already done so)");
    if (!m_saveFilePaths[SaveDialogueState::Treeset].empty())
    {
        m_saveFileBrowser.SetPwd(m_saveFilePaths[SaveDialogueState::Treeset]);
    }
    m_saveFileBrowser.SetTypeFilters({ ".tst" });
    m_saveFileBrowser.SetTitle("Save Treeset");
    //TODO find out why this doesn't work
    m_saveFileBrowser.SetInputName(m_lastTreeset.string());


    m_saveFileBrowser.Open();
    m_saveDialogueState = SaveDialogueState::Treeset;
    m_pendingDialogueState = dialogueToOpen;
}

void BushState::handleFileDialogues()
{
    //updates the drawlist - has to be called first else IsOpened() is always false
    m_openFileBrowser.Display();

    if (m_openFileBrowser.IsOpened())
    {
        if (m_openFileBrowser.HasSelected())
        {
            const auto path = m_openFileBrowser.GetSelected();

            switch (m_openDialogueState)
            {
            default: break;
            case OpenDialogueState::Model:
                loadModel(path);
                break;
            case OpenDialogueState::Treeset:
                loadPreset(path);
                m_saveFilePaths[SaveDialogueState::Treeset] = m_openFileBrowser.GetPwd();
                break;
            case OpenDialogueState::Palette:
                m_palette.loadFromFile(path);
                break;
            case OpenDialogueState::Texture:
            {
                cro::Texture temp;
                if (!temp.loadFromFile(path))
                {
                    cro::FileSystem::showMessageBox("Error", "Failed to open texture");
                    break;
                }
                else
                {
                    static constexpr std::uint32_t MaxTextureSize = 128u;
                    if (temp.getSize().x > MaxTextureSize || temp.getSize().y > MaxTextureSize)
                    {
                        cro::FileSystem::showMessageBox("Error", "Maximum texture size is 128px");
                        break;
                    }
                    else if (temp.getSize().x != temp.getSize().y)
                    {
                        cro::FileSystem::showMessageBox("Error", "Texture must be square");
                        break;
                    }
                    else
                    {
                        //m_leafTexture.swap(temp); //on the face of it this seems simple but actually messes up all the material bindings
                        m_leafTexture.loadFromFile(path);
                        m_textureSourcePath = path.parent_path();
                        m_treeset.texturePath = path.filename();
                    }
                }
            }
                break;
            }
            m_openFilePaths[m_openDialogueState] = m_openFileBrowser.GetPwd();
            saveWindowStates();

            m_openDialogueState = OpenDialogueState::None;
            m_openFileBrowser.ClearSelected();
        }
    }


    m_saveFileBrowser.Display();

    if (m_saveFileBrowser.IsOpened())
    {
        if (m_saveFileBrowser.HasSelected())
        {
            auto path = m_saveFileBrowser.GetSelected();
            if (!path.has_extension() || path.extension() != "tst")
            {
                path.replace_extension("tst");
            }
            m_saveFileBrowser.ClearSelected();

            //TODO this needs to be a modal
            if (cro::FileSystem::fileExists(path)
                && cro::FileSystem::showMessageBox("Confirm", "File Exists, Overwrite?", cro::FileSystem::YesNo) == cro::DialogueResult::No)
            {
                m_saveDialogueState = SaveDialogueState::None;
                return;
            }

            switch (m_saveDialogueState)
            {
            default: break;
            case SaveDialogueState::Treeset:
                savePreset(path);
                break;
            case SaveDialogueState::Billboard:
                m_billboardTexture.saveToFile(path);
                break;
            }

            m_saveFilePaths[m_saveDialogueState] = m_saveFileBrowser.GetPwd();
            saveWindowStates();
            m_saveDialogueState = SaveDialogueState::None;

            switch (m_pendingDialogueState)
            {
            default: break;
            case OpenDialogueState::Model:
                showModelOpenDialogue();
                break;
            case OpenDialogueState::Treeset:
                showPresetOpenDialogue();
                break;
            case OpenDialogueState::Quit:
                requestStackPop();
                break;
            case OpenDialogueState::CourseEditor:
                //requestStackClear();
                //requestStackPush(StateID::EditorCourse);
                break;
            case OpenDialogueState::HoleEditor:
                //requestStackClear();
                //requestStackPush(StateID::EditorHole);
                break;
            }
            m_pendingDialogueState = OpenDialogueState::None;
        }
    }
}

void BushState::menuImportModel()
{
    if (m_models[1].isValid()
        && cro::FileSystem::showMessageBox("Save Settings", "Do you want to save the current treeset first?", cro::FileSystem::YesNo) == cro::DialogueResult::Yes)
    {
        m_windows[m_windowIndices[WindowIndex::SavePreset]].visible = true;
        //we need to flag that we want the open model dialog shown afterwards
        m_pendingDialogueState = OpenDialogueState::ImportModel;
    }
    else
    {
        showImportModelDialogue();
    }
}

void BushState::menuOpenModel()
{
    if (m_models[1].isValid()
        && cro::FileSystem::showMessageBox("Save Settings", "Do you want to save the current treeset first?", cro::FileSystem::YesNo) == cro::DialogueResult::Yes)
    {
        //shows save option first
        //showPresetSaveDialogue(OpenDialogueState::Model);
        m_windows[m_windowIndices[WindowIndex::SavePreset]].visible = true;
        //we need to flag that we want the open model dialog shown afterwards
        m_pendingDialogueState = OpenDialogueState::Model;
    }
    else
    {
        //showModelOpenDialogue(); //shows general browse dialogue. Save this for later :)
        m_windows[m_windowIndices[WindowIndex::OpenModel]].visible = true;
    }
}

void BushState::menuOpenPreset()
{
    if (m_models[1].isValid()
        && cro::FileSystem::showMessageBox("Save Settings", "Do you want to save the current treeset first?", cro::FileSystem::YesNo) == cro::DialogueResult::Yes)
    {
        //shows save option first
        //showPresetSaveDialogue(OpenDialogueState::Treeset);
        m_windows[m_windowIndices[WindowIndex::SavePreset]].visible = true;
        m_pendingDialogueState = OpenDialogueState::Treeset;
    }
    else
    {
        //showPresetOpenDialogue();
        m_windows[m_windowIndices[WindowIndex::OpenPreset]].visible = true;
    }
}

void BushState::menuSavePreset()
{
    //showPresetSaveDialogue();
    m_windows[m_windowIndices[WindowIndex::SavePreset]].visible = m_models[0].isValid();
}

void BushState::menuBillboardWindow()
{
    m_windows[m_windowIndices[WindowIndex::Billboard]].visible = 
        !m_windows[m_windowIndices[WindowIndex::Billboard]].visible;
    saveWindowStates();
}

void BushState::menuQuit()
{
    if (const auto result = cro::FileSystem::showMessageBox("Save Settings", "Do you want to save the current treeset first?", cro::FileSystem::YesNoCancel); result == cro::DialogueResult::Yes)
    {
        //showPresetSaveDialogue(OpenDialogueState::Quit);
        m_windows[m_windowIndices[WindowIndex::SavePreset]].visible = true;
        m_pendingDialogueState = OpenDialogueState::Quit;
    }
    else if (result == cro::DialogueResult::Cancel)
    {
        return;
    }
    else
    {
        requestStackPop();
    }
}

void BushState::loadWindowStates()
{
    //this must happen after registerWindows() has been called!!
    cro::ConfigFile cfg;
    if (cfg.loadFromFile(cro::App::getPreferencePath() / ConfigFile))
    {
        const auto& props = cfg.getProperties();
        for (const auto& prop : props)
        {
            const auto& name = prop.getName();
            if (name == "billboard_state")
            {
                m_windows[m_windowIndices[WindowIndex::Billboard]].visible = prop.getValue<bool>();
            }
            else if (name == "open_model")
            {
                m_openFilePaths[OpenDialogueState::Model] = prop.getValue<std::filesystem::path>();
            }
            else if (name == "open_treeset")
            {
                m_openFilePaths[OpenDialogueState::Treeset] = prop.getValue<std::filesystem::path>();
            }
            else if (name == "open_palette")
            {
                m_openFilePaths[OpenDialogueState::Palette] = prop.getValue<std::filesystem::path>();
            }
            else if (name == "open_texture")
            {
                m_openFilePaths[OpenDialogueState::Texture] = prop.getValue<std::filesystem::path>();
            }
            else if (name == "import_model")
            {
                m_openFilePaths[OpenDialogueState::ImportModel] = prop.getValue<std::filesystem::path>();
            }

            else if (name == "save_treeset")
            {
                m_saveFilePaths[SaveDialogueState::Treeset] = prop.getValue<std::filesystem::path>();
            }
            else if (name == "save_billboard")
            {
                m_saveFilePaths[SaveDialogueState::Billboard] = prop.getValue<std::filesystem::path>();
            }
        }
    }
}

void BushState::saveWindowStates()
{
    cro::ConfigFile cfg;
    cfg.addProperty("billboard_state").setValue(m_windows[m_windowIndices[WindowIndex::Billboard]].visible);

    if (!m_openFilePaths[OpenDialogueState::Model].empty())
    {
        cfg.addProperty("open_model").setValue(m_openFilePaths[OpenDialogueState::Model]);
    }

    if (!m_openFilePaths[OpenDialogueState::Treeset].empty())
    {
        cfg.addProperty("open_treeset").setValue(m_openFilePaths[OpenDialogueState::Treeset]);
    }

    if (!m_openFilePaths[OpenDialogueState::Palette].empty())
    {
        cfg.addProperty("open_palette").setValue(m_openFilePaths[OpenDialogueState::Palette]);
    }

    if (!m_openFilePaths[OpenDialogueState::Texture].empty())
    {
        cfg.addProperty("open_texture").setValue(m_openFilePaths[OpenDialogueState::Texture]);
    }

    if (!m_openFilePaths[OpenDialogueState::ImportModel].empty())
    {
        cfg.addProperty("import_model").setValue(m_openFilePaths[OpenDialogueState::Texture]);
    }

    if (!m_saveFilePaths[SaveDialogueState::Treeset].empty())
    {
        cfg.addProperty("save_treeset").setValue(m_saveFilePaths[SaveDialogueState::Treeset]);
    }

    if (!m_saveFilePaths[SaveDialogueState::Billboard].empty())
    {
        cfg.addProperty("save_billboard").setValue(m_saveFilePaths[SaveDialogueState::Billboard]);
    }

    cfg.saveToFile(cro::App::getPreferencePath() / ConfigFile);
}

void BushState::setWindowTitle(std::int32_t type, std::int32_t slot)
{
    const std::string SlotStr = std::to_string(slot + 1);
    const auto TitleString = "Super Video Golf - Treeset Editor (" + m_projectSettings.name + ")";
    cro::String title;

    if (type == TitleType::ModelOpened)
    {
        title = TitleString + " - Model " + SlotStr + " ";
        title += std::uint32_t(0x1F527);
    }
    else if (type == TitleType::PresetOpened)
    {
        title = TitleString + " - Preset " + SlotStr + " ";
        title += std::uint32_t(0x1F332);
    }
    cro::App::getWindow().setTitle(title.toUtf8Char());
}