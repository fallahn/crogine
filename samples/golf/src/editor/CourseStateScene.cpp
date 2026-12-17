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
#include "EditorConsts.hpp"
#include "SharedMaterialData.hpp"
#include "../golf/Billboard.hpp"
#include "../golf/GameConsts.hpp"
#include "../golf/SharedStateData.hpp"
#include "../golf/Treeset.hpp"

#include <crogine/ecs/components/Camera.hpp>
#include <crogine/ecs/components/ShadowCaster.hpp>
#include <crogine/graphics/DynamicMeshBuilder.hpp>
#include <crogine/graphics/SpriteSheet.hpp>

#include "../ErrorCheck.hpp"

void CourseState::createTerrain()
{
    //terrain mesh
    cro::ImageArray<std::uint8_t> mapImage;
    if (!mapImage.loadFromFile("assets/golf/images/island_height.png", true)) 
    {
        LogE << "Looks like you forgot to pack the height map..." << std::endl;
        return;
    }

    const auto heightAt = [&](std::uint32_t x, std::uint32_t y)
        {
            //TODO we're sampleing a RGBA image for a single channel
            //this could be reduced in size...
            auto size = mapImage.getDimensions();

            if (x < 0 || x >= size.x)
            {
                return 0.f;
            }
            if (y < 0 || y >= size.y)
            {
                return 0.f;
            }

            x = std::min(size.x - 1, std::max(0u, x));
            y = std::min(size.y - 1, std::max(0u, y));

            auto index = y * size.x + x;
            index *= 4;
            return (static_cast<float>(mapImage[index + 1]) / 255.f) * 1.7f;// *MaxTerrainHeight;
        };

    for (auto i = 0u; i < m_terrainBuffer.size(); ++i)
    {
        std::uint32_t x = i % TerrainX;
        std::uint32_t y = i / TerrainX;

        const auto height = heightAt(x, y);

        //normal calc
        const auto l = heightAt(x - 1, y);
        const auto r = heightAt(x + 1, y);
        const auto u = heightAt(x, y + 1);
        const auto d = heightAt(x, y - 1);

        glm::vec3 normal = { l - r, 2.f, -(d - u) };
        normal = glm::normalize(normal);

        m_terrainBuffer[i].position = { static_cast<float>(x), height, -static_cast<float>(y) };
        m_terrainBuffer[i].colour = DefaultGrassColour;
        m_terrainBuffer[i].normal = normal;
        m_terrainBuffer[i].targetPosition = m_terrainBuffer[i].position;
        //TODO we don't need the tan/bitan properties in the vertex
        //which are otherwise used as morph targets, but we're recycling
        //the existing data structures from the game to makes sure the
        //preview is as faithful as possible.
    }

    static constexpr auto xCount = TerrainX;
    static constexpr auto yCount = TerrainY;
    std::vector<std::uint32_t> indices;

    for (auto y = 0u; y < yCount - 1; ++y)
    {
        if (y > 0)
        {
            indices.push_back((y + 1) * xCount);
        }

        for (auto x = 0u; x < xCount; x++)
        {
            indices.push_back(((y + 1) * xCount) + x);
            indices.push_back((y * xCount) + x);
        }

        if (y < yCount - 2)
        {
            indices.push_back((y * xCount) + (xCount - 1));
        }
    }


    const auto& shader = m_resources.shaders.get(ShaderID::Terrain);
    m_terrainProperties.morphUniform = shader.getUniformID("u_morphTime");
    m_terrainProperties.shaderID = shader.getGLHandle();

    auto flags = cro::VertexProperty::Position | cro::VertexProperty::Colour | cro::VertexProperty::Normal |
        cro::VertexProperty::Tangent | cro::VertexProperty::Bitangent; //use tan/bitan slots to store target position/normal
    auto meshID = m_resources.meshes.loadMesh(cro::DynamicMeshBuilder(flags, 1, GL_TRIANGLE_STRIP));
    auto terrainMat = m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::Terrain]);
    terrainMat.setProperty("u_noiseColour", DefaultGrassTint);
    terrainMat.addCustomSetting(GL_CLIP_DISTANCE1);


    //we still have to write to shadow map to receive shadows...
    const auto& shadowShader = m_resources.shaders.get(ShaderID::TerrainShadow);
    m_terrainProperties.morphUniformShadow = shadowShader.getUniformID("u_morphTime");
    m_terrainProperties.shaderIDShadow = shadowShader.getGLHandle();

    auto terrainShadowMat = m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::TerrainShadow]);
    terrainShadowMat.addCustomSetting(GL_CLIP_DISTANCE1);

    auto& terrainMeshData = m_resources.meshes.getMesh(meshID);
    terrainMeshData.attributes[cro::Mesh::Attribute::Colour].glNormalised = GL_TRUE;
    terrainMeshData.attributes[cro::Mesh::Attribute::Colour].glType = GL_UNSIGNED_BYTE;
    terrainMeshData.vertexSize = cro::MeshBuilder::getVertexSize(terrainMeshData.attributes);

    auto entity = m_gameScene.createEntity();
    entity.addComponent<cro::Transform>().setPosition({ -static_cast<float>(TerrainX / 2), TerrainLevel, static_cast<float>(TerrainY / 2) });
    
    /*entity.addComponent<cro::Callback>().function =
        [this](cro::Entity e, float dt)
        {
            m_terrainProperties.morphTime = std::min(1.f, m_terrainProperties.morphTime + dt);
            glCheck(glUseProgram(m_terrainProperties.shaderID));
            glCheck(glUniform1f(m_terrainProperties.morphUniform, m_terrainProperties.morphTime));
            glCheck(glUseProgram(m_terrainProperties.shaderIDShadow));
            glCheck(glUniform1f(m_terrainProperties.morphUniformShadow, m_terrainProperties.morphTime));

            if (m_terrainProperties.morphTime == 1)
            {
                e.getComponent<cro::Callback>().active = false;
            }
        };*/
    entity.addComponent<cro::Model>(terrainMeshData, terrainMat);
    entity.getComponent<cro::Model>().setShadowMaterial(0, terrainShadowMat);
    entity.getComponent<cro::Model>().setRenderFlags(~(RenderFlags::MiniMap | RenderFlags::MiniGreen));
    entity.addComponent<cro::ShadowCaster>();
    m_terrainEntity = entity;

    static constexpr std::array MinBounds = { 0.f, 0.f };
    static constexpr std::array MaxBounds = { static_cast<float>(TerrainX), static_cast<float>(TerrainY) };

    auto* meshData = &entity.getComponent<cro::Model>().getMeshData();
    meshData->vertexCount = static_cast<std::uint32_t>(m_terrainBuffer.size());
    meshData->boundingBox[0] = glm::vec3(0.f, -10.f, 0.f);
    meshData->boundingBox[1] = glm::vec3(MaxBounds[0], 10.f, -MaxBounds[1]);
    meshData->boundingSphere.centre = { MaxBounds[0] / 2.f, 0.f, -MaxBounds[1] / 2.f };
    meshData->boundingSphere.radius = glm::length(meshData->boundingSphere.centre);
    m_terrainProperties.vbo = meshData->vboAllocation.bufferID;
    
    //update buffer data
    cro::DynamicMeshBuilder::setVertexData(*meshData, cro::DataArray(m_terrainBuffer.data(), m_terrainBuffer.size()));

    auto* submesh = &meshData->indexData[0];
    submesh->indexCount = static_cast<std::uint32_t>(indices.size());
    cro::DynamicMeshBuilder::setIndexData(*meshData, { cro::DataArray(indices.data(), indices.size()) });
}

