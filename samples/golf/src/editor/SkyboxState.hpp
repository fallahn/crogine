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

#include "../StateIDs.hpp"
#include "EditorUtils.hpp"
#include "HelpWindow.hpp"
#include "Memento.hpp"

#include <crogine/core/State.hpp>
#include <crogine/ecs/Scene.hpp>
#include <crogine/gui/GuiClient.hpp>
#include <crogine/graphics/GltfImport.hpp>
#include <crogine/graphics/ModelDefinition.hpp>
#include <crogine/graphics/Palette.hpp>

class HelpWindow;
struct EditorSettings;
struct ProjectSettings;
struct SharedProjectData;
struct SharedMaterialData;
class SkyboxState final : public cro::State, public cro::GuiClient
{
public:
    SkyboxState(cro::StateStack&, cro::State::Context, SharedMaterialData&, SharedProjectData&);

    cro::StateID getStateID() const override { return StateID::EditorSkybox; }

    bool handleEvent(const cro::Event&) override;
    void handleMessage(const cro::Message&) override;
    bool simulate(float) override;
    void preRender() override;

    void render() override;

private:
    SharedMaterialData& m_sharedMaterials;
    cro::Scene m_dayScene;
    cro::Scene m_nightScene;
    cro::Scene m_thumbnailScene;
    cro::Scene m_uiScene;
    cro::Entity m_renderTargetNode;
    std::array<cro::Scene*, 2u> m_scenes = {};
    std::int32_t m_sceneIndex;

    cro::RenderTexture m_thumbnailTexture;

    struct MementoID final
    {
        enum
        {
            Transform, //model was transformed
            Deleted,   //model deleted
            Added,     //model was added


            Count
        };
    };
    MementoStack m_undoHistory;

    struct MementoTransform final
    {
        //hmm is this safe? If this is deleted then 'restored' via undo it'll actually be a different entity...
        //perhaps rather than delete we need to quarantine entities until all references are pushed completely
        //off the other end of the stack
        cro::Entity entity;
        glm::quat rotation = cro::Transform::QUAT_IDENTITY;
        glm::vec3 position = glm::vec3(0.f);
        glm::vec3 scale = glm::vec3(1.f);
        std::int32_t sceneIndex = -1;
    };

    cro::ResourceCollection& m_resources;
    const ProjectSettings& m_projectSettings;
    HelpWindow& m_helpWindow;
    EditorSettings& m_editorSettings;

    //this is used to track how many wireframe
    //models exist in the scene which are ALWAYS
    //added first so that they can be ignored
    //when dealing with prop models.
    struct WireframeID final
    {
        enum
        {
            SkyBounds, ModelBounds,
            LensFlare, WorldCentre,

            Count
        };
    };
    std::array<std::array<cro::Entity, WireframeID::Count>, 2u> m_wireframeModels = {};

    cro::Palette m_palette;
    std::array<cro::Scene::SkyColours, 2u> m_skyColours = {};

    struct SkyProperty final
    {
        std::array<cro::Entity, CameraIndex::Count> cameras = {};

        cro::Entity clouds;
        cro::Entity water;
        cro::Entity lensFlare;
        glm::vec3 lensFlarePosition = glm::vec3(0.f);
        glm::vec3 lensFlareOrientation = glm::vec3(0.f); //used by UI
        glm::vec3 selectedModelOrientation = glm::vec3(0.f);
        std::uint32_t selectedModelIndex = 0;
        std::int32_t requestedCamera = 0;
        std::int32_t requestedTab = 0; //user wants to switch to this tab

        bool loadClouds = true;
        bool showWater = true;
        bool enableLensFlare = true;
    };
    std::array<SkyProperty, 2u> m_skyProperties = {};

    ImGuizmo::OPERATION m_gizmoMode;
    glm::mat4 m_gizmoTransform;
    glm::mat4 m_gizmoScale;

    struct TransformData final
    {
        glm::quat rotation = cro::Transform::QUAT_IDENTITY;
        glm::vec3 position = glm::vec3(0.f);
        glm::vec3 scale = glm::vec3(1.f);

        TransformData() = default;
        TransformData(glm::vec3 p) : position(p) {}
        TransformData(glm::vec3 p, glm::quat q, glm::vec3 s) : position(p), rotation(q), scale(s) {}
        TransformData& operator = (glm::vec3 p) { position = p; }
    };
    TransformData m_transformClipboard;

    std::array<std::vector<ModelInfo>, ModelInfo::Count> m_modelLists = {};

    cro::GltfImport m_gltfImporter;
    std::int32_t m_importNodeIndex;
    struct MaterialSlot final
    {
        std::filesystem::path texturePath;
        cro::Texture texture;
        glm::vec4 glassColour = glm::vec4(1.f);
        enum
        {
            Horizon, Glass, Skinned
        };
        std::int32_t type = Horizon;
    };
    static constexpr std::size_t MaxMaterials = 4;
    std::array<MaterialSlot, MaxMaterials> m_materialSlots = {};
    cro::Texture m_customThumbnail;
    std::filesystem::path m_thumbnailPath;
    std::string m_importFilename;
    bool m_showImportModel;

    void addSystems();
    void loadAssets();
    void createScene();
    void createUI();

    bool confirmAndSave(); //returns false if clicking Cancel
    void loadSkyboxFiles();
    void saveSkyboxFiles();
    void panCamera(const SDL_MouseMotionEvent&);
    void zoomCamera(float);
    [[deprecated]]
    void resetCurrentTransform();
    void copyTransform();
    void pasteTransform();
    void pushTransform(); //store the transform on the Memento stack
    void undo();

    //TODO context menus might be worth recycling to hole editor
    struct ContextID final
    {
        enum
        {
            Model, Rotation, Scale,
            Count
        };
    };
    std::array<bool, ContextID::Count> m_contextMenus = {};
    bool m_waitFrameMenu; //hack to force imgui to wait one frame before returning if we are hovered...

    /*---SkyboxStateWindows.cpp---*/
    void drawMenuBar();
    void drawPropertiesPanel();
    void drawManipulator();
    void drawCameraSelection();
    void drawModelImporter();
    void showContextMenu(std::int32_t id);
    void drawContextMenus();

    /*---SkyboxStateModels.cpp---*/
    void addSkyboxModel(const std::filesystem::path&, const TransformData& transform, bool forceReload = false);
    void duplicateSkyboxModel(bool duplicateToOtherScene);
    void selectModel(std::uint32_t index); //uses current index from sky properties.
    void removeModel(std::vector<cro::Entity>& entities);
    void refreshModelLists();
    void checkModelDragDrop();
    std::filesystem::path getThumbnailDir(std::int32_t type);
    void createThumbnail(const std::filesystem::path& modelPath, const std::filesystem::path& thumbnailPath);
    std::filesystem::path importModel();
    void removeFileFromDisk(const std::filesystem::path&); //deleting file from model browser
};