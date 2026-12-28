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

namespace
{

}


void SkyboxState::addSkyboxModel(const std::filesystem::path& path, glm::vec3 position)
{
    const auto loadModel = [this, &path, &position](cro::ModelDefinition& md, std::int32_t sceneIndex)
        {
            auto entity = m_scenes[sceneIndex]->createEntity();
            entity.addComponent<cro::Transform>().setPosition(position);
            entity.addComponent<SkyboxModel>().name = U8PATH_CAST(path.filename());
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
        "assets/golf/models/skybox",
        m_projectSettings.workingDirectory / "golf/models/skybox" / m_projectSettings.id
    };

    const auto processFileList = 
        [this](std::vector<std::filesystem::path>& files, std::int32_t i)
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

            for (const auto& f : files)
            {
                auto thumbPath = getThumbnailDir(i) / f;
                thumbPath.replace_extension(".png");

                auto& info = m_modelLists[i].emplace_back();
                info.path = f;
                info.thumbnail = &m_resources.textures.get(cro::FileSystem::fileExists(thumbPath) ? thumbPath : "assets/editor/images/no_thumb.png");
                info.type = i;
            }
        
        };

    for (auto i = 0; i < ModelInfo::Count; ++i)
    {
        m_modelLists[i].clear();

        auto files = cro::FileSystem::listFiles(BasePaths[i]);
        processFileList(files, i);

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
                    modelPath = "assets/golf/models/skybox" / data->path;
                }
                else
                {
                    modelPath = m_projectSettings.workingDirectory / "golf/models/skybox" / m_projectSettings.id / data->path;
                }

                addSkyboxModel(modelPath, worldPos);

                {
                    //check thumbnail exists and create if needed
                    //TODO this should be done when the model is imported *anyway*
                    if (data->type == ModelInfo::Project)
                    {
                        std::filesystem::path thumbPath = getThumbnailDir(data->type) / modelPath.filename();
                        thumbPath.replace_extension(".png");

                        if (!cro::FileSystem::fileExists(thumbPath))
                        {
                            createThumbnail(modelPath, thumbPath);
                            //data->thumbnail = &m_sharedMaterials.sharedResources.textures.get(thumbPath);
                            //hmm this only points to ImGui's copy - so refresh the lists here to pick up the new thumbnail...
                            refreshModelLists();
                        }
                    }
#ifdef CRO_DEBUG_
                    else
                    {
                        //this is built in
                        std::filesystem::path thumbPath = getThumbnailDir(data->type) / modelPath.filename();
                        thumbPath.replace_extension(".png");

                        //these should be packed so we can't actually generate thumbnails in release builds...
                        if (!cro::FileSystem::fileExists(thumbPath))
                        {
                            createThumbnail(modelPath, thumbPath);
                            refreshModelLists();
                        }
                    }
#endif
                }
            }
        }
        ImGui::EndDragDropTarget();
    }
}

std::filesystem::path SkyboxState::getThumbnailDir(std::int32_t modelType)
{
    return modelType == ModelInfo::Core ?
        "assets/editor/images/thumbnails/skybox" :
        m_projectSettings.workingDirectory / "editor/skybox";
}

