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

#pragma once

#include "../StateIDs.hpp"
#include "../golf/GameConsts.hpp"
#include "HelpWindow.hpp"

#include <crogine/core/ConsoleClient.hpp>
#include <crogine/core/State.hpp>
#include <crogine/ecs/Scene.hpp>
#include <crogine/graphics/GltfImport.hpp>
#include <crogine/graphics/ModelDefinition.hpp>
#include <crogine/graphics/Palette.hpp>
#include <crogine/graphics/RenderTexture.hpp>
#include <crogine/graphics/SimpleQuad.hpp>
#include <crogine/graphics/UniformBuffer.hpp>
#include <crogine/gui/GuiClient.hpp>
#include <crogine/gui/detail/imfilebrowser.h>

#include <array>
#include <filesystem>

namespace cro
{
    struct Camera;
}

struct ProjectSettings;
struct SharedStateData;
class BushState final : public cro::State, public cro::GuiClient, public cro::ConsoleClient
{
public:
    BushState(cro::StateStack&, cro::State::Context, const SharedStateData&, const ProjectSettings&);
    ~BushState() = default;

    cro::StateID getStateID() const override { return StateID::EditorBush; }

    bool handleEvent(const cro::Event&) override;
    void handleMessage(const cro::Message&) override;
    bool simulate(float) override;
    void preRender() override;
    void render() override;

private:
    const SharedStateData& m_sharedData; //TODO we probably don't need this
    const ProjectSettings& m_projectSettings;
    cro::SimpleQuad m_backgroundQuad; //this renders a shaded background in case this state is rendered on top of another
    cro::Scene m_gameScene;
    cro::Scene m_skyScene;
    HelpWindow m_helpWindow;

    cro::ResourceCollection m_resources; //TODO we could share matierials via m_sharedData but we don't know if they're the same...
    cro::UniformBuffer<WindData> m_windBuffer;
    cro::UniformBuffer<ResolutionData> m_resolutionBuffer;
    cro::UniformBuffer<float> m_scaleBuffer;

    std::filesystem::path m_lastTreeset;

    //track which slot we're working on
    //and if we're in model or preset mode
    struct EditorSettings final
    {
        std::int32_t activeSlot = 0;
        enum
        {
            Model, Preset, None
        }mode = None;
    }m_editorSettings;


    //----model preview-----

    struct ArcBall final
    {
        float offset = 6.f; //along the camera forward axis
    }m_arcBall;

    struct ModelID final
    {
        enum
        {
            Default, Single, Instanced,

            Count
        };
    };
    std::array<cro::Entity, ModelID::Count> m_models = {};
    std::vector<glm::mat4> m_instanceTransforms;

    struct MaterialSlot final
    {
        enum
        {
            Branch, Leaf, Count
        };
        std::array<cro::Material::Data, Count> materials = {};
        std::int32_t activeMaterial = 0;
    };
    std::vector<MaterialSlot> m_materials;


    struct TreesetData final
    {
        float leafSize = 0.25f; //metres
        float randomAmount = 0.2f;
        float colourRotation = 0.25f;
        float scale = 1.f;
        glm::vec3 colour = glm::vec3(1.f);

        std::filesystem::path modelPath;
        std::filesystem::path texturePath;
    }m_treeset;

    struct BushShaderID final
    {
        enum
        {
            Bush,
            BushShadow,
            Branch,

            Count
        };
    };

    struct ShaderUniforms final
    {
        std::uint32_t shaderID = 0;
        std::int32_t size = -1;
        std::int32_t randomness = -1;
        std::int32_t colour = -1;
        std::int32_t targetHeight = -1;
        std::int32_t colourRotation = -1;
    };
    std::array<ShaderUniforms, BushShaderID::Count> m_shaderUniforms = {};

    std::int32_t m_bushMaterial;
    std::int32_t m_bushShadowMaterial;
    std::int32_t m_branchMaterial;

    float m_rotation = 0.f;
    std::filesystem::path m_textureSourcePath; //in case we need to copy the texture to the dest directory
    cro::Texture m_leafTexture;
    cro::Texture m_fallbackTexture;

    WindData m_windData;
    float m_windRotation;

    cro::Palette m_palette;
    float m_billboardScaleMultiplier;

    cro::Colour m_skyMid;
    cro::Colour m_skyTop;


    //----scene rendering-----

