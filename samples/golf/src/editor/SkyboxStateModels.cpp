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
#include "SharedMaterialData.hpp"
#include "SkyboxModelSystem.hpp"


void SkyboxState::addSkyboxModel(const std::filesystem::path& path, glm::vec3 position)
{
    const auto loadModel = [this, &path, &position](cro::ModelDefinition& md, std::int32_t sceneIndex)
        {
            auto entity = m_scenes[sceneIndex]->createEntity();
            entity.addComponent<cro::Transform>().setPosition(position);
            entity.setLabel(U8PATH_CAST(path.filename())); //TODO we can probably remove this in favour of using SkyboxModel::name directly
            entity.addComponent<SkyboxModel>().name = entity.getLabel();
            entity.getComponent<SkyboxModel>().path = path.parent_path();
            md.createModel(entity);


            auto matID = m_sharedMaterials.materialIDs[MaterialID::HorizonSun];
            if (md.hasSkeleton())
            {
                matID = m_sharedMaterials.materialIDs[MaterialID::CelTexturedSkinned];
                entity.getComponent<cro::Skeleton>().play(0);
            }
            auto material = m_resources.materials.get(matID);

            for (auto i = 0u; i < entity.getComponent<cro::Model>().getMeshData().submeshCount; ++i)
            {
                if (md.hasTag(i, "glass"))
                {
                    auto glassMat = m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::Glass]);
                    applyMaterialData(md, glassMat, i);
                    entity.getComponent<cro::Model>().setMaterial(i, glassMat);
                }
                else
                {
                    //don't apply this material if a custom one was loaded with the model
                    if (!entity.getComponent<cro::Model>().getMaterialData(cro::Mesh::IndexData::Final, i).customShader)
                    {
                        applyMaterialData(md, material, i);
                        entity.getComponent<cro::Model>().setMaterial(i, material);

                        //track the indices if this is for the editor
                        if (matID == m_sharedMaterials.materialIDs[MaterialID::HorizonSun])
                        {
                            entity.getComponent<SkyboxModel>().materialIndices.push_back(i);
                            entity.getComponent<SkyboxModel>().skylight = true;
                        }
                    }
                }
            }

            //updates the indices, but relies on the active tab
            //calling selectModel() when done (below)
            m_scenes[sceneIndex]->simulate(0.f);
            m_skyProperties[sceneIndex].selectedModelIndex 
                = static_cast<std::uint32_t>(m_scenes[sceneIndex]->getSystem<SkyboxModelSystem>()->getEntities().size()) - 1u;
        };

    if (!path.empty())
    {
        cro::ModelDefinition md(m_resources);
        //md.createWireframe(true);
        if (md.loadFromFile(path))
        {
            loadModel(md, m_sceneIndex);
            selectModel(m_skyProperties[m_sceneIndex].selectedModelIndex);

            if (m_editorSettings.duplicateSkyboxModels)
            {
                loadModel(md, (m_sceneIndex + 1) % 2);
            }
        }
    }
}

bool SkyboxState::duplicateSkyboxModel(cro::Entity source)
{
    const auto& modelData = source.getComponent<SkyboxModel>();
    auto path = m_projectSettings.workingDirectory / "golf/models/skybox" / m_projectSettings.id / modelData.name;
    if (!cro::FileSystem::fileExists(path))
    {
        //fall back to default model path
        path = "assets/golf/models/skybox/" + modelData.name;
    }

    if (cro::FileSystem::fileExists(path))
    {
        cro::ModelDefinition md(m_resources);
        if (md.loadFromFile(path))
        {
            auto entity = m_scenes[(m_sceneIndex + 1) % 2]->createEntity();
            entity.addComponent<cro::Transform>();
            entity.setLabel(modelData.name);
            entity.addComponent<SkyboxModel>() = modelData;
            md.createModel(entity);

            const auto meshCount = source.getComponent<cro::Model>().getMeshData().submeshCount;
            for (auto i = 0u; i < meshCount; ++i)
            {
                const auto& matData = source.getComponent<cro::Model>().getMaterialData(cro::Mesh::IndexData::Pass::Final, i);
                entity.getComponent<cro::Model>().setMaterial(i, matData);
            }

            return true;
        }
    }

    LogW << "Failed to duplicate " << modelData.name << ": file not found" << std::endl;
    return false;
}