void SkyboxState::createThumbnail(const std::filesystem::path& modelPath, const std::filesystem::path& thumbnailPath)
{
    cro::ModelDefinition md(m_sharedMaterials.sharedResources);
    if (md.loadFromFile(modelPath))
    {
        auto entity = m_thumbnailScene.createEntity();
        entity.addComponent<cro::Transform>();
        md.createModel(entity);

        entity.getComponent<cro::Model>().getMaterialData(cro::Mesh::IndexData::Final, 0).doubleSided = true;

        //TODO this gives terrible results, we eneeed to figure
        //out a better way to frame the model.
        auto box = entity.getComponent<cro::Model>().getMeshData().boundingBox;
        box[0].y = std::max(box[0].y, 0.f);
        
        const auto width = box[1].x - box[0].x;
        const auto height = box[1].y - box[0].y;
        const auto depth = box[1].z - box[0].z;
        
        auto size = width / 2.f;
        const auto target = box.getCentre();
        glm::vec3 pos = glm::vec3(0.f, 1.f, depth * 2.f);

        if (depth > height)
        {
            //top down
            if (depth > width)
            {
                size = depth / 2.f;
            }
            pos = { 0.f, height * 2.f, -1.f };
        }
        else
        {
            if (height > width)
            {
                size = height / 2.f;
            }
        }
        const auto camTx = glm::inverse(glm::lookAt(pos, target, cro::Transform::Y_AXIS));
        
        auto camera = m_thumbnailScene.getActiveCamera();
        camera.getComponent<cro::Transform>().setLocalTransform(camTx);

        camera.getComponent<cro::Camera>().setOrthographic(-size, size, -size, size, -1.f, SkyboxExtents * 4.f);

        m_thumbnailScene.simulate(0.f);

        if (!m_thumbnailTexture.available())
        {
            m_thumbnailTexture.create(96, 96);
        }

        m_thumbnailTexture.clear(cro::Colour(0.f, 0.f, 0.f, 0.2f));
        m_thumbnailScene.render();
        m_thumbnailTexture.display();

        m_thumbnailScene.destroyEntity(entity);
        m_thumbnailScene.simulate(0.f);

        m_thumbnailTexture.saveToFile(thumbnailPath);
    }
}

