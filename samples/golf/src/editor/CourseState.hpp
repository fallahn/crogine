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

#include "SharedMaterialData.hpp"
#include "HelpWindow.hpp"
#include "../StateIDs.hpp"
#include "../golf/CollisionMesh.hpp"
#include "../golf/TerrainBuilder.hpp"

#include <crogine/audio/AudioStream.hpp>
#include <crogine/core/State.hpp>
#include <crogine/ecs/Scene.hpp>
#include <crogine/gui/GuiClient.hpp>
#include <crogine/gui/Gui.hpp>
#include <crogine/graphics/CubemapTexture.hpp>
#include <crogine/graphics/ModelDefinition.hpp>

#include <deque>

struct ProjectSettings;
struct SharedMaterialData;
class CourseState final : public cro::State, public cro::GuiClient
{
public:
    CourseState(cro::StateStack&, cro::State::Context, SharedMaterialData&, ProjectSettings&);
    ~CourseState() { saveSettings(); }

    cro::StateID getStateID() const override { return StateID::EditorCourse; }

    bool handleEvent(const cro::Event&) override;
    void handleMessage(const cro::Message&) override;
    bool simulate(float) override;
    void preRender() override;

    void render() override;

private:
    SharedMaterialData& m_sharedMaterials;
    cro::Scene m_gameScene;
    cro::Scene m_skyScene;
    //actually references the sharedData resources so all states can share this TODO remove
    cro::ResourceCollection& m_resources;

    CollisionMesh m_collisionMesh; //used by preview for placing foliage
    std::vector<glm::vec3> m_grassDistribution;
    std::vector<glm::vec3> m_flowerDistribution;
    std::vector<glm::vec3> m_treeDistribution;

    std::vector<TerrainVertex> m_terrainBuffer;
    TerrainProperties m_terrainProperties;
    cro::Entity m_terrainEntity;

    HelpWindow m_helpWindow;

    void addSystems();
    void loadAssets();
    void createScene();
    void createUI();

    void createTerrain();
    void setTerrainColour(cro::Colour, cro::Colour tint);
    void updateSkyboxCamera(float);
    void toggleNightPreview();

    ProjectSettings& m_projectSettings;

    //used to hold input from the new project window
    ProjectSettings m_newProjectBuffer;

    static constexpr std::size_t MaxHistorySize = 10;
    std::deque<std::filesystem::path> m_history;
    void addToHistory(const std::filesystem::path&);

    void loadProject(const std::filesystem::path&);
    void saveProject(const std::filesystem::path&);
    void exportProject();
    std::array<std::filesystem::path, 15u> getProjectDirectories(const std::string& id) const;
    bool validateProjectDirectories(const std::string& id) const;
    void setWindowTitle();

    struct EditorSettings final
    {
        std::filesystem::path lastSaveDirectory;
        std::filesystem::path lastLoadDirectory;

        std::int32_t treeQuality = 0;
        float fov = 60.f;
        bool previewNightMode = false;
        bool audioscapeChanged = true; //updated when selecting a new audioscape so we know if we need to rebuild on play
        bool audioscapePlaying = false;
    }m_editorSettings;

    void loadSettings();
    void saveSettings() const;
    void confirmQuit();

    //represents the course.data file
    struct CourseData final
    {
        //NOTE all paths are relative to assets
        //directory - that is they all start assets/golf
        std::filesystem::path skybox; //sbf
        std::filesystem::path shrubs; //shb
        std::filesystem::path instanceModel; //optional cmt
        std::filesystem::path audio; //xas

        cro::String displayTitle;
        std::string displayTitleBuffer; //needed for ImGui
        cro::String displayDescription;
        std::string displayDescriptionBuffer; //for imGui

        //note that these may be partially empty
        std::array<std::filesystem::path, 18u> holePaths = {};
    }m_courseData;
    void assertCourseDataPath(const std::filesystem::path& inPath, std::filesystem::path& dst);


    //lists the available resources, used to draw the interface
    std::size_t m_skyboxIndex;
    std::vector<std::filesystem::path> m_skyboxFiles;
    void refreshSkyboxFiles();