void SkyboxState::selectModel(std::uint32_t index)
{
    auto& entities = m_scenes[m_sceneIndex]->getSystem<SkyboxModelSystem>()->getEntities();
    if (!entities.empty())
    {
        //unselect old
        entities[m_skyProperties[m_sceneIndex].selectedModelIndex].getComponent<SkyboxModel>().selected = false;
        m_skyProperties[m_sceneIndex].selectedModelIndex = index;
        entities[m_skyProperties[m_sceneIndex].selectedModelIndex].getComponent<SkyboxModel>().selected = true;

        auto bb = entities[m_skyProperties[m_sceneIndex].selectedModelIndex].getComponent<cro::Model>().getMeshData().boundingBox;
        //TODO offset for non-central origin

        auto& sourceTx = entities[m_skyProperties[m_sceneIndex].selectedModelIndex].getComponent<cro::Transform>();
        sourceTx.addChild(m_wireframeModels[m_sceneIndex][WireframeID::ModelBounds].getComponent<cro::Transform>());
        m_wireframeModels[m_sceneIndex][WireframeID::ModelBounds].getComponent<cro::Transform>().setScale(((bb[1] - bb[0]) / 2.f));
        m_wireframeModels[m_sceneIndex][WireframeID::ModelBounds].getComponent<cro::Transform>().setPosition(bb.getCentre());


        //only pick the euler rotation here, once
        //so that we're always applying it from the UI copy
        m_skyProperties[m_sceneIndex].selectedModelOrientation = glm::eulerAngles(entities[index].getComponent<cro::Transform>().getRotation());
        m_gizmoTransform = entities[index].getComponent<cro::Transform>().getLocalTransform();

        //we keep the scale separate (as it is in the component anyway) to make it easier
        //to extract and apply to the model when the gizmo has rotation
        m_gizmoScale = glm::scale(glm::mat4(1.f), entities[index].getComponent<cro::Transform>().getScale());
    }
}

void SkyboxState::refreshModelLists()
{
    const std::array<std::filesystem::path, ModelInfo::Count> BasePaths =
    {
        "assets/golf/models",
        m_projectSettings.workingDirectory / "golf/models/skybox" / m_projectSettings.id
    };

    const auto processFileList = 
        [this](std::vector<std::filesystem::path>& files, const std::filesystem::path& subdir, std::int32_t i)
        {
            if (files.empty())
            {
                return;
            }

            files.erase(std::remove_if(files.begin(), files.end(),
                [](const std::filesystem::path& p)
                {
                    return p.extension() != ".cmt";
                }), files.end());

            //TODO generate thumbs
            for (const auto& f : files)
            {
                auto& info = m_modelLists[i].emplace_back();
                info.path = subdir / f;
                info.thumbnail = &m_resources.textures.get("assets/editor/images/no_thumb.png");
                info.type = i;
            }
        
        };

    for (auto i = 0; i < ModelInfo::Count; ++i)
    {
        m_modelLists[i].clear();

        //so for the first path it should do the models dir and skybox dir
        //the second path should only be the project files
        auto files = cro::FileSystem::listFiles(BasePaths[i]);
        processFileList(files, {}, i);

        files = cro::FileSystem::listFiles(BasePaths[i] / "skybox");
        processFileList(files, "skybox", i);

        std::sort(m_modelLists[i].begin(), m_modelLists[i].end(), 
            [](const ModelInfo& a, const ModelInfo& b)
            {
                return a.path < b.path;
            });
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
                
                std::filesystem::path modelPath;
                if (data->type == ModelInfo::Core)
                {
                    modelPath = "assets/golf/models" / data->path;
                }
                else
                {
                    modelPath = m_projectSettings.workingDirectory / "golf/models/skybox" / m_projectSettings.id / data->path;
                }

                addSkyboxModel(modelPath, worldPos);
            }
        }
        ImGui::EndDragDropTarget();
    }
}