void CourseState::setTerrainColour(cro::Colour colour, cro::Colour tint)
{
    for (auto& v : m_terrainBuffer)
    {
        v.colour = colour;
    }

    //upload VBO data
    glCheck(glBindBuffer(GL_ARRAY_BUFFER, m_terrainProperties.vbo));
    glCheck(glBufferData(GL_ARRAY_BUFFER, sizeof(TerrainVertex) * m_terrainBuffer.size(), m_terrainBuffer.data(), GL_STATIC_DRAW));
    glCheck(glBindBuffer(GL_ARRAY_BUFFER, 0));

    m_terrainEntity.getComponent<cro::Model>().setMaterialProperty(0, "u_noiseColour", tint);
}

void CourseState::updateSkyboxCamera(float dt)
{
    const auto activeCam = m_gameScene.getActiveCamera();

    const auto& srcCam = activeCam.getComponent<cro::Camera>();
    auto& dstCam = m_skyScene.getActiveCamera().getComponent<cro::Camera>();

    //we want the sky zoom to be less profound, to emulate distance
    const auto baseFov = m_editorSettings.fov * cro::Util::Const::degToRad;
    const auto ratio = srcCam.getFOV() / baseFov;
    float diff = 1.f - ratio;
    diff -= (diff / 32.f);

    dstCam.viewport = srcCam.viewport;
    dstCam.setPerspective(baseFov * (1.f - diff), srcCam.getAspectRatio(), 0.01f, 14.f);

    static constexpr float HeightScale = 128.f;

    m_skyScene.getActiveCamera().getComponent<cro::Transform>().setRotation(activeCam.getComponent<cro::Transform>().getWorldRotation());
    auto pos = activeCam.getComponent<cro::Transform>().getWorldPosition();
    pos.x = 0.f;
    pos.y /= HeightScale;
    pos.z = 0.f;
    m_skyScene.getActiveCamera().getComponent<cro::Transform>().setPosition(pos);

    m_skyScene.simulate(dt);
}