    struct WindowIndex final
    {
        enum
        {
            MenuBar,
            Properties, Billboard,
            ImportModel, OpenModel,
            SavePreset, OpenPreset,
            Skybox, Thumbnails, //TODO move these to other parts of editor
            Help,
            Count
        };
    };
    std::array<std::int32_t, WindowIndex::Count> m_windowIndices = {};

    cro::RenderTexture m_billboardTexture;
    cro::Entity m_billboardCamera;

    cro::RenderTexture m_thumbnailTexture;
    cro::Entity m_thumbnailCamera;

    void addSystems();
    void loadAssets();
    void createScene();

    //assigned to camera resize callback
    void updateView(cro::Camera&);
    void recentreCamera(glm::vec3 target);
    bool m_recentreActive;

    //----collision data----


    //internal note - bullet defines cylinder via a vec 3 (radius, halfHeight, radius)
    struct CollisionObject final
    {
        enum
        {
            Sphere, Cylinder,

            TypeCount
        };
        std::uint32_t type = Sphere;
        cro::Entity preview;
    };
    std::vector<CollisionObject> m_collisionObjects;
    std::size_t m_selectedCollisionObject;

    std::array<std::unique_ptr<cro::ModelDefinition>, CollisionObject::TypeCount> m_collisionDefs = {};
    ImGuizmo::OPERATION m_gizmoMode;

    //-----windowing----
    void registerWindows();
    void drawUI();

    void exportModel(std::int32_t targetSlot, const cro::GltfImport::ImportResult& modelData);
    void loadModel(const std::filesystem::path&);
    void loadPreset(const std::filesystem::path&);
    void savePreset(const std::filesystem::path&);
    void applyMaterial(std::uint32_t);
    void importBranchTexture(const std::filesystem::path&);

    //TODO move these to skybox editor
    void loadSkyboxFile();
    void saveSkyboxFile();
    void addSkyboxModel();

    void createThumbnails();

    struct UIWindow final
    {
        bool visible = false;
        std::function<void(bool*)> draw;
    };
    std::vector<UIWindow> m_windows;

    struct OpenDialogueState final
    {
        enum
        {
            Model, Treeset,
            Palette, Texture,

            ImportModel,

            Quit, //used as return value from save dialogue to quit rather than show open dialogue
            CourseEditor,
            HoleEditor,
            None
        };
    };
    std::int32_t m_openDialogueState;
    std::int32_t m_pendingDialogueState; //set by save dialogue if it wants to open afterwards
    ImGui::FileBrowser m_openFileBrowser;
    std::array<std::filesystem::path, OpenDialogueState::None> m_openFilePaths = {};

    struct SaveDialogueState final
    {
        enum
        {
            Treeset, Billboard,

            None
        };
    };
    std::int32_t m_saveDialogueState;
    ImGui::FileBrowser m_saveFileBrowser;
    std::array<std::filesystem::path, SaveDialogueState::None> m_saveFilePaths = {};

    //----file import-----//
    cro::GltfImport m_gltfImporter;


    //BushStateWndows.cpp
    void drawMenuBar();
    void drawProperties(bool*);
    void drawCollisionPanel();
    void drawBillboard(bool*);
    void drawThumbnail(bool*);
    void drawSkyboxEditor(bool*); //TODO move this to its own state
    void drawHelp(bool*);

    void selectCollisionObject(std::size_t);
    void drawCollisionManipulator();
    void drawViewMainpulator();

    void drawImportModal(bool*);
    void drawOpenModal(bool*);
    void drawSaveModal(bool*);
    void drawPresetModal(bool*);
    std::filesystem::path createFilePath(std::int32_t index, const std::string& extension) const;
    void createPathList(std::vector<std::pair<std::string, std::filesystem::path>>& dst, const std::string& extension) const;

    void showImportModelDialogue();
    void showModelOpenDialogue();
    void showPresetOpenDialogue();
    void showPaletteOpenDialogue();
    void showTextureOpenDialogue();
    void showPresetSaveDialogue(std::int32_t dialogueToOpen = OpenDialogueState::None);
    void handleFileDialogues();

    //menu functions also callable by keyboard shortcuts
    void menuImportModel();
    void menuOpenModel();
    void menuOpenPreset();
    void menuSavePreset();
    void menuBillboardWindow();
    void menuQuit();

    void loadWindowStates();
    void saveWindowStates();

    struct TitleType final
    {
        enum
        {
            ModelOpened, PresetOpened
        };
    };
    void setWindowTitle(std::int32_t type, std::int32_t slot);
};