void SkyboxState::importModel()
{
    if (m_importFilename.empty())
    {
        cro::FileSystem::showMessageBox("Error", "Please enter a file name");
        return;
    }

    cro::Util::String::replace(m_importFilename, '/', '_');
    cro::Util::String::replace(m_importFilename, '\\', '_');
    cro::Util::String::replace(m_importFilename, '\'', '_');
    cro::Util::String::replace(m_importFilename, '\"', '_');
    cro::Util::String::replace(m_importFilename, ':', '_');
    cro::Util::String::replace(m_importFilename, '|', '_');
    cro::Util::String::replace(m_importFilename, '?', '_');
    cro::Util::String::replace(m_importFilename, '*', '_');
    cro::Util::String::replace(m_importFilename, '<', '_');
    cro::Util::String::replace(m_importFilename, '>', '_');
    cro::Util::String::replace(m_importFilename, '^', '_');
    cro::Util::String::replace(m_importFilename, '\n', '_');
    cro::Util::String::replace(m_importFilename, '\r', '_');
    cro::Util::String::replace(m_importFilename, '\t', '_');
    cro::Util::String::replace(m_importFilename, '\a', '_');
    cro::Util::String::replace(m_importFilename, '\b', '_');
    cro::Util::String::replace(m_importFilename, '\v', '_');
    cro::Util::String::replace(m_importFilename, '\f', '_');
    //cro::Util::String::replace(m_importFilename, '\e', '_');
    cro::Util::String::replace(m_importFilename, ' ', '_');
    m_importFilename = cro::Util::String::toLower(m_importFilename);

    std::filesystem::path outpath = m_projectSettings.workingDirectory / "golf/models/skybox" / m_projectSettings.id / m_importFilename;
    outpath.replace_extension("cmb");

    if (cro::FileSystem::fileExists(outpath)
        && !cro::FileSystem::showMessageBox("Confirmation", "Output file exists, overwrite?", cro::FileSystem::ButtonType::YesNo))
    {
        return;
    }

    //actually import file and save converted binary
    const bool importAnimation = m_gltfImporter.getNodes()[m_importNodeIndex].skin != -1;
    cro::GltfImport::ImportResult importResult;
    if (!m_gltfImporter.parseGLTFNode(m_importNodeIndex, importAnimation, importResult))
    {
        cro::FileSystem::showMessageBox("Error", "Failed to parse glTF node. See console fore details");
        return;
    }

    cro::Skeleton temp; //FIXME
    if (importAnimation)
    {
        if (m_gltfImporter.parseGLTFAnimations())
        {
            m_gltfImporter.parseGLTFSkin(m_importNodeIndex, temp);
        }
    }

    //TODO include animation data
    ModelMetaData md;
    auto data = prepareModelBinary(importResult, md);
    if (cro::Detail::ModelBinary::write(outpath, data))
    {
        cro::ConfigFile cfg("model", U8PATH_CAST(outpath.stem()));
        cfg.addProperty("mesh").setValue(outpath.filename());
        cfg.addProperty("cast_shadows").setValue(false);

        for (auto i = 0u; i < data.indexSizes.size(); ++i)
        {
            auto* obj = cfg.addObject("material", "Unlit");
            obj->addProperty("smooth").setValue(true);
            obj->addProperty("repeat").setValue(true);
            obj->addProperty("depth_test").setValue(true);
            obj->addProperty("double_sided").setValue(false);
            obj->addProperty("animated").setValue(false);

            //write material data
            switch (m_materialSlots[i].type)
            {
            case MaterialSlot::Skinned:
                obj->addProperty("skinned").setValue(true);
                [[fallthrough]];
            default:
            case MaterialSlot::Horizon:
                obj->addProperty("use_mipmaps").setValue(true);
                obj->addProperty("blend_mode").setValue("none");
                obj->addProperty("colour").setValue(cro::Colour::White);

                if (!m_materialSlots[i].texturePath.empty()
                    && cro::FileSystem::fileExists(m_materialSlots[i].texturePath))
                {
                    auto dst = outpath.parent_path() / m_materialSlots[i].texturePath.filename();
                    dst.replace_extension("");
                    dst += "_diffuse";
                    dst.replace_extension(m_materialSlots[i].texturePath.extension());

                    std::error_code ec;
                    std::filesystem::copy_file(m_materialSlots[i].texturePath, dst, ec);
                    if (ec)
                    {
                        LogW << "Failed copying texture to output directory: " << ec.message() << std::endl;
                    }
                    else
                    {
                        obj->addProperty("diffuse").setValue(("assets/golf/models/skybox/" + m_projectSettings.id) / dst.filename());
                    }
                }
                break;
            case MaterialSlot::Glass:
                obj->setId("VertexLit");
                obj->addProperty("blend_mode").setValue("alpha");
                m_materialSlots[i].glassColour.a = 0.25f;
                obj->addProperty("colour").setValue(m_materialSlots[i].glassColour);
                obj->addProperty("mask_colour").setValue(glm::vec4(1.f, 1.f, 0.f, 0.26f));
                obj->addObject("tags")->addProperty("tag").setValue("glass");
                break;
            }
        }
    
        outpath.replace_extension(".cmt");
        cfg.saveToFile(outpath);
    }


    bool createDefaultThumb = true;

    //resize and copy the thumbnail if it exists
    if (cro::FileSystem::fileExists(m_thumbnailPath))
    {
        cro::Image img;
        if (!img.loadFromFile(m_thumbnailPath))
        {
            //hmm do we message here? it should be printed to console
            // by the image class, but could easily get drowned out
            //cro::FileSystem::showMessageBox("Warning", "Could not open thumbnail image, a default image will be generated.");
        }
        else
        {
            if (img.resize({ 96u, 96u }))
            {
                createDefaultThumb = false;
                outpath.replace_extension(".png");
                img.saveToFile(outpath);
            }
        }
    }

    //create a default thumbnail if not - although this should be automatically done when adding the model to the scene
    if (createDefaultThumb)
    {
        auto thumbPath = getThumbnailDir(ModelInfo::Project) / outpath.filename();
        thumbPath.replace_extension(".png");
        createThumbnail(outpath, thumbPath);
    }

    refreshModelLists();

    cro::FileSystem::showMessageBox("Success", "Model imported successfully");
}