void CourseState::toggleNightPreview()
{
    saveSettings();
    applySkyboxPreview();

    //switch between day / night versions of audio
    const bool wasPlaying = m_editorSettings.audioscapePlaying;
    pauseAudioPreview();
    m_editorSettings.audioscapeChanged = true;

    if (wasPlaying)
    {
        playAudioPreview();
    }

    //clear this to black as we don't update it
    //during the day preview and we don't want
    //old data hanging around...
    m_sharedMaterials.lightBlurTexture.clear(cro::Colour::Black);
    m_sharedMaterials.lightBlurTexture.display();

    m_sharedMaterials.lightMap.clear(cro::Colour::Black);
    m_sharedMaterials.lightMap.display();
}

void CourseState::loadSkyboxPreview()
{
    if (m_skyboxFiles.empty())
    {
        LogW << "No skybox files have been found..." << std::endl;
        return;
    }

    const auto parseSkybox =
        [this](const std::filesystem::path& path, SkyboxPreview& dest)
        {
            //reset existing data
            for (auto e : dest.models)
            {
                m_skyScene.destroyEntity(e);
            }
            m_skyScene.simulate(0.f); //flush deletion immediately

            dest.models.clear();
            dest.top = SkyTop;
            dest.bottom = TextNormalColour;

            bool loadClouds = true;

            struct PropData final
            {
                std::string path;
                glm::vec3 position = glm::vec3(0.f);
                glm::vec3 scale = glm::vec3(0.f);
                float rotation = 0.f;
                bool useSunlight = false;
            };
            std::vector<PropData> propModels;

            dest.showLensFlare = false;

            cro::ConfigFile cfg;
            if (cfg.loadFromFile(path))
            {
                const auto& props = cfg.getProperties();
                for (const auto& p : props)
                {
                    const auto& name = p.getName();
                    if (name == "sky_top"
                        /*&& (noRain || materials.nightTime)*/)
                    {
                        dest.top = p.getValue<cro::Colour>();
                    }
                    else if (name == "sky_bottom")
                    {
                        dest.bottom = p.getValue<cro::Colour>();
                    }
                    else if (name == "stars")
                    {
                        dest.stars = p.getValue<float>();
                    }
                    else if (name == "sun_colour")
                    {
                        //TODO hmmm... where is this used?
                        //materials.sunColour = p.getValue<cro::Colour>();
                    }

                    else if (name == "sun_pos")
                    {
                        dest.showLensFlare = true;
                        dest.lensFlarePos = p.getValue<glm::vec3>();
                    }

                    else if (name == "clouds")
                    {
                        loadClouds = p.getValue<bool>();
                    }
                    else if (name == "water")
                    {
                        dest.showWater = p.getValue<bool>();
                    }
                }

                const auto& objs = cfg.getObjects();
                for (const auto& obj : objs)
                {
                    const auto& name = obj.getName();
                    if (name == "prop")
                    {
                        auto& data = propModels.emplace_back();
                        const auto& props = obj.getProperties();
                        for (const auto& p : props)
                        {
                            const auto& propName = p.getName();
                            if (propName == "model")
                            {
                                data.path = p.getValue<std::string>();
                            }
                            else if (propName == "position")
                            {
                                data.position = p.getValue<glm::vec3>();
                            }
                            else if (propName == "rotation")
                            {
                                data.rotation = p.getValue<float>();
                            }
                            else if (propName == "scale")
                            {
                                data.scale = p.getValue<glm::vec3>();
                            }
                            else if (propName == "skylight")
                            {
                                data.useSunlight = p.getValue<bool>();
                            }
                        }
                    }
                }
            }


            cro::ModelDefinition md(m_resources);
            for (const auto& model : propModels)
            {
                if (md.loadFromFile(model.path))
                {
                    auto entity = m_skyScene.createEntity();
                    entity.addComponent<cro::Transform>().setPosition(model.position);
                    entity.getComponent<cro::Transform>().rotate(cro::Transform::Y_AXIS, model.rotation * cro::Util::Const::degToRad);
                    entity.getComponent<cro::Transform>().setScale(model.scale);
                    //entity.setLabel(U8PATH_CAST(cro::FileSystem::getFileName(model.path)));
                    md.createModel(entity);

                    dest.root.getComponent<cro::Transform>().addChild(entity.getComponent<cro::Transform>());
                    dest.models.push_back(entity);

                    std::int32_t matID = -1;
                    if (model.useSunlight
                        && m_sharedMaterials.materialIDs[MaterialID::HorizonSun] != -1)
                    {
                        matID = m_sharedMaterials.materialIDs[MaterialID::HorizonSun];
                    }
                    else
                    {
                        //might have a moon shader
                        if (!entity.getComponent<cro::Model>().getMaterialData(cro::Mesh::IndexData::Final, 0).customShader)
                        {
                            matID = m_sharedMaterials.materialIDs[MaterialID::Horizon];
                        }
                    }

                    if (matID > -1)
                    {
                        auto material = m_resources.materials.get(matID);

                        if (md.hasSkeleton() && m_sharedMaterials.materialIDs[MaterialID::CelTexturedSkinned] > -1)
                        {
                            material = m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::CelTexturedSkinned]);
                            entity.getComponent<cro::Skeleton>().play(0);
                        }

                        for (auto i = 0u; i < entity.getComponent<cro::Model>().getMeshData().submeshCount; ++i)
                        {
                            if (md.hasTag(i, "glass"))
                            {
                                if (m_sharedMaterials.materialIDs[MaterialID::Glass] != -1)
                                {
                                    auto glassMat = m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::Glass]);
                                    applyMaterialData(md, glassMat, i);
                                    entity.getComponent<cro::Model>().setMaterial(i, glassMat);
                                }
                                else
                                {
                                    LogW << "Model " << model.path << " has glass material but no material available." << std::endl;
                                    applyMaterialData(md, material, i);
                                    entity.getComponent<cro::Model>().setMaterial(i, material);
                                }
                            }
                            else
                            {
                                //don't apply this material if a custom one was loaded with the model
                                if (!entity.getComponent<cro::Model>().getMaterialData(cro::Mesh::IndexData::Final, i).customShader)
                                {
                                    applyMaterialData(md, material, i);
                                    entity.getComponent<cro::Model>().setMaterial(i, material);
                                }
                            }
                        }
                    }

                    //add auto rotation if this model is set to > 360
                    if (model.rotation > 360)
                    {
                        float speed = (std::fmod(model.rotation, 360.f) * cro::Util::Const::degToRad) / 4.f;

                        entity.addComponent<cro::Callback>().active = true;
                        entity.getComponent<cro::Callback>().setUserData<float>(1.f);
                        entity.getComponent<cro::Callback>().function =
                            [speed](cro::Entity e, float dt)
                            {
                                auto currSpeed = speed * e.getComponent<cro::Callback>().getUserData<float>();
                                e.getComponent<cro::Transform>().rotate(cro::Transform::Y_AXIS, currSpeed * dt);
                            };
                    }
                }
            }



            cro::Entity cloudEnt;
            if (loadClouds &&
                md.loadFromFile(std::filesystem::path("assets/golf/models/skybox/cloud_ring.cmt")))
            {
                auto entity = m_skyScene.createEntity();
                entity.addComponent<cro::Transform>();
                md.createModel(entity);

                dest.root.getComponent<cro::Transform>().addChild(entity.getComponent<cro::Transform>());
                dest.models.push_back(entity);

                cloudEnt = entity;
            }
            return cloudEnt;
        };

    auto clouds = parseSkybox(m_skyboxFiles[m_skyboxIndex], m_skyboxDay);
    if (clouds.isValid()
        && clouds.hasComponent<cro::Model>())
    {
        auto material = m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::CloudRing]);
        material.setProperty("u_skyColourTop", m_skyboxDay.top);
        material.setProperty("u_skyColourBottom", m_skyboxDay.top);
        clouds.getComponent<cro::Model>().setMaterial(0, material);
    }

    auto path = m_skyboxFiles[m_skyboxIndex];
    path.replace_extension();
    path += "_n";
    path.replace_extension(".sbf");
    clouds = parseSkybox(path, m_skyboxNight);

    if (clouds.isValid())
    {
        auto material = m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::CloudRing]);
        material.setProperty("u_skyColourTop", m_skyboxNight.top);
        material.setProperty("u_skyColourBottom", m_skyboxNight.top);
        clouds.getComponent<cro::Model>().setMaterial(0, material);
    }

    applySkyboxPreview();
}

