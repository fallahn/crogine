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

void SkyboxState::addSkyboxModel(const std::filesystem::path& path, const TransformData& tx, bool forceReload)
{
    const auto loadModel = [this, &path, &tx](cro::ModelDefinition& md, std::int32_t sceneIndex)
        {
            auto entity = m_scenes[sceneIndex]->createEntity();
            entity.addComponent<cro::Transform>().setPosition(tx.position);
            entity.getComponent<cro::Transform>().setRotation(tx.rotation);
            entity.getComponent<cro::Transform>().setScale(tx.scale);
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
                    glassMat.setProperty("u_colour", glm::vec4(0.1f));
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
        if (md.loadFromFile(path, false, false, forceReload))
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

void SkyboxState::duplicateSkyboxModel(bool toOtherScene)
{
    auto source = m_scenes[m_sceneIndex]->getSystem<SkyboxModelSystem>()->getEntities()[m_skyProperties[m_sceneIndex].selectedModelIndex];

    const auto& modelData = source.getComponent<SkyboxModel>();
    auto path = m_projectSettings.workingDirectory / "golf/models/skybox" / m_projectSettings.id / modelData.name;
    if (!cro::FileSystem::fileExists(path))
    {
        //fall back to default model path
        path = "assets/golf/models/skybox/" + modelData.name;
    }

    const auto oldScene = m_sceneIndex;
    const auto oldDup = m_editorSettings.duplicateSkyboxModels; //temp disable this as we don't want addSkyboxModel() duplicating too....
    if (toOtherScene)
    {
        m_sceneIndex = (m_sceneIndex + 1) % 2;
    }

    const auto& tx = source.getComponent<cro::Transform>();
    addSkyboxModel(path, {tx.getPosition(), tx.getRotation(), tx.getScale()});
    m_sceneIndex = oldScene;
    m_editorSettings.duplicateSkyboxModels = oldDup;

    LogI << "Duplicated " << modelData.name << std::endl;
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
        m_wireframeModels[m_sceneIndex][WireframeID::ModelBounds].getComponent<cro::Model>().setHidden(false);


        //only pick the euler rotation here, once
        //so that we're always applying it from the UI copy
        m_skyProperties[m_sceneIndex].selectedModelOrientation = glm::eulerAngles(entities[index].getComponent<cro::Transform>().getRotation());
        m_gizmoTransform = entities[index].getComponent<cro::Transform>().getLocalTransform();

        //we keep the scale separate (as it is in the component anyway) to make it easier
        //to extract and apply to the model when the gizmo has rotation
        m_gizmoScale = glm::scale(glm::mat4(1.f), entities[index].getComponent<cro::Transform>().getScale());
    }
}

void SkyboxState::removeModel(std::vector<cro::Entity>& entities)
{
    if (!entities.empty())
    {
        const auto& name = entities[m_skyProperties[m_sceneIndex].selectedModelIndex].getComponent<SkyboxModel>().name;
        if (cro::FileSystem::showMessageBox("Confirm", "Are you sure you want to remove " + name + "?", cro::FileSystem::YesNo) == cro::DialogueResult::Yes)
        {
            m_scenes[m_sceneIndex]->destroyEntity(entities[m_skyProperties[m_sceneIndex].selectedModelIndex]);
            if (m_skyProperties[m_sceneIndex].selectedModelIndex > 0u)
            {
                m_skyProperties[m_sceneIndex].selectedModelIndex--;
            }
            selectModel(m_skyProperties[m_sceneIndex].selectedModelIndex);
        }
    }

    if (entities.size() == 1)
    {
        //we've just removed the last model
        m_wireframeModels[WireframeID::ModelBounds][m_sceneIndex].getComponent<cro::Model>().setHidden(true);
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

std::filesystem::path SkyboxState::importModel()
{
    if (m_importFilename.empty())
    {
        cro::FileSystem::showMessageBox("Error", "Please enter a file name");
        return {};
    }

    filterFileName(m_importFilename);

    std::filesystem::path outpath = m_projectSettings.workingDirectory / "golf/models/skybox" / m_projectSettings.id / m_importFilename;
    outpath.replace_extension("cmb");

    const bool needsReload = cro::FileSystem::fileExists(outpath);
    if (needsReload
        && cro::FileSystem::showMessageBox("Confirmation", "A model with this name exists, overwrite?", cro::FileSystem::ButtonType::YesNo) == cro::DialogueResult::No)
    {
        return {};
    }

    //actually import file and save converted binary
    const bool importAnimation = m_gltfImporter.getNodes()[m_importNodeIndex].skin != -1;
    cro::GltfImport::ImportResult importResult;
    if (!m_gltfImporter.parseGLTFNode(m_importNodeIndex, importAnimation, importResult))
    {
        cro::FileSystem::showMessageBox("Error", "Failed to parse glTF node. See console fore details");
        return {};
    }

    //hack for vertex coloured models with no reflection to fix the colour...
    if (importResult.attributeFlags & cro::VertexProperty::Colour)
    {
        //ignore models which go below the horizon as they probably had their
        //colours specifically set for the skybox
        if (importResult.aabb[0].y >= -0.5f)
        {
            for (auto i = 0u; i < importResult.vertexData.size(); i += importResult.vertexStride)
            {
                importResult.vertexData[i + 3] = 1.f;
                importResult.vertexData[i + 4] = 1.f;
                importResult.vertexData[i + 5] = 1.f;
                importResult.vertexData[i + 6] = 1.f;
            }
        }
    }


    ModelMetaData md;
    auto data = prepareModelBinary(importResult, md);

    //this is actually used asa buffer to store the animation data
    //and is pointed to by the BinaryDataCollection - so needs to live
    //here long enough that with can be read while the file is written
    cro::Skeleton temp;
    if (importAnimation)
    {
        if (m_gltfImporter.parseGLTFAnimations())
        {
            m_gltfImporter.parseGLTFSkin(m_importNodeIndex, temp);

            prepareModelAnimation(temp, data, md);
        }
    }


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
            obj->addProperty("animated").setValue(false);

            //write material data
            switch (m_materialSlots[i].type)
            {
            case MaterialSlot::Skinned:
                obj->addProperty("skinned").setValue(true);
                [[fallthrough]];
            default:
            case MaterialSlot::Horizon:
                obj->addProperty("name").setValue("Untitled");
                obj->addProperty("double_sided").setValue(false);
                obj->addProperty("use_mipmaps").setValue(true);
                obj->addProperty("blendmode").setValue("none");
                obj->addProperty("colour").setValue(cro::Colour::White);

                if (!m_materialSlots[i].texturePath.empty()
                    && cro::FileSystem::fileExists(m_materialSlots[i].texturePath))
                {
                    auto dst = outpath.parent_path() / m_materialSlots[i].texturePath.filename();
                    dst.replace_extension("");
                    dst += "_diffuse";
                    dst.replace_extension(m_materialSlots[i].texturePath.extension());

                    std::error_code ec;
                    std::filesystem::copy_file(m_materialSlots[i].texturePath, dst, std::filesystem::copy_options::overwrite_existing, ec);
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
                obj->addProperty("name").setValue("glass");
                obj->addProperty("double_sided").setValue(true);
                obj->addProperty("blendmode").setValue("alpha");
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
    auto thumbPath = getThumbnailDir(ModelInfo::Project) / outpath.filename();
    thumbPath.replace_extension(".png");
    if (createDefaultThumb)
    {
        createThumbnail(outpath, thumbPath);
    }

    refreshModelLists();

    cro::FileSystem::showMessageBox("Success", "Model imported successfully");

    outpath.replace_extension(".cmt");

    //if this overwrites an existing model we need to force reload
    //the data to flush the resource collection
    if (needsReload)
    {
        //temporarily stop the addModel() func duplicating models
        const auto oldDuplicate = m_editorSettings.duplicateSkyboxModels;
        m_editorSettings.duplicateSkyboxModels = false;

        const auto oldSceneIndex = m_sceneIndex;

        for (auto i = 0u; i < m_scenes.size(); ++i)
        {
            auto& entities = m_scenes[i]->getSystem<SkyboxModelSystem>()->getEntities();
            m_sceneIndex = i;
            for (auto e : entities)
            {
                if (e.getComponent<SkyboxModel>().name == outpath.filename())
                {
                    const auto& tx = e.getComponent<cro::Transform>();
                    addSkyboxModel(outpath, { tx.getPosition(), tx.getRotation(), tx.getScale() }, true);
                    m_scenes[i]->destroyEntity(e);
                }
            }
        }

        m_editorSettings.duplicateSkyboxModels = oldDuplicate;
        m_sceneIndex = oldSceneIndex;
        
        //update browser thumbnail
        if (auto ent = std::find_if(m_modelLists[ModelInfo::Project].begin(), m_modelLists[ModelInfo::Project].end(), 
            [&outpath](const ModelInfo& m) { return m.path == outpath.filename(); });
            ent != m_modelLists[ModelInfo::Project].end())
        {
            ent->thumbnail->loadFromFile(thumbPath);
        }
    }

    return outpath;
}

void SkyboxState::removeFileFromDisk(const std::filesystem::path& filename)
{
    if (cro::FileSystem::showMessageBox("Confirm", "Are you sure you wish to delete " + filename.string() + "?\nThis will delete the model files permanently from\nyour project and they will need to be imported again.", cro::FileSystem::YesNo, cro::FileSystem::Warning) == cro::DialogueResult::Yes)
    {
        auto path = m_projectSettings.workingDirectory / "golf/models/skybox" / m_projectSettings.id / filename;
        std::error_code ec;

        const auto deleteFile = 
            [&ec](const std::filesystem::path& p)
            {
                std::filesystem::remove(p, ec);
                //LogI << "Deleted " << p << std::endl;
                if (ec)
                {
                    LogW << "Failed to delete file " << p.filename() << ": " << ec.message() << std::endl;
                }
            };

        //make sure we tidy up all referenced files
        //by reading the config first
        cro::ConfigFile cfg;
        if (cfg.loadFromFile(path))
        {
            auto assetPath = path;
            for (const auto& prop : cfg.getProperties())
            {
                if (prop.getName() == "mesh")
                {
                    assetPath.replace_filename(prop.getValue<std::filesystem::path>());
                    deleteFile(assetPath);
                }
            }
            
            for (const auto& obj : cfg.getObjects())
            {
                if (obj.getName() == "material")
                {
                    for (const auto& prop : obj.getProperties())
                    {
                        if (prop.getName() == "diffuse")
                        {
                            assetPath.replace_filename(prop.getValue<std::filesystem::path>().filename());
                            deleteFile(assetPath);
                        }
                    }
                }
            }
        }
        
        deleteFile(path);

        //remove the thumbnail
        auto thumbPath = m_projectSettings.workingDirectory / "editor/skybox" / path.filename();
        thumbPath.replace_extension(".png");
        deleteFile(thumbPath);

        //finally remove all instances from the scene and save so we don't
        //try loading missing models on next project opening
        for (auto i = 0u; i < m_scenes.size(); ++i)
        {
            auto& entities = m_scenes[i]->getSystem<SkyboxModelSystem>()->getEntities();
            auto entitySize = entities.size(); //entities aren't removed immediately so we track manually the size to clamp to

            for (auto e : entities)
            {
                const auto& name = e.getComponent<SkyboxModel>().name;
                if (name == filename)
                {
                    m_scenes[i]->destroyEntity(e);
                    entitySize--;
                }
            }
            m_skyProperties[i].selectedModelIndex = entitySize == 0u ? 0u :
                std::clamp(m_skyProperties[i].selectedModelIndex, 0u, static_cast<std::uint32_t>(entitySize - 1));
        }
        selectModel(m_skyProperties[m_sceneIndex].selectedModelIndex);
        saveSkyboxFiles();
    }

    //DO THIS LAST AS IT INVALIDATES THE MESSAGE POINTER WHICH BROUGHT US HERE
    //TODO FIXME!! this is probably going to be the cause of many subtle bugs...
    refreshModelLists();
}