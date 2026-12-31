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

#include "CourseState.hpp"
#include "EditorUtils.hpp"
#include "../golf/GameConsts.hpp"

#include <crogine/audio/sound_system/MusicPlayer.hpp>
#include <crogine/ecs/components/AudioEmitter.hpp>
#include <crogine/ecs/components/Camera.hpp>
#include <crogine/ecs/components/Transform.hpp>

namespace
{

}

void CourseState::drawMenuBar()
{
    //ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, 16));
    if (ImGui::BeginMainMenuBar())
    {
        const auto enabled = !m_projectSettings.id.empty();

        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem("New Project", "Ctrl+N "))
            {
                menuNewProject();
            }
            helpMarker("Create a new golf course project");

            if (ImGui::MenuItem("Open Project", "Ctrl+O "))
            {
                menuOpenProject();
            }
            helpMarker("Open an existing golf course project");

            if (ImGui::MenuItem("Save Project", "Ctrl+S ", false, !m_projectSettings.workingDirectory.empty()))
            {
                saveProject(m_projectSettings.workingDirectory);
            }
            helpMarker("Save the currently open golf course project");

            if (ImGui::MenuItem("Export Project", "Ctrl+E ", nullptr, enabled))
            {
                exportProject();
            }
            helpMarker("Export the project directory to a game file. Existing exported projects are automatically overwritten!");

            //if not empty history display recent projects
            if (!m_history.empty())
            {
                if (ImGui::BeginMenu("Recent"))
                {
                    for (const auto& item : m_history)
                    {
                        if (ImGui::MenuItem(item.filename().string().c_str()))
                        {
                            menuConfirmThenOpen(item);
                        }
                    }
                    ImGui::EndMenu();
                }
            }

            if (ImGui::MenuItem("Quit", "Ctrl+Q"))
            {
                confirmQuit();
            }

            ImGui::EndMenu();
        }


        if (ImGui::BeginMenu("Tools"))
        {
            if (ImGui::MenuItem("Add Hole", "Shift+H ", false, enabled && m_courseData.holePaths.back().empty()))
            {
                requestStackPush(StateID::EditorHole);
            }
            helpMarker("Opens the new hole window");

            if (ImGui::MenuItem("Billboard Editor", "Shift+B ", false, enabled))
            {
                requestStackPush(StateID::EditorBillboard);
            }
            helpMarker("Opens the billboard editor window");

            if (ImGui::MenuItem("Treeset Editor", "Shift+T ", false, enabled))
            {
                requestStackPush(StateID::EditorBush);
            }
            helpMarker("Opens the treeset editor window");

            if (ImGui::MenuItem("Shrub Editor", "Shift+S ", false, enabled))
            {
                menuShowShrubEditor();
            }
            helpMarker("Combine treesets and billboards with grass colour properties to create foliage for the current course");

            if (ImGui::MenuItem("Skybox Editor", "Shift+K ", false, enabled))
            {
                requestStackPush(StateID::EditorSkybox);
            }
            helpMarker("Layout prop models and configure sky colours for the skybox");

            if (ImGui::MenuItem("Audio Editor", "Shift+A ", false, enabled))
            {
                menuShowAudioEditor();
            }
            helpMarker("Opens the audioscape editor window");

            ImGui::EndMenu();
        }
        
        if (ImGui::BeginMenu("Options"))
        {
            if (ImGui::MenuItem("Change Background Colour"))
            {
                m_editorSettings.drawBackgroundPicker = true;
            }

            if (ImGui::MenuItem("Preferences", "F1", cro::Console::isVisible()))
            {
                cro::Console::show(cro::Console::TabIndex::Video);
            }

            if (ImGui::MenuItem("Show FPS Overlay", "Ctrl+F1", cro::Console::getOverlayVisible()))
            {
                cro::Console::setOverlayVisible(!cro::Console::getOverlayVisible());
                cro::Console::setOverlayCorner(3);
            }

            static const std::array Details =
            {
                std::string("1"),
                std::string("2"),
                std::string("3")
            };
            static const std::array DetailShortcuts =
            {
                std::string("Ctrl+1"),
                std::string("Ctrl+2"),
                std::string("Ctrl+3"),
            };
            if (ImGui::BeginMenu("Overlay Level"))
            {
                for (auto i = 0; i < 3; ++i)
                {
                    if (ImGui::MenuItem(Details[i].c_str(), DetailShortcuts[i].c_str(), cro::Console::getOverlayLevel() == i))
                    {
                        cro::Console::setOverlayLevel(i);
                    }
                }
                ImGui::EndMenu();
            }

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Help"))
        {
            if (ImGui::MenuItem("Documentation", "Ctrl+H "))
            {
                m_helpWindow.show(HelpWindow::TabIndex::CourseEditor);
            }
            helpMarker("View documentation for this window");

            if (ImGui::MenuItem("About"))
            {
                menuShowAboutBox();
            }

            ImGui::EndMenu();
        }

        ImGui::EndMainMenuBar();
    }
    //ImGui::PopStyleVar();
}