void CourseState::applySkyboxPreview()
{
    float waterScale = 0.f;

    if (m_editorSettings.previewNightMode)
    {
        m_skyScene.setStarsAmount(m_skyboxNight.stars);
        m_skyScene.setSkyboxColours(SkyBottom * SkyNight, m_skyboxNight.bottom, m_skyboxNight.top);

        m_skyboxDay.root.getComponent<cro::Transform>().setScale(glm::vec3(0.f));
        m_skyboxNight.root.getComponent<cro::Transform>().setScale(glm::vec3(1.f));

        m_skyScene.getSunlight().getComponent<cro::Sunlight>().setColour(SkyNight);
        m_gameScene.getSunlight().getComponent<cro::Sunlight>().setColour(SkyNight);

        if (m_skyboxNight.showWater)
        {
            waterScale = 1.f;
        }

        m_lensFlare.getComponent<cro::Callback>().getUserData<LensFlareData>().position = m_skyboxNight.lensFlarePos;
        m_lensFlare.getComponent<cro::Callback>().getUserData<LensFlareData>().visible = m_skyboxNight.showLensFlare;
    }
    else
    {
        m_skyScene.setStarsAmount(m_skyboxDay.stars);
        m_skyScene.setSkyboxColours(SkyBottom, m_skyboxDay.bottom, m_skyboxDay.top);

        m_skyboxDay.root.getComponent<cro::Transform>().setScale(glm::vec3(1.f));
        m_skyboxNight.root.getComponent<cro::Transform>().setScale(glm::vec3(0.f));

        m_skyScene.getSunlight().getComponent<cro::Sunlight>().setColour(cro::Colour::White);
        m_gameScene.getSunlight().getComponent<cro::Sunlight>().setColour(cro::Colour::White);

        if (m_skyboxDay.showWater)
        {
            waterScale = 1.f;
        }

        m_lensFlare.getComponent<cro::Callback>().getUserData<LensFlareData>().position = m_skyboxDay.lensFlarePos;
        m_lensFlare.getComponent<cro::Callback>().getUserData<LensFlareData>().visible = m_skyboxDay.showLensFlare;
    }

    //not sure why we stashed this here, it's the same entity in both...
    m_waterEntity.getComponent<cro::Transform>().setScale(glm::vec3(waterScale));
}