    struct SkyboxPreview final
    {
        cro::Colour top;
        cro::Colour bottom;
        float stars = 0.f;
        std::vector<cro::Entity> models;
        cro::Entity root; //used to hide when toggling day / night
    };
    SkyboxPreview m_skyboxDay;
    SkyboxPreview m_skyboxNight;
    cro::CubemapTexture m_reflectionMap;
    void loadSkyboxPreview(); //CourseStateScene.cpp
    void applySkyboxPreview(); //applies the loaded settings based on night time value

    struct ShrubData final
    {
        //HMM we're kind of fixed with our own billboards
        //as we can't easily identify game provided ones, or their model files
        //std::array<std::filesystem::path, 4u> treesets = {};
        ImVec4 grassColour = DefaultGrassColour;
        ImVec4 grassTint = DefaultGrassTint;
    }m_shrubData; //used for imgui display
    std::size_t m_shrubIndex;
    std::vector<std::filesystem::path> m_shrubFiles;
    void refreshShrubFiles();


    struct Shrubbery final
    {
        std::array<cro::Entity, 2u> billboardEnts = {}; //high q and classic
        std::array<cro::Entity, 2u> treeBillboardEnts = {};
        std::array<cro::Entity, 4u> treesetEnts = {};

        /*void hide()
        {
            for (auto e : billboardEnts)
            {
                if (e.isValid())
                {
                    e.getComponent<cro::Model>().setHidden(true);
                }
            }

            for (auto e : treeBillboardEnts)
            {
                if (e.isValid())
                {
                    e.getComponent<cro::Model>().setHidden(true);
                }
            }

            for (auto e : treesetEnts)
            {
                if (e.isValid())
                {
                    e.getComponent<cro::Model>().setHidden(true);
                }
            }
        }*/
    }m_shrubModels;
    void loadShrubPreview();  //CourseStateScene.cpp
    void applyShrubQuality();

    //HMMM how to list instanced models without doing stupid things like instancing buildings?


    std::size_t m_audioIndex;
    std::vector<std::filesystem::path> m_audioFiles;
    void refreshAudioFiles();

    struct AudioID final
    {
        enum
        {
            One, Two, Three,
            Four, Five, Six,
            Inc01, Inc02,
            Count
        };
    };
    struct AudioPreview final
    {
        std::filesystem::path inputFile;
        std::string label;
        std::string toolTip;

        float volume = 1.f;
        std::uint32_t channels = 1;

        std::unique_ptr<cro::AudioStream> previewStream;
        cro::Entity previewEntity;

        AudioPreview() = default;
        AudioPreview(const std::string& l, const std::string& t, std::uint32_t c = 1)
            :label(l), toolTip(t), channels (c) { }
    };
    std::array<AudioPreview, AudioID::Count> m_audioPreviewsDay;
    std::array<AudioPreview, AudioID::Count> m_audioPreviewsNight;
    void exportAudioFile();
    
    struct AudioPaths final
    {
        std::filesystem::path base;
        std::filesystem::path day;
        std::filesystem::path night;
    };
    AudioPaths getAudioFilePaths() const;

    void createAudioPreview();
    void playAudioPreview();
    void pauseAudioPreview();
    std::array<cro::Entity, 6u> m_audioEntities = {};

    void createAudioEditorEntities();


    cro::Texture m_previewTexture;
    void loadPreviewTexture(const std::filesystem::path&);

    struct WindowID final
    {
        enum
        {
            NewProject, Properties,
            AudioEditor, About,
            ShrubEditor,

            Count
        };
    };
    std::array<std::pair<bool, std::function<void()>>, WindowID::Count> m_windowStates = {};

    //CourseStateWindows.cpp//
    void drawMenuBar();
    void drawNewProject();
    void drawProjectProperties();
    void drawShrubEditor();
    void drawAudioEditor();
    void drawAboutBox();

    void menuConfirmThenOpen(const std::filesystem::path&);
    void menuNewProject();
    void menuOpenProject();
    void menuShowShrubEditor();
    void menuShowAudioEditor();
    void menuShowAboutBox();
};