void CourseState::drawNewProject()
{
    if (ImGui::OpenPopup("New Project##new_project"))
    {
        m_newProjectBuffer = {};
    }

    setModalSizeAndPos();
    if (ImGui::BeginPopupModal("New Project##new_project", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove))
    {
        ImGui::BeginChild("##padding_top", { 278.f, 22.f });
        if (m_newProjectBuffer.workingDirectory.empty())
        {
            ImGui::Text("Project Directory: None Set");
        }
        else
        {
            ImGui::Text("Project Directory: %s", U8PATH_CAST(m_newProjectBuffer.workingDirectory));
            toolTip(U8PATH_CAST(m_newProjectBuffer.workingDirectory));
        }
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("##button_top", { 0.f, 22.f });
        if (ImGui::Button("Choose##new_project"))
        {
            //browse folder
            m_newProjectBuffer.workingDirectory = cro::FileSystem::openFolderDialogue(
                m_newProjectBuffer.workingDirectory.empty() ? 
                m_editorSettings.lastLoadDirectory.empty() ? std::filesystem::current_path() : m_editorSettings.lastLoadDirectory
                : m_newProjectBuffer.workingDirectory);
        }
        helpMarker("Choose a directory in which the project will be created. The directory must be empty. As many of the project files are text based (with the exeption of images, audio and 3D models) the project directory is ideal for version control systems such as git. Highly recommended!");
        ImGui::EndChild();


        //project name
        ImGui::Text("Name:  ");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(277.f);
        static cro::String conversionBuffer; //hack to convert to proper characters where we can check limit
        if (ImGui::InputText("##Name:new_project", &m_newProjectBuffer.name))
        {
            conversionBuffer = m_newProjectBuffer.name;
            if (conversionBuffer.size() > MaxProjectNameChars)
            {
                conversionBuffer = conversionBuffer.substr(0, MaxProjectNameChars);
                m_newProjectBuffer.name = conversionBuffer.toUtf8Char();
            }
        }
        helpMarker("Choose a name for this project. It doesn't appear anywhere in the game and can be anything you like.");

        //project author
        ImGui::Text("Author:");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(277.f);
        if (ImGui::InputText("##author", &m_newProjectBuffer.author))
        {
            conversionBuffer = m_newProjectBuffer.author;
            if (conversionBuffer.size() > MaxProjectNameChars / 4)
            {
                conversionBuffer = conversionBuffer.substr(0, MaxProjectNameChars / 4);
                m_newProjectBuffer.author = conversionBuffer.toUtf8Char();
            }
        }
        helpMarker("Fill out any author and copyright information here.");


        ImGui::NewLine();
        ImGui::NewLine();
        ImGui::BeginChild("##padding", {220.f, 22.f});
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("##buttons", {0.f, 22.f});
        if (ImGui::Button("Create##new_project"))
        {
            if (m_newProjectBuffer.workingDirectory.empty())
            {
                cro::FileSystem::showMessageBox("Error", "Project directory not set");
            }
            else if (m_newProjectBuffer.name.empty())
            {
                cro::FileSystem::showMessageBox("Error", "Project name not set");
            }
            else if (m_newProjectBuffer.author.empty())
            {
                cro::FileSystem::showMessageBox("Error", "Project author not set");
            }
            else
            {
                //check folder is empty
                const auto files = cro::FileSystem::listFiles(m_newProjectBuffer.workingDirectory);
                const auto dirs = cro::FileSystem::listDirectories(m_newProjectBuffer.workingDirectory);

                //adding the hash to the timestamp should *mostly* create a unique
                //value, even when projects have the same name.
                const auto hid = std::hash<std::string>{}(m_newProjectBuffer.name);
                const auto ts = std::time(nullptr);

                const auto projectDir = std::to_string(hid + ts);
                m_newProjectBuffer.id = projectDir;

                if (files.empty() && dirs.empty())
                {
                    const std::array Paths = getProjectDirectories(projectDir);                    

                    //create directory tree
                    std::error_code ec;
                    for (const auto& path : Paths)
                    {
                        std::filesystem::create_directory(m_newProjectBuffer.workingDirectory / path, ec);
                        if (ec)
                        {
                            break;
                        }
                    }

                    if (ec)
                    {
                        cro::FileSystem::showMessageBox("Error", "Failed creating project directory. Make sure you have permissions to do so.");
                        LogW << "Failed creating project at " << m_newProjectBuffer.workingDirectory << " - reason: " << ec.message() << std::endl;
                    }
                    else
                    {
                        m_courseData = {};

                        //save project to create the settings file
                        m_projectSettings = m_newProjectBuffer;
                        saveProject(m_newProjectBuffer.workingDirectory);

                        //call loadProject() which treats
                        //as if loading an existing project
                        //eg resets existing settings
                        loadProject(m_newProjectBuffer.workingDirectory);

                        cro::FileSystem::showMessageBox("Success", "Project created successfully");
                        ImGui::CloseCurrentPopup();
                        m_windowStates[WindowID::NewProject].first = false;
                    }
                }
                else
                {
                    cro::FileSystem::showMessageBox("Error", "Project directory is not empty");
                }
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
        {
            ImGui::CloseCurrentPopup();
            m_windowStates[WindowID::NewProject].first = false;
        }
        ImGui::EndChild();

        ImGui::EndPopup();
    }
}

void CourseState::drawProjectProperties()
{
    beginPropertiesPanel("ProjectProperties");

    //display title
    ImGui::Text("Display Title");
    helpMarker("The name of the course to display in game. Max 34 chars");
    ImGui::SetNextItemWidth(-1.f);
    if (ImGui::InputText("##dName", &m_courseData.displayTitleBuffer))
    {
        //urrrg such string conversion. If we weren't clamping the length here
        //it might be better to just set the cro::String once when saving the cfg
        m_courseData.displayTitle = cro::String::fromUtf8(m_courseData.displayTitleBuffer.begin(), m_courseData.displayTitleBuffer.end());
        if (m_courseData.displayTitle.size() > MaxDescChar)
        {
            m_courseData.displayTitle = m_courseData.displayTitle.substr(0, MaxDescChar);
            m_courseData.displayTitleBuffer = m_courseData.displayTitle.toUtf8Char();
        }
    }

    //display description
    ImGui::NewLine();
    ImGui::Text("Display Description");
    helpMarker("The description of the course to display in game. Max 34 chars");
    ImGui::SetNextItemWidth(-1.f);
    if (ImGui::InputText("##dDesc", &m_courseData.displayDescriptionBuffer))
    {
        m_courseData.displayDescription = cro::String::fromUtf8(m_courseData.displayDescriptionBuffer.begin(), m_courseData.displayDescriptionBuffer.end());
        if (m_courseData.displayDescription.size() > MaxDescChar)
        {
            m_courseData.displayDescription = m_courseData.displayDescription.substr(0, MaxDescChar);
            m_courseData.displayDescriptionBuffer = m_courseData.displayDescription.toUtf8Char();
        }
    }

    ImGui::NewLine();
    if (ImGui::CollapsingHeader("Theme", ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Framed))
    {
        //skybox
        if (!m_skyboxFiles.empty())
        {
            ImGui::NewLine();
            ImGui::Text("Skybox");
            helpMarker("Select a skybox to use with this course. The selection of skyboxes includes the default ones provided with the game as well as any authoured for this project using the skybox editor");

            ImGui::SetNextItemWidth(-1.f);
            if (ImGui::BeginCombo("##skybox", m_skyboxFiles[m_skyboxIndex].filename().string().c_str()))
            {
                for (auto i = 0u; i < m_skyboxFiles.size(); ++i)
                {
                    if (ImGui::Selectable(m_skyboxFiles[i].filename().string().c_str(), i == m_skyboxIndex))
                    {
                        //only do this if we changed the selection
                        if (i != m_skyboxIndex)
                        {
                            m_skyboxIndex = i;
                            m_courseData.skybox = m_skyboxFiles[i];
                            loadSkyboxPreview();
                        }
                    }
                }
                ImGui::EndCombo();
            }
        }

        //shrubs
        if (!m_shrubFiles.empty())
        {
            ImGui::NewLine();
            ImGui::Text("Shrubs and Trees");
            helpMarker("Select the shrub preset used for the foliage on the course. Presets combine treesets with billboards in the shrub editor, after first configuring the appropriate treesets and billboards in their respective editors.");

            ImGui::SetNextItemWidth(-1.f);
            if (ImGui::BeginCombo("##shrubs", m_shrubFiles[m_shrubIndex].filename().string().c_str()))
            {
                for (auto i = 0u; i < m_shrubFiles.size(); ++i)
                {
                    if (ImGui::Selectable(m_shrubFiles[i].filename().string().c_str(), i == m_shrubIndex))
                    {
                        if (i != m_shrubIndex)
                        {
                            m_shrubIndex = i;
                            m_courseData.shrubs = m_shrubFiles[i];

                            loadShrubPreview();
                        }
                    }
                }

                ImGui::EndCombo();
            }
        }

        //TODO instance model

        //audio
        if (!m_audioFiles.empty())
        {
            ImGui::NewLine();
            ImGui::Text("Environment Audio");
            helpMarker("Select the environment audio played in the background. The selection is available from the default game audio as well as any created in the Audio Editor. See the Edit menu");

            ImGui::SetNextItemWidth(-1.f);
            if (ImGui::BeginCombo("##audio", m_audioFiles[m_audioIndex].filename().string().c_str()))
            {
                for (auto i = 0u; i < m_audioFiles.size(); ++i)
                {
                    if (ImGui::Selectable(m_audioFiles[i].filename().string().c_str(), i == m_audioIndex))
                    {
                        if (i != m_audioIndex)
                        {
                            m_audioIndex = i;
                            m_courseData.audio = m_audioFiles[i];

                            const bool wasPlaying = m_editorSettings.audioscapePlaying;
                            pauseAudioPreview();
                            m_editorSettings.audioscapeChanged = true;

                            if (wasPlaying)
                            {
                                playAudioPreview();
                            }
                        }
                    }
                }

                ImGui::EndCombo();
            }
        }

    }

    //list of holes
    if (!m_courseData.holePaths[0].empty())
    {
        ImGui::NewLine();

        if (ImGui::CollapsingHeader("Hole Selection", ImGuiTreeNodeFlags_Framed))
        {
            ImGui::NewLine();

            static std::uint32_t selectedIndex = 0;

            ImGui::Text("Holes");
            helpMarker("Double Click a hole to edit it, or use the up and down buttons to change the hole order.");
            if (ImGui::BeginListBox("##Holes", { -1.f, 0.f }))
            {
                for (auto i = 0u; i < m_courseData.holePaths.size(); ++i)
                {
                    if (!m_courseData.holePaths[i].empty())
                    {
                        if (ImGui::Selectable(m_courseData.holePaths[i].filename().string().c_str(), i == selectedIndex, ImGuiSelectableFlags_AllowDoubleClick))
                        {
                            selectedIndex = i;

                            if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                            {
                                //TODO edit hole
                            }
                        }
                    }
                }
                ImGui::EndListBox();
            }

            const auto ButtonWidth = (ProjectPanelWidth / 2.f) - 13.f;
            if (ImGui::Button("Up", { ButtonWidth, 0.f }))
            {
                if (selectedIndex > 0)
                {
                    selectedIndex--;
                    std::swap(m_courseData.holePaths[selectedIndex], m_courseData.holePaths[selectedIndex + 1]);
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Down", { ButtonWidth, 0.f }))
            {
                if (selectedIndex < m_courseData.holePaths.size() - 1
                    && !m_courseData.holePaths[selectedIndex + 1].empty())
                {
                    std::swap(m_courseData.holePaths[selectedIndex], m_courseData.holePaths[selectedIndex + 1]);
                    selectedIndex++;
                }
            }
            if (ImGui::Button("Edit Selected", { -1.f, 0.f }))
            {
                //TODO launch editor
            }
        }
    }
    else
    {
        ImGui::NewLine();
        ImGui::Separator();
        ImGui::NewLine();
        if (ImGui::Button("New Hole", { -1.f, 0.f }))
        {
            //TODO launch new hole editor
        }
    }

    //preview image
    if (m_previewTexture.getSize().x != 0)
    {
        ImGui::NewLine();
        ImGui::Image(m_previewTexture, { 280.f, 210.f }, { 0.f, 1.f }, { 1.f, 0.f });
    }

    ImGui::NewLine();
    if (ImGui::Button("Set Preview Image", {-1.f, 0.f}))
    {
        const auto path = cro::FileSystem::openFileDialogue(m_editorSettings.lastLoadDirectory / "untitled.png", "png");
        if (!path.empty())
        {
            loadPreviewTexture(path);
        }
    }
    toolTip("Select an image to be used as the in-game preview. This will automatically be resized to 640 x 480 so images should be 4:3 ratio");

    //preview settings eg day/night or audio
    ImGui::NewLine();
    if (ImGui::CollapsingHeader("Scene Preview", ImGuiTreeNodeFlags_DefaultOpen))
    {
        if (ImGui::Checkbox("Night Time", &m_editorSettings.previewNightMode))
        {
            toggleNightPreview();
        }
        toolTip("Shift+N");

        ImGui::NewLine();
        ImGui::Text("Tree Quality");
        if (ImGui::RadioButton("Classic", &m_editorSettings.treeQuality, 0))
        {
            applyShrubQuality();
        }
        helpMarker("Low resolution billboard trees");
        if (ImGui::RadioButton("Low", &m_editorSettings.treeQuality, 1))
        {
            applyShrubQuality();
        }
        helpMarker("Billboard representation of high quality trees");
        if (ImGui::RadioButton("High", &m_editorSettings.treeQuality, 2))
        {
            applyShrubQuality();
        }
        helpMarker("Fully 3D tree models with animated leaves");

        ImGui::NewLine();
        ImGui::Text("Audioscape");
        if (m_editorSettings.audioscapePlaying)
        {
            if (ImGui::Button("Stop##audio", { -1.f, 0.f }))
            {
                pauseAudioPreview();
            }
        }
        else
        {
            if (ImGui::Button("Play##audio", { -1.f, 0.f }))
            {
                playAudioPreview();
            }
        }

        if (ImGui::Button("Show Volume", { -1.f, 0.f }))
        {
            cro::Console::show(cro::Console::TabIndex::Audio);
        }

        ImGui::NewLine();
        ImGui::Text("FOV");
        ImGui::SetNextItemWidth(-1.f);
        if (ImGui::SliderFloat("##fov", &m_editorSettings.fov, MinPreviewFOV, MaxPreviewFOV))
        {
            m_editorSettings.fov = std::clamp(m_editorSettings.fov, MinPreviewFOV, MaxPreviewFOV);

            auto& cam = m_gameScene.getActiveCamera().getComponent<cro::Camera>();
            cam.resizeCallback(cam);

            //sky scene automatically updates its camera, no need to do that here
        }
    }


    ImGui::End();
}

void CourseState::drawShrubEditor()
{
    static std::vector<std::filesystem::path> treePaths;
    static bool billboardsFound = false;
    static std::array TreeIndices = { 0,0,0,0 };
    
    const auto getOutputPath =
        [this]()
        {
            return m_projectSettings.workingDirectory / "golf/shrubs" / (m_projectSettings.name + ".shb");
        };

    
    //assert which files exist when opening the window
    if (ImGui::OpenPopup("Shrub Editor"))
    {
        treePaths.clear();
        auto files = cro::FileSystem::listFiles(m_projectSettings.workingDirectory / "golf/treesets" / m_projectSettings.id);
        files.erase(std::remove_if(files.begin(), files.end(), 
            [](const std::filesystem::path& p)
            {
                return p.extension() != ".tst";
            }), files.end());

        if (!files.empty())
        {
            treePaths.swap(files);
        }

        billboardsFound = cro::FileSystem::fileExists(m_projectSettings.workingDirectory / "golf/sprites" / (m_projectSettings.id + ".spt"));
        
        //load any existing settings
        cro::ConfigFile cfg;
        if (cfg.loadFromFile(getOutputPath()))
        {
            std::uint32_t i = 0;
            for (const auto& prop : cfg.getProperties())
            {
                if (const auto& name = prop.getName();
                    name == "treeset" && i < MaxTreesets)
                {
                    if (const auto file = prop.getValue<std::filesystem::path>();
                        file.filename() == "0.tst")
                    {
                        TreeIndices[i] = 0;
                        i++;
                    }
                    else if (file.filename() == "1.tst")
                    { 
                        TreeIndices[i] = 1;
                        i++;
                    }
                    else if (file.filename() == "2.tst")
                    {
                        TreeIndices[i] = 2;
                        i++;
                    }
                    else if (file.filename() == "3.tst")
                    {
                        TreeIndices[i] = 3;
                        i++;
                    }
                }
                else if (name == "grass")
                {
                    m_shrubData.grassColour = prop.getValue<cro::Colour>();
                }
                else if (name == "grass_tint")
                {
                    m_shrubData.grassTint = prop.getValue<cro::Colour>();
                }
            }
        }
    }

    static constexpr auto DisplaySize = glm::vec2(580.f, 360.f);
    setModalSizeAndPos(DisplaySize);
    if (ImGui::BeginPopupModal("Shrub Editor", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove))
    {
        ImGui::Text("Billboards");
        ImGui::BeginChild("##Billboards", { -1.f, 40.f }, ImGuiChildFlags_Borders);
        if (!billboardsFound)
        {
            ImGui::Text("No billboards found. Use the billboard editor to create them first.");
        }
        else
        {
            ImGui::Text("Found billboard files in project directory.");
        }
        ImGui::EndChild(); //billboards

        ImGui::NewLine();
        ImGui::Text("Treesets");
        ImGui::BeginChild("##Treesets", { -1.f, 140.f }, ImGuiChildFlags_Borders);
        if (treePaths.empty())
        {
            ImGui::Text("No treesets found. create at least one treeset first in the treeset editor.");
        }
        else
        {
            static const std::array<std::string, 4u> Labels = { "Set 1", "Set 2", "Set 3", "Set 4" };
            const auto drawTreeSelection =
                [this](std::int32_t treeIndex)
                {
                    //TODO pull the size from the tree editor consts
                    //static constexpr glm::vec2 size = PreviewTargetSize;
                    static constexpr float UVWidth = 1.f / 4.f;
                    static constexpr float UVHeight = 1.f / 2.f;

                    const auto showPreview = [this](std::int32_t index)
                        {
                            if (m_treesetPreview)
                            {
                                helpImage(*m_treesetPreview, { 128.f, 128.f }, { index * UVWidth, 1.f }, { (index * UVWidth) + UVWidth, UVHeight });
                            }
                        };

                    const std::string title = "Slot " + std::to_string(treeIndex + 1);
                    ImGui::Text("%s", title.c_str());
                    ImGui::SameLine();

                    std::int32_t& selectedIndex = TreeIndices[treeIndex];
                    selectedIndex = std::clamp(selectedIndex, 0, static_cast<std::int32_t>(treePaths.size()) - 1);

                    const std::string label = "##tree" + std::to_string(treeIndex);
                    if (ImGui::BeginCombo(label.c_str(), Labels[selectedIndex].c_str()))
                    {
                        for (auto i = 0; i < static_cast<std::int32_t>(treePaths.size()); ++i)
                        {
                            if (ImGui::Selectable(Labels[i].c_str(), selectedIndex == i))
                            {
                                selectedIndex = i;
                            }
                            showPreview(i);
                        }

                        ImGui::EndCombo();
                    }
                    showPreview(selectedIndex);
                    helpMarker("Choose a treeset created in the treeset editor. Generally the slot numbers should match the tree index numbers created for each tree in the billboard editor.");
                };

            drawTreeSelection(0);
            drawTreeSelection(1);
            drawTreeSelection(2);
            drawTreeSelection(3);
        }
        ImGui::EndChild();

        //grass colour and grass tint
        ImGui::SetNextItemWidth(DisplaySize.x / 2.f);
        ImGui::ColorEdit3("Grass Colour", &m_shrubData.grassColour.x);
        helpMarker("Pick the base colour of the grass on the height-mapped terrain");
        ImGui::SetNextItemWidth(DisplaySize.x / 2.f);
        ImGui::ColorEdit3("Grass Tint", &m_shrubData.grassTint.x);
        helpMarker("Pick the tint colour of the noise texturing the height-mapped terrain");

        ImGui::BeginChild("##button_left", { DisplaySize.x / 1.25f, 0.f });
        
        ImGui::EndChild();//button_left
        ImGui::SameLine();
        if (billboardsFound && !treePaths.empty())
        {
            if (ImGui::Button("Save##shrub"))
            {
                cro::ConfigFile cfg("shrub");
                auto c = m_shrubData.grassColour;
                cfg.addProperty("grass").setValue(glm::vec4(c.x, c.y, c.z, 1.f));
                c = m_shrubData.grassTint;
                cfg.addProperty("grass_tint").setValue(glm::vec4(c.x, c.y, c.z, 1.f));
                cfg.addProperty("model").setValue("assets/golf/models/" + m_projectSettings.id + "/shrubbery.cmt");
                cfg.addProperty("sprite").setValue("assets/golf/sprites/" + m_projectSettings.id + ".spt");

                for (auto i = 0u; i < TreeIndices.size(); ++i)
                {
                    cfg.addProperty("treeset").setValue(std::filesystem::path("assets/golf/treesets") / m_projectSettings.id / treePaths[TreeIndices[i]]);
                }

                if (cfg.saveToFile(getOutputPath()))
                {
                    refreshShrubFiles();
                    loadShrubPreview();
                    
                    //no need to manually call this, it's done in loadShrubPreview();
                    //setTerrainColour(m_shrubData.grassColour, m_shrubData.grassTint);
                }
            }
            ImGui::SameLine();
        }
        if (ImGui::Button("Close##shrub"))
        {
            m_windowStates[WindowID::ShrubEditor].first = false;
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

void CourseState::drawAudioEditor()
{
    std::int32_t tabFlags = 0;
    if (ImGui::OpenPopup("Audio Editor"))
    {
        if (m_editorSettings.previewNightMode)
        {
            //select the night tab
            tabFlags = ImGuiTabItemFlags_SetSelected;
        }
    }

    static constexpr auto DisplaySize = glm::vec2(580.f, 360.f);

    const auto drawInputs = 
        [this](std::array<AudioPreview, AudioID::Count>& previews)
        {
            for (auto i = 0u; i < previews.size(); ++i)
            {
                const auto id = "##" + std::to_string(i);
                auto str = previews[i].inputFile.empty() ? "No File" : previews[i].inputFile.filename().string();
                ImGui::Text("%s", previews[i].label.c_str());
                ImGui::SameLine();
                ImGui::SetNextItemWidth(110.f);
                ImGui::InputText(id.c_str(), &str, ImGuiInputTextFlags_ReadOnly);
                ImGui::SameLine();

                if (ImGui::Button(("Browse" + id).c_str()))
                {
                    const auto path = cro::FileSystem::openFileDialogue(m_editorSettings.lastLoadDirectory / "untitled.ogg");
                    if (!path.empty())
                    {
                        m_editorSettings.lastLoadDirectory = path.parent_path();

                        if (!path.has_extension() || path.extension() != ".ogg")
                        {
                            cro::FileSystem::showMessageBox("Error", "File must be ogg encoded");
                        }
                        else if (std::filesystem::file_size(path) > MaxAudioFileSize)
                        {
                            cro::FileSystem::showMessageBox("Error", "Files must be less than 1MB");
                        }
                        else
                        {
                            cro::MusicPlayer music;
                            if (!music.loadFromFile(path))
                            {
                                cro::FileSystem::showMessageBox("Error", "Unable to open audio file");
                            }
                            else if (music.getChannelCount() != previews[i].channels)
                            {
                                cro::FileSystem::showMessageBox("Error", "Audio must have " + std::to_string(previews[i].channels) + " channels");
                            }
                            else
                            {
                                previews[i].inputFile = path;

                                //hummm - stopping the existing ent doesn't happen right away
                                //it requires an iteration of the AudioSystem - plus streaming
                                //audio sources can't be updated / reattached because of a bug
                                //in cro, so we have to settle for recreating the entity
                                {
                                    const auto pos = previews[i].previewEntity.getComponent<cro::Transform>().getPosition();
                                    m_gameScene.destroyEntity(previews[i].previewEntity);

                                    auto entity = m_gameScene.createEntity();
                                    entity.addComponent<cro::Transform>().setPosition(pos);
                                    entity.addComponent<cro::AudioEmitter>().setLooped(true);
                                    entity.getComponent<cro::AudioEmitter>().setRolloff(0.01f);
                                    entity.getComponent<cro::AudioEmitter>().setMixerChannel(MixerChannel::Environment);
                                    previews[i].previewEntity = entity;
                                    previews[i].previewStream.reset();
                                }

                                if (!previews[i].previewStream)
                                {
                                    previews[i].previewStream = std::make_unique<cro::AudioStream>();
                                    previews[i].previewStream->loadFromFile(previews[i].inputFile);
                                    previews[i].previewEntity.getComponent<cro::AudioEmitter>().setSource(*previews[i].previewStream);
                                }
                            }
                        }
                    }
                }
                helpMarker(previews[i].toolTip);
                
                ImGui::SameLine();
                if (previews[i].previewEntity.getComponent<cro::AudioEmitter>().getState() == cro::AudioEmitter::State::Playing)
                {
                    if (ImGui::Button(("Stop" + id).c_str(), { 40.f, 0.f }))
                    {
                        previews[i].previewEntity.getComponent<cro::AudioEmitter>().stop();
                    }
                }
                else
                {
                    if (ImGui::Button(("Play" + id).c_str(), { 40.f, 0.f }))
                    {
                        {
                            if (!previews[i].previewStream)
                            {
                                previews[i].previewStream = std::make_unique<cro::AudioStream>();
                                previews[i].previewStream->loadFromFile(previews[i].inputFile);                            
                                previews[i].previewEntity.getComponent<cro::AudioEmitter>().setSource(*previews[i].previewStream);
                            }

                            previews[i].previewEntity.getComponent<cro::AudioEmitter>().setPlayingOffset(cro::seconds(static_cast<float>(i)));
                            previews[i].previewEntity.getComponent<cro::AudioEmitter>().play();
                        }
                    }
                }


                ImGui::SameLine();
                ImGui::SetNextItemWidth(150.f);
                if (ImGui::SliderFloat(("Volume" + id).c_str(), &previews[i].volume, 0.f, 2.f))
                {
                    previews[i].volume = std::clamp(previews[i].volume, 0.f, 2.f);
                    previews[i].previewEntity.getComponent<cro::AudioEmitter>().setVolume(previews[i].volume);
                }
                if (i == (previews.size() - 3))
                {
                    ImGui::NewLine();
                }
            }
        };

    setModalSizeAndPos(DisplaySize);
    if (ImGui::BeginPopupModal("Audio Editor", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove))
    {
        ImGui::BeginTabBar("##audio");
        if (ImGui::BeginTabItem("Day Audio"))
        {
            ImGui::BeginChild("##day_child", { -1.f, DisplaySize.y - 120.f });

            drawInputs(m_audioPreviewsDay);
            ImGui::EndChild();
            ImGui::EndTabItem();
        }

        if (ImGui::IsItemClicked())
        {
            if (m_editorSettings.previewNightMode)
            {
                m_editorSettings.previewNightMode = false;
                toggleNightPreview();
            }

            for (auto& e : m_audioPreviewsNight)
            {
                e.previewEntity.getComponent<cro::AudioEmitter>().stop();
            }
        }

        if (ImGui::BeginTabItem("Night Audio", nullptr, tabFlags))
        {
            ImGui::BeginChild("##night_child", { -1.f, DisplaySize.y - 120.f });
            drawInputs(m_audioPreviewsNight);
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        if (ImGui::IsItemClicked())
        {
            if (!m_editorSettings.previewNightMode)
            {
                m_editorSettings.previewNightMode = true;
                toggleNightPreview();
            }

            for (auto& e : m_audioPreviewsDay)
            {
                e.previewEntity.getComponent<cro::AudioEmitter>().stop();
            }
        }
        ImGui::EndTabBar();

        ImGui::Text("Audio files should be encoded as ogg and under 1MB in size.");
        helpMarker("Audio can be previewed from the collapsible \'Scene Preview\' region in the Project Properties window on the left.");
        ImGui::NewLine();
        ImGui::BeginChild("##button_left", {DisplaySize.x / 1.25f, 0.f});
        //if (ImGui::Button("Preview"))
        //{
        //    //TODO play audio preview and allow setting volume
        //}
        ImGui::EndChild();//button_left
        ImGui::SameLine();

        if (ImGui::Button("Save##audio"))
        {
            exportAudioFile();
        }
        ImGui::SameLine();
        if (ImGui::Button("Close##audio"))
        {
            //TODO stop audio? Or will we always
            //play audio based on current selection?

            if (cro::FileSystem::showMessageBox("Confirm", "Save audio configuration?", cro::FileSystem::YesNo) == cro::DialogueResult::Yes)
            {
                //save file
                exportAudioFile();
            }

            for (auto& e : m_audioPreviewsDay)
            {
                e.previewEntity.getComponent<cro::AudioEmitter>().stop();
            }
            for (auto& e : m_audioPreviewsNight)
            {
                e.previewEntity.getComponent<cro::AudioEmitter>().stop();
            }

            m_windowStates[WindowID::AudioEditor].first = false;
            ImGui::CloseCurrentPopup();
            refreshAudioFiles();
        }
        ImGui::EndPopup();
    }
}

void CourseState::drawAboutBox()
{
    ImGui::OpenPopup("About");

    setModalSizeAndPos({380.f, 174.f});
    if (ImGui::BeginPopupModal("About", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove))
    {
        ImGui::TextWrapped("%s", "Super Video Golf Course Editor\n\n(c)2026 - 2027 Trederia Games\n\nhttps://trederiagames.com");

        ImGui::NewLine();
        ImGui::NewLine();
        ImGui::NewLine();
        if (ImGui::Button("Close##about"))
        {
            ImGui::CloseCurrentPopup();
            m_windowStates[WindowID::About].first = false;
        }
        ImGui::EndPopup();
    }
}

void CourseState::drawExportWindow()
{
    if (ImGui::OpenPopup("Export Project"))
    {

    }

    setModalSizeAndPos({ 220.f, 100.f });
    if (ImGui::BeginPopupModal("Export Project"))
    {
        ImGui::PushStyleColor(ImGuiCol_Text, { 0.f, 0.f, 0.f, 1.f });
        ImGui::ProgressBar(m_archiveDataProgress);
        ImGui::PopStyleColor();

        if (m_exportResult.valid()
            && m_exportResult.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready)
        {
            //I mean - there ought to be a better
            //way of seeing if the thread finished
            //without calling a blocking func?
            m_exportSuccess = m_exportResult.get();
            m_exportComplete = true;
        }

        if (m_exportComplete)
        {
            if (m_exportSuccess)
            {
                ImGui::Text("Export Successful");
            }
            else
            {
                ImGui::Text("Export Failed. See console for details.");
            }
            ImGui::SameLine();
            if (ImGui::Button("Close##export"))
            {
                m_windowStates[WindowID::Export].first = false;
                ImGui::CloseCurrentPopup();
            }
        }

        ImGui::EndPopup();
    }
}

//menu functions which are also invoked with keyboard shortcuts
void CourseState::menuConfirmThenOpen(const std::filesystem::path& path)
{
    if (!m_projectSettings.name.empty())
    {
        if (const auto result = cro::FileSystem::showMessageBox("Confirm", "Save current project?", cro::FileSystem::ButtonType::YesNoCancel); result == cro::DialogueResult::Yes)
        {
            saveProject(m_projectSettings.workingDirectory);
        }
        else if (result == cro::DialogueResult::Cancel)
        {
            return;
        }
    }
    loadProject(path);
    saveSettings();
}

void CourseState::menuNewProject()
{
    if (!m_projectSettings.name.empty())
    {
        if (const auto result = cro::FileSystem::showMessageBox("Confirm", "Save current project?", cro::FileSystem::ButtonType::YesNo); result == cro::DialogueResult::Yes)
        {
            saveProject(m_projectSettings.workingDirectory);
        }
        else if (result == cro::DialogueResult::Cancel)
        {
            return;
        }
    }

    m_newProjectBuffer.name = {};
    m_windowStates[WindowID::NewProject].first = true;
}

void CourseState::menuOpenProject()
{
    const auto path = cro::FileSystem::openFileDialogue(m_editorSettings.lastLoadDirectory / "settings.svgproj", "svgproj");
    if (!path.empty())
    {
        menuConfirmThenOpen(path.parent_path());
    }
}

void CourseState::menuShowShrubEditor()
{
    m_windowStates[WindowID::ShrubEditor].first = true;
}

void CourseState::menuShowAudioEditor()
{
    pauseAudioPreview();
    m_windowStates[WindowID::AudioEditor].first = true;
}

void CourseState::menuShowAboutBox()
{
    m_windowStates[WindowID::About].first = true;
}