void CourseState::loadShrubPreview()
{
    auto& shrubbery = m_shrubModels;
    for (auto e : shrubbery.billboardEnts)
    {
        if (e.isValid())
        {
            m_gameScene.destroyEntity(e);
        }
    }
    for (auto e : shrubbery.treeBillboardEnts)
    {
        if (e.isValid())
        {
            m_gameScene.destroyEntity(e);
        }
    }
    for (auto e : shrubbery.treesetEnts)
    {
        if (e.isValid())
        {
            m_gameScene.destroyEntity(e);
        }
    }


    if (m_shrubFiles.empty())
    {
        return;
    }

    //parse shrub file and look for valid paths
    cro::ConfigFile shrubFile;
    if (shrubFile.loadFromFile(m_shrubFiles[m_shrubIndex]))
    {
        std::string billboardModel;
        std::string billboardSprite;
        std::vector<std::filesystem::path> treesetPaths;

        auto grassColour = DefaultGrassColour;
        auto grassTint = DefaultGrassTint;

        const auto& props = shrubFile.getProperties();
        for (const auto& p : props)
        {
            const auto& name = p.getName();
            if (name == "model")
            {
                billboardModel = p.getValue<std::string>();
            }
            else if (name == "sprite")
            {
                billboardSprite = p.getValue<std::string>();
            }
            else if (name == "treeset")
            {
                if (treesetPaths.size() < MaxTreesets)
                {
                    treesetPaths.push_back(p.getValue<std::filesystem::path>());
                }
            }
            else if (name == "grass")
            {
                grassColour = p.getValue<cro::Colour>();
            }
            else if (name == "grass_tint")
            {
                grassTint = p.getValue<cro::Colour>();
            }
        }

        setTerrainColour(grassColour, grassTint);

        //TODO do we want to bail if some info is missing? or just load what we can?
        auto setBillboards = [&](const std::string& modelPath, const std::string& spritePath, std::size_t outIndex)
            {
                cro::SpriteSheet spriteSheet;
                if (spriteSheet.loadFromFile(spritePath, m_resources.textures))
                {
                    std::array<cro::Billboard, BillboardID::Count> billboardTemplates = {};
                    billboardTemplates[BillboardID::Grass01] = spriteToBillboard(spriteSheet.getSprite("grass01"));
                    billboardTemplates[BillboardID::Grass02] = spriteToBillboard(spriteSheet.getSprite("grass02"));
                    billboardTemplates[BillboardID::Flowers01] = spriteToBillboard(spriteSheet.getSprite("flowers01"));
                    billboardTemplates[BillboardID::Flowers02] = spriteToBillboard(spriteSheet.getSprite("flowers02"));
                    billboardTemplates[BillboardID::Flowers03] = spriteToBillboard(spriteSheet.getSprite("flowers03"));
                    billboardTemplates[BillboardID::Bush01] = spriteToBillboard(spriteSheet.getSprite("hedge01"));
                    billboardTemplates[BillboardID::Bush02] = spriteToBillboard(spriteSheet.getSprite("hedge02"));

                    billboardTemplates[BillboardID::Tree01] = spriteToBillboard(spriteSheet.getSprite("tree01"));
                    billboardTemplates[BillboardID::Tree02] = spriteToBillboard(spriteSheet.getSprite("tree02"));
                    billboardTemplates[BillboardID::Tree03] = spriteToBillboard(spriteSheet.getSprite("tree03"));
                    billboardTemplates[BillboardID::Tree04] = spriteToBillboard(spriteSheet.getSprite("tree04"));

                    cro::ModelDefinition md(m_resources);
                    if (md.loadFromFile(modelPath, false, false, true))
                    {
                        auto entity = m_gameScene.createEntity();
                        entity.addComponent<cro::Transform>();
                        md.createModel(entity);

                        auto billboardMat = m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::Billboard]);
                        applyMaterialData(md, billboardMat);
                        entity.getComponent<cro::Model>().setMaterial(0, billboardMat);

                        if (entity.hasComponent<cro::BillboardCollection>())
                        {
                            auto& collection = entity.getComponent<cro::BillboardCollection>();

                            for (auto pos : m_grassDistribution)
                            {
                                float scale = static_cast<float>(cro::Util::Random::value(8, 11)) / 10.f;

                                auto bb = billboardTemplates[cro::Util::Random::value(BillboardID::Grass01, BillboardID::Grass02)];
                                bb.position = pos;
                                bb.size *= scale;
                                collection.addBillboard(bb);
                            }

                            for (auto pos : m_flowerDistribution)
                            {
                                float scale = static_cast<float>(cro::Util::Random::value(8, 11)) / 10.f;

                                auto bb = billboardTemplates[cro::Util::Random::value(BillboardID::Flowers01, BillboardID::Bush02)];
                                bb.position = pos;
                                bb.size *= scale;
                                collection.addBillboard(bb);
                            }
                        }
                        shrubbery.billboardEnts[outIndex] = entity;


                        auto billboardShadowMat = m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::BillboardShadow]);
                        applyMaterialData(md, billboardShadowMat);
                        billboardShadowMat.doubleSided = true; //do this second because applyMaterial() overwrites it
                        entity.getComponent<cro::Model>().setShadowMaterial(0, billboardShadowMat);
                        if (!entity.hasComponent<cro::ShadowCaster>())
                        {
                            entity.addComponent<cro::ShadowCaster>();
                        }

                        //trees are separate as we might want treesets instead
                        md.loadFromFile(modelPath, false, false, true); //reload to create unique VBO
                        entity = m_gameScene.createEntity();
                        entity.addComponent<cro::Transform>();
                        md.createModel(entity);
                        entity.getComponent<cro::Model>().setMaterial(0, billboardMat);

                        entity.getComponent<cro::Model>().setShadowMaterial(0, billboardShadowMat);
                        if (!entity.hasComponent<cro::ShadowCaster>())
                        {
                            entity.addComponent<cro::ShadowCaster>();
                        }

                        if (entity.hasComponent<cro::BillboardCollection>())
                        {
                            auto& collection = entity.getComponent<cro::BillboardCollection>();

                            for (auto i = 0u; i < m_treeDistribution.size(); ++i)
                            {
                                auto pos = m_treeDistribution[i];
                                float scale = static_cast<float>(cro::Util::Random::value(12, 22)) / 10.f;

                                auto idx = BillboardID::Tree01 + (i % ((BillboardID::Tree04 + 1) - BillboardID::Tree01));
                                auto bb = billboardTemplates[idx];
                                bb.position = pos;
                                bb.size *= scale;
                                collection.addBillboard(bb);
                            }
                        }
                        shrubbery.treeBillboardEnts[outIndex] = entity;
                    }
                }
            };

        setBillboards(billboardModel, billboardSprite, 0);

        //check if a low quality version is available and load that, else duplicate the
        //current billboard ents into the low Q slot.
        auto billboardModelLow = billboardModel.substr(0, billboardModel.find_last_of('.')) + "_low.cmt";
        auto billboardSpriteLow = billboardSprite.substr(0, billboardSprite.find_last_of('.')) + "_low.spt";

        if (cro::FileSystem::fileExists(cro::FileSystem::getResourcePath() / billboardModelLow)
            && cro::FileSystem::fileExists(cro::FileSystem::getResourcePath() / billboardSpriteLow))
        {
            setBillboards(billboardModelLow, billboardSpriteLow, 1);
        }
        else
        {
            shrubbery.billboardEnts[1] = shrubbery.billboardEnts[0];
            shrubbery.treeBillboardEnts[1] = shrubbery.treeBillboardEnts[0];
        }

        //load tree sets
        std::vector<Treeset> treesets;
        std::vector<std::vector<glm::mat4>> transforms;
        for (const auto& ts : treesetPaths)
        {
            Treeset treeset;
            if (treeset.loadFromFile(ts))
            {
                transforms.emplace_back();
                treesets.push_back(treeset);
            }
        }

        cro::ModelDefinition md(m_resources);
        for (auto i = 0u; i < MaxTreesets; ++i)
        {
            if (i < treesets.size())
            {
                //load treeset
                if (md.loadFromFile(treesets[i].modelPath, true, false, true))
                {
                    shrubbery.treesetEnts[i] = m_gameScene.createEntity();
                    shrubbery.treesetEnts[i].addComponent<cro::Transform>();
                    md.createModel(shrubbery.treesetEnts[i]);

                    for (auto idx : treesets[i].branchIndices)
                    {
                        auto material = m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::Branch]);
                        applyMaterialData(md, material, idx);
                        shrubbery.treesetEnts[i].getComponent<cro::Model>().setMaterial(idx, material);

                        material = m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::BranchShadow]);
                        applyMaterialData(md, material, idx);
                        shrubbery.treesetEnts[i].getComponent<cro::Model>().setShadowMaterial(idx, material);
                    }

                    auto& meshData = shrubbery.treesetEnts[i].getComponent<cro::Model>().getMeshData();
                    for (auto idx : treesets[i].leafIndices)
                    {
                        auto material = m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::Leaf]);
                        meshData.indexData[idx].primitiveType = GL_POINTS;
                        material.setProperty("u_diffuseMap", m_resources.textures.get(treesets[i].texturePath));
                        material.setProperty("u_leafSize", treesets[i].leafSize);
                        material.setProperty("u_randAmount", treesets[i].randomness);
                        material.setProperty("u_colour", treesets[i].colour);
                        material.setProperty("u_rotation", treesets[i].colourRotation);
                        shrubbery.treesetEnts[i].getComponent<cro::Model>().setMaterial(idx, material);

                        material = m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::LeafShadow]);
                        material.setProperty("u_diffuseMap", m_resources.textures.get(treesets[i].texturePath));
                        material.setProperty("u_leafSize", treesets[i].leafSize);
                        shrubbery.treesetEnts[i].getComponent<cro::Model>().setShadowMaterial(idx, material);
                    }

                    transforms.emplace_back();
                }
            }
            else
            {
                //create billboard in place
                if (md.loadFromFile(billboardModel))
                {
                    shrubbery.treesetEnts[i] = m_gameScene.createEntity();
                    shrubbery.treesetEnts[i].addComponent<cro::Transform>();
                    md.createModel(shrubbery.treesetEnts[i]);

                    auto billboardMat = m_resources.materials.get(m_sharedMaterials.materialIDs[MaterialID::Billboard]);
                    applyMaterialData(md, billboardMat);
                    shrubbery.treesetEnts[i].getComponent<cro::Model>().setMaterial(0, billboardMat);
                }
            }
        }

        cro::SpriteSheet spriteSheet;
        spriteSheet.loadFromFile(billboardSprite, m_resources.textures, "", true);

        for (auto i = 0u; i < m_treeDistribution.size(); ++i)
        {
            auto idx = i % MaxTreesets;
            if (idx < treesets.size())
            {
                //add to instance positions
                auto tx = glm::translate(glm::mat4(1.f), m_treeDistribution[i]);

                float scale = static_cast<float>(cro::Util::Random::value(16, 20)) / 10.f;
                scale *= treesets[idx].scale;
                tx = glm::scale(tx, glm::vec3(scale));

                transforms[idx].push_back(tx);
            }
            else
            {
                const std::array<std::string, 4u> TreeNames =
                {
                    "tree01",
                    "tree02",
                    "tree03",
                    "tree04",
                };

                //add a billboard
                auto bb = spriteToBillboard(spriteSheet.getSprite(TreeNames[idx]));
                bb.size *= static_cast<float>(cro::Util::Random::value(12, 22)) / 10.f;
                bb.position = m_treeDistribution[i];

                if (shrubbery.treesetEnts[idx].hasComponent<cro::BillboardCollection>())
                {
                    shrubbery.treesetEnts[idx].getComponent<cro::BillboardCollection>().addBillboard(bb);
                }
            }
        }

        for (auto i = 0u; i < treesets.size(); ++i)
        {
            shrubbery.treesetEnts[i].getComponent<cro::Model>().setInstanceTransforms(transforms[i]);
        }
    }

    //show/hide appropriate ent based on tree quality setting
    applyShrubQuality();
}

void CourseState::applyShrubQuality()
{
    auto& shrubbery = m_shrubModels;

    switch (m_editorSettings.treeQuality)
    {
    default: break;
    case 0:
        if (shrubbery.billboardEnts[0].isValid())
        {
            shrubbery.billboardEnts[0].getComponent<cro::Model>().setHidden(true);
            shrubbery.billboardEnts[1].getComponent<cro::Model>().setHidden(false);
        }

        if (shrubbery.treeBillboardEnts[0].isValid())
        {
            shrubbery.treeBillboardEnts[0].getComponent<cro::Model>().setHidden(true);
            shrubbery.treeBillboardEnts[1].getComponent<cro::Model>().setHidden(false);
        }

        for (auto e : shrubbery.treesetEnts)
        {
            if (e.isValid())
            {
                e.getComponent<cro::Model>().setHidden(true);
            }
        }
        break;
    case 1:
        if (shrubbery.billboardEnts[0].isValid())
        {
            shrubbery.billboardEnts[0].getComponent<cro::Model>().setHidden(false);
            shrubbery.billboardEnts[1].getComponent<cro::Model>().setHidden(shrubbery.billboardEnts[1] != shrubbery.billboardEnts[0]);
        }

        if (shrubbery.treeBillboardEnts[0].isValid())
        {
            shrubbery.treeBillboardEnts[0].getComponent<cro::Model>().setHidden(false);
            shrubbery.treeBillboardEnts[1].getComponent<cro::Model>().setHidden(shrubbery.treeBillboardEnts[1] != shrubbery.treeBillboardEnts[0]);
        }

        for (auto e : shrubbery.treesetEnts)
        {
            if (e.isValid())
            {
                e.getComponent<cro::Model>().setHidden(true);
            }
        }
        break;
    case 2:
        if (shrubbery.billboardEnts[0].isValid())
        {
            shrubbery.billboardEnts[0].getComponent<cro::Model>().setHidden(false);
            shrubbery.billboardEnts[1].getComponent<cro::Model>().setHidden(shrubbery.billboardEnts[1] != shrubbery.billboardEnts[0]);
        }

        if (shrubbery.treeBillboardEnts[0].isValid())
        {
            //TODO how do we handle partial treesets (ie < 4) where we mix billboards and models?
            shrubbery.treeBillboardEnts[0].getComponent<cro::Model>().setHidden(!shrubbery.treesetEnts.empty());
            shrubbery.treeBillboardEnts[1].getComponent<cro::Model>().setHidden(true);
        }

        for (auto e : shrubbery.treesetEnts)
        {
            if (e.isValid())
            {
                e.getComponent<cro::Model>().setHidden(false);
            }
        }
        break;
    }
}