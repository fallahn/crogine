/*-----------------------------------------------------------------------

Matt Marchant 2021 - 2026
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

#include "TerrainBuilder.hpp"
#include "PoissonDisk.hpp"
#include "Terrain.hpp"
#include "GameConsts.hpp"
#include "MessageIDs.hpp"
#include "CommandIDs.hpp"
#include "VatFile.hpp"
#include "VatAnimationSystem.hpp"
#include "SharedStateData.hpp"
#include "../editor/GrassProcessing.hpp"

#include <crogine/ecs/Scene.hpp>
#include <crogine/ecs/components/Transform.hpp>
#include <crogine/ecs/components/Camera.hpp>
#include <crogine/ecs/components/Callback.hpp>
#include <crogine/ecs/components/Model.hpp>
#include <crogine/ecs/components/Skeleton.hpp>
#include <crogine/ecs/components/CommandTarget.hpp>
#include <crogine/ecs/components/ShadowCaster.hpp>

#include <crogine/graphics/ModelDefinition.hpp>
#include <crogine/graphics/SpriteSheet.hpp>
#include <crogine/graphics/DynamicMeshBuilder.hpp>
#include <crogine/graphics/ImageArray.hpp>

#include <crogine/gui/Gui.hpp>

#include <crogine/util/Random.hpp>
#include <crogine/util/Easings.hpp>
#include <crogine/util/Maths.hpp>
#include <crogine/detail/glm/gtx/norm.hpp>
#include <crogine/detail/glm/gtc/matrix_inverse.hpp>

#include "../ErrorCheck.hpp"

#include <chrono>

//this disables the grass position gen etc
//but not all the other glue logic.
//#define GEN_GRASS

using namespace cl;

namespace
{
#include "shaders/TerrainShader.inl"
#include "shaders/CelShader.inl"
#include "shaders/ShadowMapping.inl"

    constexpr glm::vec2 ChunkSize(static_cast<float>(MapSize.x) / ChunkVisSystem::ColCount, static_cast<float>(MapSize.y) / ChunkVisSystem::RowCount);

    //params for poisson disk samples
    static constexpr float GrassDensity = 1.4f;// 1.7f; //radius for PD sampler
    static constexpr float GrassDensityHigh = 0.9f;
    static constexpr float TreeDensity = 4.f;

    static constexpr std::array MinBounds = { 0.f, 0.f };
    static constexpr std::array MaxBounds = { static_cast<float>(MapSize.x), static_cast<float>(MapSize.y) };

    static constexpr std::uint32_t QuadsPerMetre = 1;

    static constexpr float MaxShrubOffset = MaxTerrainHeight + 18.f;
    static constexpr std::int32_t SlopeGridSize = 40;
    static constexpr std::int32_t HalfGridSize = SlopeGridSize / 2;
    
#ifdef PERF_TEST
    bool disableGridData = false;
    bool disableTreeData = false;
    bool disableTerrainData = false;
    bool disableCrowdData = false;
#endif
    //number of times the resolution of the map to increase normal map resolution by
    //MUST be even and should be 2,4 or 8 as 1 will cause a div0!
    //static constexpr std::int32_t NormalMapMultiplier = 8; 

    //constexpr glm::uvec2 getNormalMapSize()
    //{
    //    return { MapSize.x * NormalMapMultiplier, MapSize.y * NormalMapMultiplier };
    //}

    struct GrassUniform final
    {
        std::int32_t alpha = -1;
        std::uint32_t shader = 0;

        float target = 1.f;
        float current = 0.f;
    }grassUniform;

    //callback data
    struct SwapData final
    {
        static constexpr float TransitionTime = 2.f;
        float currentTime = 0.f;
        float start = -MaxShrubOffset;
        float destination = 0.f;
        cro::Entity otherEnt;
        cro::Entity instancedEnt; //entity containing instanced waterside geometry
        std::array<cro::Entity, 2u> billboardEnts = {};
        std::array<cro::Entity, 2u> billboardTreeEnts = {}; //low quality trees
        std::array<cro::Entity, 4u> shrubberyEnts; //instanced shrubbery/trees (if HQ)
        std::vector<cro::Entity>* crowdEnts = nullptr;
        cro::Entity umbrellaEnt;
    };

    //callback for swapping shrub ents
    struct ShrubTransition final
    {
        void operator()(cro::Entity e, float dt)
        {
            auto& swapData = e.getComponent<cro::Callback>().getUserData<SwapData>();
            auto pos = e.getComponent<cro::Transform>().getPosition();

            swapData.currentTime = std::min(SwapData::TransitionTime, swapData.currentTime + dt);

            const auto progress = cro::Util::Easing::easeInOutQuint(swapData.currentTime / SwapData::TransitionTime);
            const auto movement = (swapData.destination - swapData.start);
            pos.y = swapData.start + (movement * progress);
            pos.y = std::min(-TerrainLevel, std::max(-MaxShrubOffset, pos.y));

            e.getComponent<cro::Transform>().setPosition(pos);

            grassUniform.target = (cro::Util::Maths::sgn(movement)) + 1 / 2;
            if (grassUniform.target < grassUniform.current)
            {
                grassUniform.current = std::max(0.f, grassUniform.current - dt);
            }
            else
            {
                grassUniform.current = std::min(1.f, grassUniform.current + dt);
            }

            if (swapData.currentTime == SwapData::TransitionTime)
            {
                grassUniform.target = std::clamp(std::round(grassUniform.target), 0.f, 1.f);
                grassUniform.current = grassUniform.target;

                pos.y = swapData.destination;
                e.getComponent<cro::Transform>().setPosition(pos);
                e.getComponent<cro::Callback>().active = false;

                if (swapData.otherEnt.isValid())
                {
                    swapData.billboardEnts[0].getComponent<cro::Model>().setHidden(true);
                    swapData.billboardTreeEnts[0].getComponent<cro::Model>().setHidden(true);

                    swapData.otherEnt.getComponent<cro::Callback>().active = true;
                    swapData.billboardEnts[1].getComponent<cro::Model>().setHidden(false);
                    swapData.billboardTreeEnts[1].getComponent<cro::Model>().setHidden(false);
                    terrainEntity.getComponent<cro::Callback>().active = true; //starts terrain morph
                }

                if (swapData.instancedEnt.isValid())
                {
                    swapData.instancedEnt.getComponent<cro::Model>().setHidden(true);
                }

                for (auto ent : swapData.shrubberyEnts)
                {
                    if (ent.isValid())
                    {
                        ent.getComponent<cro::Model>().setHidden(true);
                    }
                }

                if (swapData.crowdEnts)
                {
                    const auto& ents = *swapData.crowdEnts;
                    for (auto e : ents)
                    {
                        if (e.isValid())
                        {
                            e.getComponent<cro::Model>().setHidden(true);
                        }
                    }
                }

                if (swapData.umbrellaEnt.isValid())
                {
                    swapData.umbrellaEnt.getComponent<cro::Model>().setHidden(true);
                }
            }
#ifdef GEN_GRASS
            glUseProgram(grassUniform.shader);
            glUniform1f(grassUniform.alpha, grassUniform.current);
#endif
        }

        cro::Entity terrainEntity;
    };

    std::vector<std::int32_t> billboardChunkIndices;
}

TerrainBuilder::TerrainBuilder(SharedStateData& sd, const std::vector<HoleData>& hd)
    : m_sharedData  (sd),
    m_holeData      (hd),
    m_currentHole   (0),
    m_swapIndex     (0),
    m_terrainBuffer ((MapSize.x * MapSize.y) / QuadsPerMetre),
    m_threadRunning (false),
    m_wantsUpdate   (false)
{
    m_slopeBuffer.reserve(SlopeGridSize * SlopeGridSize * 4);

#ifdef PERF_TEST
    registerWindow([]()
        {
            if (ImGui::Begin("Debug Perf"))
            {
                ImGui::Checkbox("Disable Grid Data", &disableGridData);
                ImGui::Checkbox("Disable Tree Data", &disableTreeData);
                ImGui::Checkbox("Disable Terrain Data", &disableTerrainData);
                ImGui::Checkbox("Disable Crowd Data", &disableCrowdData);
            }
            ImGui::End();
        });
#endif
#ifdef CRO_DEBUG_
    //registerWindow([&]() 
    //    {
    //        if (ImGui::Begin("Terrain"))
    //        {
    //            /*auto slopePos = slopeEntity.getComponent<cro::Transform>().getPosition();
    //            if (ImGui::SliderFloat("Slope", &slopePos.y, -10.f, 10.f))
    //            {
    //                slopeEntity.getComponent<cro::Transform>().setPosition(slopePos);
    //            }*/

    //            /*auto pos = m_terrainEntity.getComponent<cro::Transform>().getPosition();
    //            if (ImGui::SliderFloat("Height", &pos.y, -50.f, 10.f))
    //            {
    //                m_terrainEntity.getComponent<cro::Transform>().setPosition(pos);
    //            }*/

    //            /*auto visible = m_terrainEntity.getComponent<cro::Model>().isVisible();
    //            ImGui::Text("Visible: %s", visible ? "yes" : "no");

    //            if (ImGui::SliderFloat("Morph", &m_terrainProperties.morphTime, 0.f, 1.f))
    //            {
    //                glCheck(glUseProgram(m_terrainProperties.shaderID));
    //                glCheck(glUniform1f(m_terrainProperties.morphUniform, m_terrainProperties.morphTime));
    //            }*/
    //            //ImGui::Image(m_normalDebugTexture, { 640.f, 400.f }, { 0.f, 1.f }, { 1.f, 0.f });
    //            //ImGui::Image(m_normalMap.getTexture(), { 320.f, 200.f }, { 0.f, 1.f }, { 1.f, 0.f });
    //        }
    //        ImGui::End();        
    //    }, true);
#endif
}

TerrainBuilder::~TerrainBuilder()
{
    m_threadRunning = false;

    if (m_thread)
    {
        m_thread->join();
    }
}

//public
void TerrainBuilder::create(cro::ResourceCollection& resources, cro::Scene& scene, const ThemeSettings& theme)
{
    //create a mesh for the height map - this is actually one quad short
    //top and left - but hey you didn't notice until you read this did you? :)
    for (auto i = 0u; i < m_terrainBuffer.size(); ++i)
    {
        std::size_t x = i % (MapSize.x / QuadsPerMetre);
        std::size_t y = i / (MapSize.x / QuadsPerMetre);

        m_terrainBuffer[i].position = { static_cast<float>(x * QuadsPerMetre), 0.f, -static_cast<float>(y * QuadsPerMetre) };
        m_terrainBuffer[i].targetPosition = m_terrainBuffer[i].position;
        m_terrainBuffer[i].colour = theme.grassColour;
    }

    static constexpr auto xCount = static_cast<std::uint32_t>(MapSize.x / QuadsPerMetre);
    static constexpr auto yCount = static_cast<std::uint32_t>(MapSize.y / QuadsPerMetre);
    std::vector<std::uint32_t> indices;// (xCount * yCount * 6);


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


    //use a custom material for morphage
    std::string wobble;
    if (m_sharedData.vertexSnap)
    {
        wobble = "#define WOBBLE\n";
    }

    if (m_sharedData.shadowQuality == SharedStateData::ShadowQuality::Classic)
    {
        wobble += "#define CLASSIC_SHADOWS\n";
    }

    resources.shaders.loadFromString(ShaderID::Terrain, TerrainVertexShader, CelFragmentShader, "#define VERTEX_COLOURED\n#define RX_SHADOWS\n#define ADD_NOISE\n#define TERRAIN\n#define TERRAIN_CLIP\n" + wobble);
    const auto& shader = resources.shaders.get(ShaderID::Terrain);
    m_terrainProperties.morphUniform = shader.getUniformID("u_morphTime");
    m_terrainProperties.shaderID = shader.getGLHandle();
    auto materialID = resources.materials.add(shader);
    auto flags = cro::VertexProperty::Position | cro::VertexProperty::Colour | cro::VertexProperty::Normal |
        cro::VertexProperty::Tangent | cro::VertexProperty::Bitangent; //use tan/bitan slots to store target position/normal
    auto meshID = resources.meshes.loadMesh(cro::DynamicMeshBuilder(flags, 1, GL_TRIANGLE_STRIP));
    auto terrainMat = resources.materials.get(materialID);
    terrainMat.setProperty("u_noiseColour", theme.grassTint);
    terrainMat.addCustomSetting(GL_CLIP_DISTANCE1);

    //we still have to write to shadow map to receive shadows...
    resources.shaders.loadFromString(ShaderID::TerrainShadow, TerrainVertexShader, ShadowFragment, "#define SHADOW_MAPPING\n#define TERRAIN\n" + wobble);
    auto& shadowShader = resources.shaders.get(ShaderID::TerrainShadow);
    m_terrainProperties.morphUniformShadow = shadowShader.getUniformID("u_morphTime");
    m_terrainProperties.shaderIDShadow = shadowShader.getGLHandle();
    materialID = resources.materials.add(shadowShader);
    auto terrainShadowMat = resources.materials.get(materialID);
    terrainShadowMat.addCustomSetting(GL_CLIP_DISTANCE1);

    auto& terrainMeshData = resources.meshes.getMesh(meshID);
    terrainMeshData.attributes[cro::Mesh::Attribute::Colour].glNormalised = GL_TRUE;
    terrainMeshData.attributes[cro::Mesh::Attribute::Colour].glType = GL_UNSIGNED_BYTE;
    terrainMeshData.vertexSize = cro::MeshBuilder::getVertexSize(terrainMeshData.attributes);

    auto entity = scene.createEntity();
    entity.addComponent<cro::Transform>().setPosition({ 0.f, TerrainLevel, 0.f });
    entity.addComponent<cro::Callback>().function =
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
    };
    entity.addComponent<cro::Model>(terrainMeshData, terrainMat);
    entity.getComponent<cro::Model>().setShadowMaterial(0, terrainShadowMat);
    entity.getComponent<cro::Model>().setRenderFlags(~(RenderFlags::MiniMap | RenderFlags::MiniGreen));
    entity.addComponent<cro::ShadowCaster>();

    auto* meshData = &entity.getComponent<cro::Model>().getMeshData();
    meshData->vertexCount = static_cast<std::uint32_t>(m_terrainBuffer.size());
    meshData->boundingBox[0] = glm::vec3(0.f, -10.f, 0.f);
    meshData->boundingBox[1] = glm::vec3(MaxBounds[0], 10.f, -MaxBounds[1]);
    meshData->boundingSphere.centre = { MaxBounds[0] / 2.f, 0.f, -MaxBounds[1] / 2.f };
    meshData->boundingSphere.radius = glm::length(meshData->boundingSphere.centre);
    m_terrainProperties.vbo = meshData->vboAllocation.bufferID;
    //vert data is uploaded to vbo via update()

    //we'll do this first to allocate enough buffer space
    cro::DynamicMeshBuilder::setVertexData(*meshData, cro::DataArray(m_terrainBuffer.data(), m_terrainBuffer.size()));

    auto* submesh = &meshData->indexData[0];
    submesh->indexCount = static_cast<std::uint32_t>(indices.size());
    cro::DynamicMeshBuilder::setIndexData(*meshData, { cro::DataArray(indices.data(), indices.size()) });

    //parent the shrubbery so they always stay the same relative height
    m_terrainEntity = entity;


    //high density grass
    //const auto grassID = resources.materials.add(resources.shaders.get(ShaderID::Grass));

    //modified billboard shader - shader loading is done in GolfState::loadAssets()
    const auto billboardMatID = resources.materials.add(resources.shaders.get(ShaderID::Billboard));
    //hmm we wanted nearer culling for grass but it shares an entity with other shrubs
    //auto billboardGrassMatID = resources.materials.add(resources.shaders.get(ShaderID::BillboardGrass)); 
    const auto billboardShadowID = resources.materials.add(resources.shaders.get(ShaderID::BillboardShadow));

    //custom shader for instanced plants
    const auto reedMaterialID = resources.materials.add(resources.shaders.get(ShaderID::CelTexturedInstanced));
    const auto reedShadowID = resources.materials.add(resources.shaders.get(ShaderID::ShadowMapInstanced));


    //HQ tree materials
    const std::int32_t branchMaterialID = resources.materials.add(resources.shaders.get(ShaderID::TreesetBranch));
    const std::int32_t leafMaterialID = resources.materials.add(resources.shaders.get(ShaderID::TreesetLeaf));
    const std::int32_t treeShadowMaterialID = resources.materials.add(resources.shaders.get(ShaderID::TreesetShadow));
    const std::int32_t leafShadowMaterialID = resources.materials.add(resources.shaders.get(ShaderID::TreesetLeafShadow));

    //and VATs shader for crowd
    const auto crowdMaterialID = resources.materials.add(resources.shaders.get(ShaderID::Crowd));
    const auto shadowMaterialID = resources.materials.add(resources.shaders.get(ShaderID::CrowdShadow));

    const auto crowdArrayMaterialID = resources.materials.add(resources.shaders.get(ShaderID::CrowdArray));
    const auto shadowArrayMaterialID = resources.materials.add(resources.shaders.get(ShaderID::CrowdShadowArray));

    //create billboard/instanced entities
    cro::ModelDefinition billboardDef(resources);
    cro::ModelDefinition shrubDef(resources);
    cro::ModelDefinition crowdDef(resources);
    cro::ModelDefinition umbrellaDef(resources);
    std::int32_t i = 0;

    //TODO scan the directory for definition files?
    const std::array<std::filesystem::path, 4u> spectatorPaths =
    {
        "assets/golf/crowd/spectator01.vat",
        "assets/golf/crowd/spectator02.vat",
        "assets/golf/crowd/spectator03.vat",
        "assets/golf/crowd/spectator04.vat"
    };

    auto& noiseTex = resources.textures.get("assets/golf/images/wind.png");
    noiseTex.setRepeated(true);
    noiseTex.setSmooth(true);

#ifdef GEN_GRASS
    if (!Social::isSteamdeck())
    {
        resources.materials.get(grassID).setProperty("u_noiseTexture", noiseTex);
        resources.materials.get(grassID).addCustomSetting(GL_CLIP_DISTANCE1);
        createGrassChunks(resources, scene, resources.materials.get(grassID));
    }
#endif

    auto b = 0;
    for (auto& entity : m_propRootEntities)
    {
        entity = scene.createEntity();
        entity.addComponent<cro::Transform>().setPosition({ 0.f, -MaxShrubOffset, 0.f });        
        
        auto transition = ShrubTransition();
        transition.terrainEntity = m_terrainEntity;
        entity.addComponent<cro::Callback>().function = transition;
        m_terrainEntity.getComponent<cro::Transform>().addChild(entity.getComponent<cro::Transform>());


        //create a billboard entity for each chunk in the TerrainChunker
        //reload the the model def each time to ensure unique VBOs
        const auto createBillboardEnt = [&]()
            {
                if (billboardDef.loadFromFile(theme.billboardModel))
                {
                    auto e = scene.createEntity();
                    e.addComponent<cro::Transform>();
                    entity.getComponent<cro::Transform>().addChild(e.getComponent<cro::Transform>());

                    billboardDef.createModel(e);
                    //if the model def failed to load for some reason this will be
                    //missing, so we'll add it here just to stop the thread exploding
                    //if it can't find the component
                    if (!e.hasComponent<cro::BillboardCollection>())
                    {
                        e.addComponent<cro::BillboardCollection>();
                    }

                    if (e.hasComponent<cro::Model>())
                    {
                        e.getComponent<cro::Model>().setHidden(true);
                        e.getComponent<cro::Model>().getMeshData().boundingBox = { glm::vec3(0.f), glm::vec3(MapSize.x, 20.f, -static_cast<float>(MapSize.y)) };
                        e.getComponent<cro::Model>().setRenderFlags(~(RenderFlags::MiniMap | RenderFlags::MiniGreen));

                        auto material = resources.materials.get(billboardMatID);
                        material.addCustomSetting(GL_CLIP_DISTANCE1);
                        applyMaterialData(billboardDef, material);
                        material.setProperty("u_noiseTexture", noiseTex);
                        e.getComponent<cro::Model>().setMaterial(0, material);

                        material = resources.materials.get(billboardShadowID);
                        applyMaterialData(billboardDef, material);
                        material.setProperty("u_noiseTexture", noiseTex);
                        material.doubleSided = true; //do this second because applyMaterial() overwrites it
                        e.getComponent<cro::Model>().setShadowMaterial(0, material);
                    }
                    return e;
                }
                return cro::Entity();
            };

        //this contains the regular billboards (always visible)
        auto bbe = createBillboardEnt();
        if (bbe.hasComponent<cro::Model>())
        {
            m_billboardEntities[b] = bbe;
        }
        //these have billboarded trees used for flight cam and when
        //tree quality is set to low.
        bbe = createBillboardEnt();
        if (bbe.hasComponent<cro::Model>())
        {
            bbe.getComponent<cro::Model>().setRenderFlags(RenderFlags::FlightCam);
            bbe.getComponent<cro::Model>().setMaterialProperty(0, "u_alpha", 0.f);
            bbe.addComponent<cro::Callback>().active = true;
            bbe.getComponent<cro::Callback>().function =
                [entity](cro::Entity e, float)
                {
                    if (entity.getComponent<cro::Callback>().active)
                    {
                        const auto pos = entity.getComponent<cro::Transform>().getPosition();
                        float alpha = 1.f - std::clamp(pos.y / -MaxShrubOffset, 0.f, 1.f);
                        e.getComponent<cro::Model>().setMaterialProperty(0, "u_alpha", alpha);
                    }
                };
            m_billboardTreeEntities[b] = bbe;
        }
        b++;

        //create a child entity for instanced geometry
        std::string instancePath = theme.instancePath.empty() ? "assets/golf/models/reeds_large.cmt" : theme.instancePath;
        //these are the plants etc that appear near the water
        if (shrubDef.loadFromFile(instancePath, true))
        {
            auto material = resources.materials.get(reedMaterialID);
            material.setProperty("u_noiseTexture", noiseTex);
            material.addCustomSetting(GL_CLIP_DISTANCE1);

            auto shadowMat = resources.materials.get(reedShadowID);
            shadowMat.setProperty("u_noiseTexture", noiseTex);

            auto childEnt = scene.createEntity();
            childEnt.addComponent<cro::Transform>();
            shrubDef.createModel(childEnt);

            for (auto j = 0u; j < shrubDef.getMaterialCount(); ++j)
            {
                applyMaterialData(shrubDef, material, j);
                childEnt.getComponent<cro::Model>().setMaterial(j, material);

                applyMaterialData(shrubDef, shadowMat, j);
                childEnt.getComponent<cro::Model>().setShadowMaterial(j, shadowMat);
            }
            childEnt.getComponent<cro::Model>().setHidden(true);
            childEnt.getComponent<cro::Model>().setRenderFlags(~(RenderFlags::MiniMap | RenderFlags::MiniGreen));
            entity.getComponent<cro::Transform>().addChild(childEnt.getComponent<cro::Transform>());
            m_instancedEntities[i] = childEnt;
        }

        //instanced trees/shrubs
        for (auto j = 0u; j < std::min(ThemeSettings::MaxTreeSets, theme.treesets.size()); ++j)
        {
            if (shrubDef.loadFromFile(theme.treesets[j].modelPath, true))
            {
                auto childEnt = scene.createEntity();
                childEnt.addComponent<cro::Transform>();// .setScale(glm::vec3(theme.treesets[j].scale));
                shrubDef.createModel(childEnt);

                for (auto idx : theme.treesets[j].branchIndices)
                {
                    auto material = resources.materials.get(branchMaterialID);
                    applyMaterialData(shrubDef, material, idx);
                    material.setProperty("u_noiseTexture", noiseTex);
                    material.setProperty("u_alpha", 0.f);
                    material.addCustomSetting(GL_CLIP_DISTANCE1);
                    childEnt.getComponent<cro::Model>().setMaterial(idx, material);

                    material = resources.materials.get(treeShadowMaterialID);
                    material.setProperty("u_noiseTexture", noiseTex);
                    applyMaterialData(shrubDef, material, idx);
                    childEnt.getComponent<cro::Model>().setShadowMaterial(idx, material);
                }

                auto& meshData = childEnt.getComponent<cro::Model>().getMeshData();
                for (auto idx : theme.treesets[j].leafIndices)
                {
                    auto material = resources.materials.get(leafMaterialID);
                    meshData.indexData[idx].primitiveType = GL_POINTS;
                    material.setProperty("u_diffuseMap", resources.textures.get(theme.treesets[j].texturePath));
                    material.setProperty("u_leafSize", theme.treesets[j].leafSize);
                    material.setProperty("u_randAmount", theme.treesets[j].randomness);
                    material.setProperty("u_colour", theme.treesets[j].colour);
                    material.setProperty("u_rotation", theme.treesets[j].colourRotation);
                    material.setProperty("u_noiseTexture", noiseTex);
                    material.setProperty("u_alpha", 0.f);
                    material.addCustomSetting(GL_CLIP_DISTANCE1);
                    childEnt.getComponent<cro::Model>().setMaterial(idx, material);

                    material = resources.materials.get(leafShadowMaterialID);
                    if (m_sharedData.shadowQuality)
                    {
                        material.setProperty("u_diffuseMap", resources.textures.get(theme.treesets[j].texturePath));
                        material.setProperty("u_noiseTexture", noiseTex);
                    }
                    material.setProperty("u_leafSize", theme.treesets[j].leafSize);
                    childEnt.getComponent<cro::Model>().setShadowMaterial(idx, material);
                }

                childEnt.getComponent<cro::Model>().setHidden(true);
                childEnt.getComponent<cro::Model>().setRenderFlags(~(RenderFlags::MiniMap | RenderFlags::MiniGreen | RenderFlags::FlightCam));
                //updates transparency during transition - ideally this should be a UBO
                childEnt.addComponent<cro::Callback>().active = true;
                childEnt.getComponent<cro::Callback>().function =
                    [entity](cro::Entity e, float)
                    {
                        if (entity.getComponent<cro::Callback>().active)
                        {
                            const auto pos = entity.getComponent<cro::Transform>().getPosition();
                            float alpha = 1.f - std::clamp(pos.y / -MaxShrubOffset, 0.f, 1.f);
                            
                            auto& model = e.getComponent<cro::Model>();
                            for (auto i = 0u; i < model.getMeshData().submeshCount; ++i)
                            {
                                model.setMaterialProperty(i, "u_alpha", alpha);
                            }
                        }
                    };
                
                entity.getComponent<cro::Transform>().addChild(childEnt.getComponent<cro::Transform>());
                m_instancedShrubs[i][j] = childEnt;
            }
        }

        //create entities to render instanced crowd models
        for (const auto& p : spectatorPaths)
        {
            VatFile vatFile;
            if (vatFile.loadFromFile(p) &&
                crowdDef.loadFromFile(vatFile.getModelPath(), true))
            {
                auto childEnt = scene.createEntity();
                childEnt.addComponent<cro::Transform>().setPosition({ MapSize.x / 2.f, /*-TerrainLevel*/0.f, -static_cast<float>(MapSize.y) / 2.f });
                crowdDef.createModel(childEnt);

                //setup material
                std::unique_ptr<cro::ArrayTexture<float, 4u, cro::TexturePrecision::Low>> tex =
                    std::make_unique<cro::ArrayTexture<float, 4u, cro::TexturePrecision::Low>>();
                if (!m_sharedData.vertexSnap && vatFile.fillArrayTexture(*tex))
                {
                    auto material = resources.materials.get(crowdArrayMaterialID);
                    applyMaterialData(crowdDef, material);

                    material.setProperty("u_arrayMap", *tex);
                    material.addCustomSetting(GL_CLIP_DISTANCE1);

                    auto shadowMaterial = resources.materials.get(shadowArrayMaterialID);
                    shadowMaterial.setProperty("u_arrayMap", *tex);

                    childEnt.getComponent<cro::Model>().setMaterial(0, material);
                    childEnt.getComponent<cro::Model>().setShadowMaterial(0, shadowMaterial);
                    
                    m_arrayTextures.push_back(std::move(tex));
                }
                else
                {
                    auto material = resources.materials.get(crowdMaterialID);
                    applyMaterialData(crowdDef, material);

                    material.setProperty("u_vatsPosition", resources.textures.get(vatFile.getPositionPath()));
                    material.setProperty("u_vatsNormal", resources.textures.get(vatFile.getNormalPath()));
                    material.addCustomSetting(GL_CLIP_DISTANCE1);

                    auto shadowMaterial = resources.materials.get(shadowMaterialID);
                    shadowMaterial.setProperty("u_vatsPosition", resources.textures.get(vatFile.getPositionPath()));

                    childEnt.getComponent<cro::Model>().setMaterial(0, material);
                    childEnt.getComponent<cro::Model>().setShadowMaterial(0, shadowMaterial);
                }


                childEnt.getComponent<cro::Model>().setHidden(true);
                childEnt.getComponent<cro::Model>().setRenderFlags(~RenderFlags::MiniMap);
                childEnt.addComponent<VatAnimation>().setVatData(vatFile);
                childEnt.addComponent<cro::CommandTarget>().ID = CommandID::Crowd;
                entity.getComponent<cro::Transform>().addChild(childEnt.getComponent<cro::Transform>());

                m_crowdEntities[i].push_back(childEnt);
            }
            else
            {
                LogE << "Failed loading VAT file " << p << std::endl;
            }
        }


        //if rain or showers, load some umbrellas
        if (m_sharedData.weatherType == WeatherType::Rain
            || m_sharedData.weatherType == WeatherType::Showers)
        {
            if (!umbrellaDef.isLoaded())
            {
                umbrellaDef.loadFromFile("assets/golf/models/spectators/umbrella.cmt", true);
            }

            if (umbrellaDef.isLoaded())
            {
                //we're basing the postions from crowd models,
                //so we need to apply the same offset
                auto childEnt = scene.createEntity();
                childEnt.addComponent<cro::Transform>().setPosition({ MapSize.x / 2.f, 0.f, -static_cast<float>(MapSize.y) / 2.f });
                umbrellaDef.createModel(childEnt);
            
                childEnt.getComponent<cro::Model>().getMaterialData(cro::Mesh::IndexData::Final, 0).addCustomSetting(GL_CLIP_DISTANCE1);
                childEnt.getComponent<cro::Model>().setHidden(true);
                childEnt.getComponent<cro::Model>().setRenderFlags(~(RenderFlags::MiniMap | RenderFlags::MiniGreen));

                m_umbrellaEntities[i] = childEnt;
                entity.getComponent<cro::Transform>().addChild(childEnt.getComponent<cro::Transform>());
            }
        }

        i++;
    }




    //load the billboard rects from a sprite sheet and convert to templates
    cro::SpriteSheet spriteSheet;
    spriteSheet.loadFromFile(theme.billboardSprites, resources.textures);
    m_billboardTemplates[BillboardID::Grass01] = spriteToBillboard(spriteSheet.getSprite("grass01"));
    m_billboardTemplates[BillboardID::Grass02] = spriteToBillboard(spriteSheet.getSprite("grass02"));
    m_billboardTemplates[BillboardID::Flowers01] = spriteToBillboard(spriteSheet.getSprite("flowers01"));
    m_billboardTemplates[BillboardID::Flowers02] = spriteToBillboard(spriteSheet.getSprite("flowers02"));
    m_billboardTemplates[BillboardID::Flowers03] = spriteToBillboard(spriteSheet.getSprite("flowers03"));
    m_billboardTemplates[BillboardID::Bush01] = spriteToBillboard(spriteSheet.getSprite("hedge01"));
    m_billboardTemplates[BillboardID::Bush02] = spriteToBillboard(spriteSheet.getSprite("hedge02"));

    m_billboardTemplates[BillboardID::Tree01] = spriteToBillboard(spriteSheet.getSprite("tree01"));
    m_billboardTemplates[BillboardID::Tree02] = spriteToBillboard(spriteSheet.getSprite("tree02"));
    m_billboardTemplates[BillboardID::Tree03] = spriteToBillboard(spriteSheet.getSprite("tree03"));
    m_billboardTemplates[BillboardID::Tree04] = spriteToBillboard(spriteSheet.getSprite("tree04"));

    applyTreeQuality({}); //TODO if this works make the camera list available here

    //create a mesh to display the slope data
    flags = cro::VertexProperty::Position | cro::VertexProperty::Colour | cro::VertexProperty::Normal | cro::VertexProperty::UV0;
    meshID = resources.meshes.loadMesh(cro::DynamicMeshBuilder(flags, 1, GL_LINES, GL_UNSIGNED_SHORT));
    resources.shaders.loadFromString(ShaderID::Slope, SlopeVertexShader, SlopeFragmentShader);
    auto& slopeShader = resources.shaders.get(ShaderID::Slope);
    m_slopeProperties.positionUniform = slopeShader.getUniformID("u_centrePosition");
    m_slopeProperties.radiusUniform = slopeShader.getUniformID("u_radius");
    m_slopeProperties.alphaUniform = slopeShader.getUniformID("u_alpha");
    m_slopeProperties.shader = slopeShader.getGLHandle();
    materialID = resources.materials.add(slopeShader);
    resources.materials.get(materialID).blendMode = cro::Material::BlendMode::Alpha;
    //resources.materials.get(materialID).enableDepthTest = false;


    //auto vid = slopeShader.getUniformID("u_value");
    //registerWindow([&,vid]()
    //    {
    //        if (ImGui::Begin("Grid"))
    //        {
    //            static float v = 1.f;
    //            if (ImGui::SliderFloat("V", &v, 0.1f, 6.f))
    //            {
    //                glUseProgram(m_slopeProperties.shader);
    //                glUniform1f(vid, v);
    //            }
    //        }
    //        ImGui::End();
    //    });

    //cusomise the vertex properties
    auto& slopeMeshData = resources.meshes.getMesh(meshID);
    slopeMeshData.attributes[cro::Mesh::Attribute::Colour].glNormalised = GL_TRUE;
    slopeMeshData.attributes[cro::Mesh::Attribute::Colour].glType = GL_UNSIGNED_BYTE;
    slopeMeshData.attributes[cro::Mesh::Attribute::UV0].glType = GL_HALF_FLOAT;

    slopeMeshData.vertexSize = cro::MeshBuilder::getVertexSize(slopeMeshData.attributes);

    entity = scene.createEntity();
    entity.addComponent<cro::Transform>();
    entity.addComponent<cro::CommandTarget>().ID = CommandID::SlopeIndicator;
    entity.addComponent<cro::Model>(slopeMeshData, resources.materials.get(materialID));
    entity.getComponent<cro::Model>().setRenderFlags(~(RenderFlags::MiniMap | RenderFlags::MiniGreen | RenderFlags::FlightCam | RenderFlags::Reflection));
    entity.getComponent<cro::Model>().setHidden(true);
    entity.addComponent<cro::Callback>().setUserData<std::pair<float, std::int32_t>>(0.f, 0);
    entity.getComponent<cro::Callback>().function =
        [&](cro::Entity e, float dt)
    {
        auto& [alpha, direction] = e.getComponent<cro::Callback>().getUserData<std::pair<float, std::int32_t>>();
        if (direction == 0)
        {
            //fade in
            alpha = std::min(m_sharedData.gridTransparency, alpha + dt);
            if (alpha == m_sharedData.gridTransparency)
            {
                e.getComponent<cro::Callback>().active = false;
            }
        }
        else
        {
            alpha = std::max(0.f, alpha - dt);
            if (alpha == 0)
            {
                e.getComponent<cro::Callback>().active = false;
                e.getComponent<cro::Model>().setHidden(true);
            }
        }
        glCheck(glUseProgram(m_slopeProperties.shader));
        glCheck(glUniform1f(m_slopeProperties.alphaUniform, alpha));
        m_slopeProperties.currentAlpha = m_sharedData.gridTransparency == 0 ? 0.f : alpha / m_sharedData.gridTransparency;
    };

    m_slopeProperties.meshData = &entity.getComponent<cro::Model>().getMeshData();
    m_slopeProperties.meshData->boundingBox[0] = glm::vec3(-HalfGridSize, -1.f, HalfGridSize);
    m_slopeProperties.meshData->boundingBox[1] = glm::vec3(HalfGridSize, 1.f, -HalfGridSize);
    m_slopeProperties.meshData->boundingSphere.centre = { HalfGridSize, 0.f, -HalfGridSize };
    m_slopeProperties.meshData->boundingSphere.radius = glm::length(m_slopeProperties.meshData->boundingSphere.centre);
    m_slopeProperties.entity = entity;

    if (m_currentHole < m_holeData.size())
    {
        updateCollisionMesh();
    }

    //launch the thread - wants update is initially true
    //so we should create the first layout right away
    m_wantsUpdate = m_holeData.size() > m_currentHole;
    m_threadRunning = true;
    m_thread = std::make_unique<std::thread>(&TerrainBuilder::threadFunc, this);
}

void TerrainBuilder::applyHoleIndex(std::size_t idx)
{
    while (m_wantsUpdate) {};
    if (idx < m_holeData.size()
        && idx > m_currentHole)
    {
        m_currentHole = idx;
        updateCollisionMesh(true);
        m_wantsUpdate = true;
    }
}

void TerrainBuilder::update(std::size_t holeIndex, bool forceAnim)
{
    //wait for thread to finish (usually only the first time)
    //this *shouldn't* ever block unless something goes wrong
    //in which case we need to implement a get-out clause
    while (m_wantsUpdate) { /*LogW << "waiting on terrain thread!" << std::endl;*/ }

    if (holeIndex == m_currentHole)
    {
        bool doAnim = holeIndex == 0 || (m_holeData[holeIndex - 1].modelPath != m_holeData[holeIndex].modelPath) || forceAnim;

        if (doAnim)
        {
            auto first = (m_swapIndex + 1) % 2;
            auto second = m_swapIndex % 2;
            m_swapIndex++;

            if (m_propRootEntities[first].isValid()
                && m_propRootEntities[second].isValid())
            {
                //update the billboard data
                SwapData swapData;
                swapData.start = m_propRootEntities[first].getComponent<cro::Transform>().getPosition().y;
                swapData.destination = -TerrainLevel;
                swapData.currentTime = 0.f;

#ifdef PERF_TEST
                if (!disableTreeData)
#endif
                {
                    m_billboardEntities[first].getComponent<cro::BillboardCollection>().setBillboards(m_billboardBuffer);
                    m_billboardTreeEntities[first].getComponent<cro::BillboardCollection>().setBillboards(m_billboardTreeBuffer);
                }
                m_propRootEntities[first].getComponent<cro::Callback>().setUserData<SwapData>(swapData);

                swapData.start = m_propRootEntities[second].getComponent<cro::Transform>().getPosition().y;
                swapData.destination = -MaxShrubOffset;
                swapData.otherEnt = m_propRootEntities[first];
                swapData.instancedEnt = m_instancedEntities[second];
                swapData.shrubberyEnts = m_instancedShrubs[second];
                swapData.crowdEnts = &m_crowdEntities[second];
                swapData.umbrellaEnt = m_umbrellaEntities[second];
                swapData.billboardEnts[0] = m_billboardEntities[second];
                swapData.billboardEnts[1] = m_billboardEntities[first];
                swapData.billboardTreeEnts[0] = m_billboardTreeEntities[second];
                swapData.billboardTreeEnts[1] = m_billboardTreeEntities[first];
                swapData.currentTime = 0.f;
                m_propRootEntities[second].getComponent<cro::Callback>().setUserData<SwapData>(swapData);
                m_propRootEntities[second].getComponent<cro::Callback>().active = true;

                //update any instanced geom
                if (/*!disableTreeData &&*/
                    !m_instanceTransforms.empty()
                    && m_instancedEntities[first].isValid())
                {
                    m_instancedEntities[first].getComponent<cro::Model>().setHidden(false);
                    m_instancedEntities[first].getComponent<cro::Model>().setInstanceTransforms(m_instanceTransforms);
                    m_instanceTransforms.clear();
                }

                for (auto i = 0u; i < MaxShrubInstances; ++i)
                {
                    if (/*!disableTreeData &&*/
                        !m_shrubTransforms[i].empty()
                        && m_instancedShrubs[first][i].isValid())
                    {
                        m_instancedShrubs[first][i].getComponent<cro::Model>().setHidden(false);
                        m_instancedShrubs[first][i].getComponent<cro::Model>().setInstanceTransforms(m_shrubTransforms[i]);
                    }
                    m_shrubTransforms[i].clear();
                }

                //crowd instances
                //TODO can we move some of this to the thread func (can't set transforms in it though)
#ifdef PERF_TEST
                if (!disableCrowdData)
#endif
                {
                    const auto density = m_holeData[m_currentHole].puttFromTee ? std::min(m_sharedData.crowdDensity, 1) : m_sharedData.crowdDensity;
                    std::vector<std::vector<glm::mat4>> positions(m_crowdEntities[first].size());
                    for (auto i = 0u; i < m_holeData[m_currentHole].crowdPositions[density].size(); ++i)
                    {
                        positions[i % positions.size()].push_back(m_holeData[m_currentHole].crowdPositions[density][i]);
                    }

                    for (auto i = 0u; i < m_crowdEntities[first].size(); ++i)
                    {
                        if (m_crowdEntities[first][i].isValid()
                            && !positions[i].empty())
                        {
                            m_crowdEntities[first][i].getComponent<cro::Model>().setInstanceTransforms(positions[i]);
                            m_crowdEntities[first][i].getComponent<cro::Model>().setHidden(false);
                        }
                    }

                    if (m_umbrellaEntities[first].isValid()
                        && !positions[0].empty())
                    {
                        m_umbrellaEntities[first].getComponent<cro::Model>().setInstanceTransforms(positions[0]);
                        m_umbrellaEntities[first].getComponent<cro::Model>().setHidden(false);
                    }
                }
            }

            //upload terrain data
#ifdef PERF_TEST
            if (!disableTerrainData)
#endif
            {
                glCheck(glBindBuffer(GL_ARRAY_BUFFER, m_terrainProperties.vbo));
                glCheck(glBufferData(GL_ARRAY_BUFFER, sizeof(TerrainVertex) * m_terrainBuffer.size(), m_terrainBuffer.data(), GL_STATIC_DRAW));
                glCheck(glBindBuffer(GL_ARRAY_BUFFER, 0));
            }

            m_terrainProperties.morphTime = 0.f;
            glCheck(glUseProgram(m_terrainProperties.shaderID));
            glCheck(glUniform1f(m_terrainProperties.morphUniform, m_terrainProperties.morphTime));
            glCheck(glUseProgram(m_terrainProperties.shaderIDShadow));
            glCheck(glUniform1f(m_terrainProperties.morphUniformShadow, m_terrainProperties.morphTime));
            //terrain callback is set active when shrubbery callback switches
        }
        
#ifdef PERF_TEST
        if (!disableGridData)
#endif
        {
            //upload the slope buffer data - this might be different even if the hole model is the same
            cro::DynamicMeshBuilder::setVertexData(*m_slopeProperties.meshData, cro::DataArray(m_slopeBuffer.data(), m_slopeBuffer.size()));


            auto* submesh = &m_slopeProperties.meshData->indexData[0];
            submesh->indexCount = static_cast<std::uint32_t>(m_slopeIndices.size());
            cro::DynamicMeshBuilder::setIndexData(*m_slopeProperties.meshData, { cro::DataArray(m_slopeIndices.data(), m_slopeIndices.size()) });

            m_slopeProperties.entity.getComponent<cro::Transform>().setPosition(m_holeData[m_currentHole].pin);
        }


#ifdef GEN_GRASS
        //if we have any transforms update the chunks
        if (!Social::isSteamdeck()
            /*&& m_sharedData.grassDensity == 1*/) //hmm, we always have to do this in case the user changes the setting mid-round
        {
            for (auto i = 0u; i < m_grassTransforms.size(); ++i)
            {
                if (!m_grassTransforms[i].empty())
                {
                    m_grassChunks[i].getComponent<cro::Model>().setInstanceTransforms(m_grassTransforms[i]);
                    m_grassChunks[i].getComponent<cro::Model>().setRenderFlags(RenderFlags::Main);
                    m_grassTransforms[i].clear();
                }
                else
                {
                    m_grassChunks[i].getComponent<cro::Model>().setRenderFlags(0);
                }
            }
        }
#endif

        //signal to the thread we want to update the buffers
        //ready for next time - this will also recreate the grass transforms
        m_currentHole++;
        if (m_currentHole < m_holeData.size())
        {
            updateCollisionMesh();
            m_wantsUpdate = true;
        }
    }
}

void TerrainBuilder::setSlopePosition(glm::vec3 position)
{
    //why do this here when we could set it in update() when we set the entity position??
    glCheck(glUseProgram(m_slopeProperties.shader));
    glCheck(glUniform3f(m_slopeProperties.positionUniform, position.x, position.y, position.z));
    glCheck(glUseProgram(0));
}

float TerrainBuilder::getSlopeAlpha() const
{
    return m_slopeProperties.currentAlpha;
}

void TerrainBuilder::setSlopeVisible(bool v)
{
    m_slopeProperties.entity.getComponent<cro::Model>().setHidden(!v);
}

bool TerrainBuilder::getSlopeVisible() const
{
    return !m_slopeProperties.entity.getComponent<cro::Model>().isHidden();
}

void TerrainBuilder::applyTreeQuality(const std::vector<cro::Entity>&/* cameras*/)
{
    std::uint64_t hqFlags = 0;
    std::uint64_t bbFlags = RenderFlags::FlightCam | RenderFlags::Main | RenderFlags::Reflection;

    std::int32_t bbChunkSize = 0;
    std::function<void(cro::Entity, cro::Entity)> bbCallback;
    if (m_sharedData.treeQuality == SharedStateData::TreeQuality::High)
    {
        hqFlags = RenderFlags::Main;
        bbFlags = RenderFlags::FlightCam | RenderFlags::Reflection;
        //bbChunkSize = 54;

        //bbCallback = [](cro::Entity camera, cro::Entity parent)
        //    {
        //        const auto& mesh = parent.getComponent<cro::Model>().getMeshData();
        //        auto& bbc = parent.getComponent<cro::BillboardCollection>();
        //        auto& drawList = bbc.getDrawList(camera.getComponent<cro::Camera>().getDrawListIndex());
        //        drawList.clear();

        //        //for (auto i : billboardChunkIndices)
        //        for (auto i = 0u; i < bbc.getChunkIndices().size(); ++i)
        //        {
        //            drawList.addChunk(mesh, bbc.getChunkIndices()[billboardChunkIndices[i]]);
        //        }
        //    };
    }
    
    for (const auto& ents : m_instancedShrubs)
    {
        for (auto e : ents)
        {
            if (e.isValid())
            {
                e.getComponent<cro::Model>().setRenderFlags(hqFlags);
            }
        }
    }

    for (auto e : m_billboardTreeEntities)
    {
        if (e.isValid())
        {
            e.getComponent<cro::Model>().setRenderFlags(bbFlags);
            /*e.getComponent<cro::BillboardCollection>().setChunkSize(bbChunkSize);

            if (bbCallback)
            {
                for (auto cam : cameras)
                {
                    e.getComponent<cro::BillboardCollection>().setDrawListCallback(cam, bbCallback);
                }
            }*/
        }
    }
}

void TerrainBuilder::applyCrowdDensity()
{
    auto crowdIndex = m_swapIndex % 2;
    auto holeIdx = std::clamp(m_currentHole - 1, std::size_t(0), std::size_t(17));

    auto density = m_holeData[holeIdx].puttFromTee ? std::min(m_sharedData.crowdDensity, 1) : m_sharedData.crowdDensity;
    std::vector<std::vector<glm::mat4>> positions(m_crowdEntities[crowdIndex].size());
    for (auto i = 0u; i < m_holeData[holeIdx].crowdPositions[density].size(); ++i)
    {
        positions[i % positions.size()].push_back(m_holeData[holeIdx].crowdPositions[density][i]);
    }

    for (auto i = 0u; i < m_crowdEntities[crowdIndex].size(); ++i)
    {
        if (m_crowdEntities[crowdIndex][i].isValid())
        {
            if (!positions[i].empty())
            {
                m_crowdEntities[crowdIndex][i].getComponent<cro::Model>().setInstanceTransforms(positions[i]);
                m_crowdEntities[crowdIndex][i].getComponent<cro::Transform>().setScale(glm::vec3(1.f));
            }
            else
            {
                m_crowdEntities[crowdIndex][i].getComponent<cro::Transform>().setScale(glm::vec3(0.f));
            }
        }
    }

    if (m_umbrellaEntities[crowdIndex].isValid())
    {
        if (!positions[0].empty())
        {
            m_umbrellaEntities[crowdIndex].getComponent<cro::Model>().setInstanceTransforms(positions[0]);
            m_umbrellaEntities[crowdIndex].getComponent<cro::Transform>().setScale(glm::vec3(1.f));
        }
        else
        {
            m_umbrellaEntities[crowdIndex].getComponent<cro::Transform>().setScale(glm::vec3(0.f));
        }
    }
}

void TerrainBuilder::applyGrassDensity()
{
#ifdef GEN_GRASS
    for (auto e : m_grassChunks)
    {
        e.getComponent<cro::Model>().setHidden(m_sharedData.grassDensity == 0);
    }
#endif
}

void TerrainBuilder::setDistanceToPin(float d)
{
    glUseProgram(m_slopeProperties.shader);
    glUniform1f(m_slopeProperties.radiusUniform, d);
    //glUseProgram(0);
}

//private
void TerrainBuilder::readGrassData()
{
#ifdef GEN_GRASS
    for (auto& tx : m_grassTransforms)
    {
        tx.clear();
    }

    auto path = m_holeData[m_currentHole].modelPath;
    cro::Util::String::replace(path, "cmt", "gss");
    if (cro::FileSystem::fileExists(path))
    {
        GrassProcessor::Header header = {};
        std::fill(header.begin(), header.end(), 0);

        cro::IOStream file;
        file.open(path, "rb");
        if (file.file)
        {
            file.file->read(file.file, header.data(), sizeof(header), 1);

            for (auto i = 0u; i < m_grassTransforms.size(); ++i)
            {
                if (header[i] > 0
                    && (header[i] % sizeof(glm::mat4)) == 0)
                {
                    const auto count = header[i] / sizeof(glm::mat4);
                    m_grassTransforms[i].resize(count);
                    file.file->read(file.file, m_grassTransforms[i].data(), sizeof(glm::mat4), count);
                }
            }
        }
    }
#endif
}

void TerrainBuilder::createGrassChunks(cro::ResourceCollection& resources, cro::Scene& scene, cro::Material::Data& material)
{
#ifdef GEN_GRASS
    const auto& shader = resources.shaders.get(ShaderID::Grass);
    grassUniform.shader = shader.getGLHandle();
    grassUniform.alpha = shader.getUniformID("u_alpha");

    constexpr glm::vec2 ChunkSize(MapSize.x / ChunkVisSystem::ColCount, MapSize.y / ChunkVisSystem::RowCount);

    cro::ModelDefinition md(resources);
    if (md.loadFromFile("assets/golf/models/grass_sparse.cmt", true))
    //if (md.loadFromFile("assets/golf/models/grass_dense.cmt", true))
    {
        applyMaterialData(md, material);
        for (auto y = 0; y < ChunkVisSystem::RowCount; ++y)
        {
            for (auto x = 0; x < ChunkVisSystem::ColCount; ++x)
            {
                const glm::vec2 pos = glm::vec2(ChunkSize.x * x, ChunkSize.y * y) + (ChunkSize / 2.f);

                auto entity = scene.createEntity();
                entity.addComponent<cro::Transform>().setPosition({ pos.x, 0.f, -pos.y });
                md.createModel(entity);
                entity.getComponent<cro::Model>().setMaterial(0, material);

                const auto chunkIdx = y * ChunkVisSystem::ColCount + x;
                m_grassChunks[chunkIdx] = entity;
            }
        }
    }

    applyGrassDensity();
#endif
}

void TerrainBuilder::setVisibilityStates(const ChunkVisSystem::VisStates& states)
{
#ifdef GEN_GRASS
    if (!Social::isSteamdeck() &&
        m_sharedData.grassDensity)
    {
        constexpr auto a2 = ChunkVisSystem::ChunkWidth * ChunkVisSystem::ChunkWidth;
        constexpr auto b2 = ChunkVisSystem::ChunkHeight * ChunkVisSystem::ChunkHeight;
        constexpr auto c2 = a2 + b2;

        //would be nice to make this variable (along with fade dist in shader)
        static constexpr float VisRadius = static_cast<float>(c2);
        for (auto i = 0u; i < m_grassChunks.size(); ++i)
        {
            if (states[i].visible)
            {
                m_grassChunks[i].getComponent<cro::Model>().setHidden(states[i].distToCamSqr > VisRadius);
            }
            else
            {
                m_grassChunks[i].getComponent<cro::Model>().setHidden(true);
            }
        }
    }
#endif
}

void TerrainBuilder::onChunkUpdate(const std::vector<std::int32_t>& visibleChunks)
{
    auto shrubIndex = m_swapIndex % 2;

    billboardChunkIndices.clear();

    //for each instanced model
    for (auto i = 0u; i < MaxShrubInstances; ++i)
    {
        //if this instance exists...
        if (m_instancedShrubs[shrubIndex][i].isValid())
        {
            //grab its cells
            const auto& treeCells = m_cellData[shrubIndex][i];
            std::vector<const std::vector<glm::mat4>*> transforms;
            std::vector<const std::vector<glm::mat3>*> normals;

            //check each visible cell and stash it if not empty
            for (auto c : visibleChunks)
            {
                //check for HQ flag
                //if (c & 0xffff0000)
                {
                    const auto idx = c & 0x0000ffff;
                    if (!treeCells[idx].transforms.empty())
                    {
                        transforms.push_back(&treeCells[idx].transforms);
                        normals.push_back(&treeCells[idx].normalMats);
                    }
                }
                //else
                //{
                //    //billboard
                //    billboardChunkIndices.push_back(c);
                //}
            }

            //if transforms exist update the model
            if (!transforms.empty())
            {
                m_instancedShrubs[shrubIndex][i].getComponent<cro::Model>().setHidden(false);
                m_instancedShrubs[shrubIndex][i].getComponent<cro::Model>().updateInstanceTransforms(transforms, normals);
            }
            //else hide is as there's no point drawing it.
            else
            {
                m_instancedShrubs[shrubIndex][i].getComponent<cro::Model>().setHidden(true);
            }
        }
    }
}

void TerrainBuilder::threadFunc()
{
    //we can optimise this a bit by storing each prop
    //in a grid-indexed array to save all the looping...
    const auto GridSize = 8;
    const auto GridCount = MapSize.x * MapSize.y / GridSize;
    std::vector<std::vector<cro::Entity>> propGrid(GridCount);

    const auto nearProp = [&](glm::vec3 pos)->bool
    {
        std::int32_t gridX = static_cast<std::int32_t>(pos.x / GridSize);
        std::int32_t gridY = static_cast<std::int32_t>(-pos.z / GridSize);
        auto index = std::min(GridCount - 1, std::max(0u, gridY * MapSize.x + gridX));

        const auto& props = propGrid[index];
        for (const auto prop : props)
        {
            auto propPos = pos - prop.getComponent<cro::Transform>().getPosition(); //don't use world pos because it'll be scaled by parent
            float propRadius = prop.getComponent<cro::Model>().getBoundingSphere().radius * 1.5f;

            if (glm::length2(glm::vec2(propPos.x, propPos.z)) < (propRadius * propRadius))
            {
                return true;
            }
        }

        return false;
    };

    while (m_threadRunning)
    {
        if (m_wantsUpdate)
        {
            //should be empty anyway because we clear after assigning them
            m_instanceTransforms.clear();
            for (auto& tx : m_shrubTransforms)
            {
                tx.clear();
            }

            auto cellIndex = (m_swapIndex + 1) % 2;
            for (auto& cellData : m_cellData[cellIndex])
            {
                for (auto& cell : cellData)
                {
                    cell.normalMats.clear();
                    cell.transforms.clear();
                }
            }

            //we checked the file validity when the game starts.
            //if the map file is broken now something more drastic happened...
            cro::ImageArray<std::uint8_t> mapImage;
            if (mapImage.loadFromFile(m_holeData[m_currentHole].mapPath, true))
            {
                //partition the prop entities;
                propGrid.clear();
                propGrid.resize(GridCount);

                const auto& props = m_holeData[m_currentHole].propEntities;
                for (const auto prop : props)
                {
                    auto propPos = prop.getComponent<cro::Transform>().getPosition();
                    std::int32_t gridX = static_cast<std::int32_t>(propPos.x / GridSize);
                    std::int32_t gridY = static_cast<std::int32_t>(-propPos.z / GridSize);
                    auto index = std::min(GridCount - 1, std::max(0u, gridY * MapSize.x + gridX));
                    propGrid[index].push_back(prop);
                }

                //recreate the distribution(s)
                const auto seed = static_cast<std::uint32_t>(std::time(nullptr));
                const auto grass = pd::PoissonDiskSampling(m_sharedData.grassDensity == 0 ? GrassDensity : GrassDensityHigh, MinBounds, MaxBounds, 30u, seed);
                const auto trees = pd::PoissonDiskSampling(TreeDensity, MinBounds, MaxBounds);
                const auto flowers = pd::PoissonDiskSampling(TreeDensity * 0.5f, MinBounds, MaxBounds, 30u, seed / 2);

                //filter distribution by map area
                m_billboardBuffer.clear();
                m_billboardTreeBuffer.clear();
                
                for (const auto [x, y] : grass)
                {
                    const auto terrainData = m_collisionMesh.getTerrain({ x, 10.f, -y });
                    const auto [terrain, terrainHeight] = readMap(mapImage, x, y); //NOTE we *do* need to read this as the terrain height may be greater than the model height
                    if (terrain == TerrainID::Rough)
                    {
                        const float scale = static_cast<float>(cro::Util::Random::value(14, 16)) / 10.f;

                        if (terrainData.height > WaterLevel)
                        {
                            const auto& n = terrainData.normal;
                            //don't place on steep slopes
                            if (glm::dot(n, cro::Transform::Y_AXIS) > 0.3f)
                            {
                                const glm::vec3 bbPos({ x, terrainData.height - 0.02f, -y });
                                
                                auto& bb = m_billboardBuffer.emplace_back(m_billboardTemplates[cro::Util::Random::value(BillboardID::Grass01, BillboardID::Grass02)]);
                                bb.position = bbPos;
                                bb.size *= scale;
                                bb.origin *= scale;
                            }
                        }
                    }
                    //reeds at water edge
                    if (terrain == TerrainID::Rough
                        || terrain == TerrainID::Scrub)
                    {
                        const auto height = std::max(terrainData.height, terrainHeight + TerrainLevel);

                        if (height < 0.1f)
                        {
                            const float scale = static_cast<float>(cro::Util::Random::value(9, 16)) / 10.f;

                            glm::mat4 tx = glm::translate(glm::mat4(1.f), { x, height - 0.01f, -y });
                            tx = glm::rotate(tx, cro::Util::Random::value(-cro::Util::Const::PI, cro::Util::Const::PI), cro::Transform::Y_AXIS);
                            tx = glm::scale(tx, glm::vec3(scale));
                            m_instanceTransforms.push_back(tx);
                        }
                    }
                }

                for (const auto [x, y] : trees)
                {
                    const auto terrainData = m_collisionMesh.getTerrain({ x, 10.f, -y });
                    auto [terrain, height] = readMap(mapImage, x, y);
                    if (terrain == TerrainID::Scrub)
                    {
                        //check if model mesh is higher than terrain
                        height = std::max(height + TerrainLevel, terrainData.height);

                        //check we're actually above water height
                        if (height > -(TerrainLevel - WaterLevel))
                        {
                            glm::vec3 position(x, height - 0.01f, -y);

                            bool isNearProp = false;
                            for (auto v = position.z - 1; v < position.z + 2; ++v)
                            {
                                for (auto u = position.x - 1; u < position.x + 2; ++u)
                                {
                                    isNearProp = nearProp({ u, height, v });
                                    if (isNearProp)
                                    {
                                        break;
                                    }
                                }
                                if (isNearProp)
                                {
                                    break;
                                }
                            }

                            if (!isNearProp)
                            {
                                static std::size_t shrubIdx = 0;
                                const auto currIndex = shrubIdx % MaxShrubInstances;

                                if (m_instancedShrubs[0][currIndex].isValid())
                                {
                                    glm::vec3 position(x, height - 0.05f, -y);
                                    const float rotation = static_cast<float>(cro::Util::Random::value(0, 36) * 10) * cro::Util::Const::degToRad;
                                    const float scale = static_cast<float>(cro::Util::Random::value(16, 20)) / 10.f;

                                    auto& mat4 = m_shrubTransforms[currIndex].emplace_back(1.f);
                                    mat4 = glm::translate(mat4, position);
                                    mat4 = glm::rotate(mat4, rotation, cro::Transform::Y_AXIS);
                                    mat4 = glm::scale(mat4, glm::vec3(scale) * 1.2f);

                                    //find which chunk this is in based on position and update the 
                                    //appropriate cell data for culling
                                    const auto norm = glm::inverseTranspose(mat4);

                                    const auto xCell = std::floor(x / ChunkSize.x);
                                    const auto yCell = std::floor(y / ChunkSize.y);

                                    auto idx = static_cast<std::int32_t>(yCell * ChunkVisSystem::ColCount + xCell);
                                    //LogI << idx <<std::endl;
                                    m_cellData[cellIndex][currIndex][idx].transforms.push_back(mat4);
                                    m_cellData[cellIndex][currIndex][idx].normalMats.push_back(norm);
                                }

                                //low quality version - always rendered on flight cam and optionally on LQ settings
                                const glm::vec3 bbPos({ x, height - 0.05f, -y });

                                const float scale = (static_cast<float>(cro::Util::Random::value(12, 22)) / 10.f) * 1.2f;
                                auto& bb = m_billboardTreeBuffer.emplace_back(m_billboardTemplates[BillboardID::Tree01 + currIndex]);
                                bb.position = bbPos; //small vertical offset to stop floating billboards
                                bb.size *= scale;
                                bb.origin *= scale;
                                    
                                if (cro::Util::Random::value(0, 1) == 0)
                                {
                                    //flip billboard
                                    auto rect = bb.textureRect;
                                    bb.textureRect.left = rect.left + rect.width;
                                    bb.textureRect.width = -rect.width;
                                }

                                shrubIdx++;
                            }
                        }
                    }
                }
                
                for (const auto [x, y] : flowers)
                {
                    const auto terrainData = m_collisionMesh.getTerrain({ x, 10.f, -y });
                    auto [terrain, height] = readMap(mapImage, x, y);
                    if (terrain == TerrainID::Scrub
                        /*&& height > 0.6f*/)
                    {
                        height = std::max(height + TerrainLevel, terrainData.height);

                        if (height > /*-(TerrainLevel - WaterLevel)*/0)
                        {
                            const glm::vec3 position(x, height - 0.001f, -y);
                            const glm::vec3 bbPos({ x, height - 0.05f, -y });

                            if (!nearProp(position))
                            {
                                const float scale = static_cast<float>(cro::Util::Random::value(13, 17)) / 10.f;
                                auto& bb = m_billboardBuffer.emplace_back(m_billboardTemplates[cro::Util::Random::value(BillboardID::Flowers01, BillboardID::Bush02)]);
                                bb.position = bbPos;
                                bb.size *= scale;
                                bb.origin *= scale;
                            }
                            else
                            {
                                //TODO not sure how this position is different, but hey
                                //const glm::vec3 bbPos({ x, height - 0.05f, -y });
                                
                                const float scale = static_cast<float>(cro::Util::Random::value(14, 16)) / 10.f;
                                auto& bb = m_billboardBuffer.emplace_back(m_billboardTemplates[cro::Util::Random::value(BillboardID::Grass01, BillboardID::Grass02)]);
                                bb.position = bbPos;
                                bb.size *= scale;
                                bb.origin *= scale;
                            }
                        }
                    }
                }


#ifdef GEN_GRASS
                if (!Social::isSteamdeck())
                {
                    //hmm it would be nice to not do this if density is set to 0
                    //however if the density is changed mid-round no transforms will be generated
                    //until the next hole...
                    for (auto& tx : m_grassTransforms)
                    {
                        tx.clear();
                    }
                    //TODO only do if desity set to high?
                    constexpr glm::vec2 ChunkSize(MapSize.x / ChunkVisSystem::ColCount, MapSize.y / ChunkVisSystem::RowCount);
                    for (auto y = 0; y < ChunkVisSystem::RowCount; ++y)
                    {
                        for (auto x = 0; x < ChunkVisSystem::ColCount; ++x)
                        {
                            const glm::vec2 chunkPos = glm::vec2(ChunkSize.x * x, ChunkSize.y * y) + (ChunkSize / 2.f);
                            const auto chunkIdx = y * ChunkVisSystem::ColCount + x;

                            //use world space bounds so that the positions tile correctly
                            const std::array minb = { chunkPos.x - (ChunkSize.x / 2.f), chunkPos.y - (ChunkSize.y / 2.f) };
                            const std::array maxb = { chunkPos.x + (ChunkSize.x / 2.f), chunkPos.y + (ChunkSize.y / 2.f) };

                            static constexpr float density = 0.3f; //0.02f
                            const auto points = pd::PoissonDiskSampling(density, minb, maxb);

                            for (const auto& [x1, y1] : points)
                            {
                                auto pointPos = glm::vec3(x1, 0.f, -y1);
                                const auto [terrain, _1] = readMap(mapImage, x1, y1);
                                const float height = readHeightMap(static_cast<std::uint32_t>(x1), static_cast<std::uint32_t>(y1));

                                if (terrain == TerrainID::Rough
                                    && height > 0.f)
                                {
                                    //don't place on steep slopes
                                    const auto n = readNormal(static_cast<std::uint32_t>(x1), static_cast<std::uint32_t>(y1));
                                    if (glm::dot(n, cro::Transform::Y_AXIS) > 0.7f)
                                    {
                                        pointPos.y = height;

                                        //remember to put this point relative to ent position...
                                        auto t = glm::translate(glm::mat4(1.f), pointPos - glm::vec3(chunkPos.x, 0.f, -chunkPos.y));
                                        t = glm::rotate(t, cro::Util::Random::value(-cro::Util::Const::PI, cro::Util::Const::PI), cro::Transform::Y_AXIS);
                                        t = glm::scale(t, glm::vec3(cro::Util::Random::value(0.8f, 1.1f)) * 2.f);
                                        m_grassTransforms[chunkIdx].emplace_back(t);
                                    }
                                }
                            }
                        }
                    }
                }
#endif



                //this isn't the same as the readHeightMap above - it scales the
                //result to MaxTerrainHeight, whereas the above returns world coords
                const auto heightAt = [&mapImage](std::uint32_t x, std::uint32_t y)
                {
                    const auto size = mapImage.getDimensions();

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
                    return (static_cast<float>(mapImage[index + 1]) / 255.f) * MaxTerrainHeight;
                };

                //update vertex data for scrub terrain mesh
                for (auto i = 0u; i < m_terrainBuffer.size(); ++i)
                {
                    //for each vert copy the target to the current (as this is where we should be)
                    //then update the target with the new map height at that position
                    std::uint32_t x = i % (MapSize.x / QuadsPerMetre) * QuadsPerMetre;
                    std::uint32_t y = i / (MapSize.x / QuadsPerMetre) * QuadsPerMetre;

                    const auto height = heightAt(x, y);

                    //normal calc
                    const auto l = heightAt(x - 1, y);
                    const auto r = heightAt(x + 1, y);
                    const auto u = heightAt(x, y + 1);
                    const auto d = heightAt(x, y - 1);

                    glm::vec3 normal = { l - r, 2.f, -(d - u) };
                    normal = glm::normalize(normal);

                    m_terrainBuffer[i].position = m_terrainBuffer[i].targetPosition;
                    m_terrainBuffer[i].normal = m_terrainBuffer[i].targetNormal;
                    m_terrainBuffer[i].targetPosition.y = height;
                    m_terrainBuffer[i].targetNormal = normal;
                } 

                //update the vertex data for the slope indicator
                m_slopeBuffer.clear();
                m_slopeIndices.clear();

                std::uint32_t currIndex = 0u;
                const auto pinPos = m_holeData[m_currentHole].pin;

                //we can optimise this by only looping the grid around the pin pos
                const std::int32_t startX = std::max(0, static_cast<std::int32_t>(std::floor(pinPos.x)) - HalfGridSize);
                const std::int32_t startY = std::max(0, static_cast<std::int32_t>(-std::floor(pinPos.z)) - HalfGridSize);
                static constexpr float DashCount = 2.f;// 80.f;
                //static constexpr float SlopeSpeed = -40.f;//REMEMBER this const is also used in the slope frag shader
                //static constexpr float SlopeSpeed = -1.f;//actually pretty sure it isn't now...
                static constexpr std::int32_t AvgDistance = 1;
                static constexpr std::int32_t GridDensity = 8;// NormalMapMultiplier; //verts per metre, however grid size is half this.
                static constexpr float GridSpacing = 1.f / GridDensity;

                static constexpr float SurfaceOffset = 0.02f; //verts are pushed along normal by this much

                for (auto y = 0; y < (SlopeGridSize * GridDensity); ++y)
                {
                    for (auto x = 0; x < (SlopeGridSize * GridDensity); ++x)
                    {
                        auto worldX = startX + (x / GridDensity);
                        auto worldY = startY + (y / GridDensity);

                        auto terrain = readMap(mapImage, worldX, worldY).first;
                        if (terrain == TerrainID::Green)
                        {
                            float posX = static_cast<float>(x / GridDensity) + ((x % GridDensity) * GridSpacing) + startX;
                            float posZ = -(static_cast<float>(y / GridDensity) + ((y % GridDensity) * GridSpacing) + startY);

                            posX -= pinPos.x;
                            posZ -= pinPos.z;

                            worldX = startX * GridDensity + x;
                            worldY = startY * GridDensity + y;

                            const float sampleHeight = pinPos.y + 1.f;

                            SlopeVertex vert;
                            vert.position = { posX, sampleHeight, posZ };

                            auto terrain = m_collisionMesh.getTerrain(vert.position + pinPos);
                            vert.position.y = terrain.height - pinPos.y;
                            vert.normal = terrain.normal;

                            //this is the number of times the 'dashes' repeat if enabled in the shader
                            //and the speed/direction based on height difference
                            vert.texCoord = glm::packHalf2x16({ 0.f, 0.f });


                            //because of the low precision of the height map
                            //we average out the slope over a greater distance
                            //to calculate the correct UV (used for slope animation)
                            glm::vec3 avgPosition = vert.position + glm::vec3(AvgDistance, 0.f, 0.f);
                            avgPosition.y = m_collisionMesh.getTerrain(avgPosition + pinPos).height - pinPos.y;

                            glm::vec3 offset(GridSpacing, 0.f, 0.f);
                            SlopeVertex vert2;
                            vert2.position = vert.position + offset;
                            vert2.position.y = sampleHeight;

                            terrain = m_collisionMesh.getTerrain(vert2.position + pinPos);
                            vert2.position.y = terrain.height - pinPos.y;
                            vert2.normal = terrain.normal;

                            auto uvSpeed = std::clamp(-glm::dot(glm::vec3(0.f, 1.f, 0.f), glm::normalize(avgPosition - vert.position))/* * SlopeSpeed*/, -1.f, 1.f);
                            auto sgn = cro::Util::Maths::sgn(uvSpeed);
                            const glm::vec2 uv2 = { vert2.position.x * DashCount, cro::Util::Easing::easeInQuad(std::abs(uvSpeed)) * sgn };
                            const glm::vec2 uv1 = { vert.position.x * DashCount, uv2.y }; //must be constant across segment
                            vert2.texCoord = glm::packHalf2x16(uv2);
                            vert.texCoord = glm::packHalf2x16(uv1);

                            //we have to copy first vert as the tex coords will be different
                            //shame we can't just recycle the index...
                            auto vert3 = vert;

                            terrain = m_collisionMesh.getTerrain(glm::vec3(vert3.position.x, sampleHeight, vert3.position.z) + pinPos);
                            vert3.position.y = terrain.height - pinPos.y;
                            vert3.normal = terrain.normal;


                            avgPosition = vert.position + glm::vec3(0.f, 0.f, -AvgDistance);
                            avgPosition.y = m_collisionMesh.getTerrain(avgPosition + pinPos).height - pinPos.y;

                            offset = glm::vec3(0.f, 0.f, -GridSpacing);
                            SlopeVertex vert4;
                            vert4.position = vert.position + offset;
                            vert4.position.y = sampleHeight;

                            terrain = m_collisionMesh.getTerrain(vert4.position + pinPos);
                            vert4.position.y = terrain.height - pinPos.y;
                            vert4.normal = terrain.normal;

                            uvSpeed = std::clamp(glm::dot(glm::vec3(0.f, 1.f, 0.f), glm::normalize(avgPosition - vert3.position))/* * SlopeSpeed*/, -1.f, 1.f);
                            sgn = cro::Util::Maths::sgn(uvSpeed);
                            const glm::vec2 uv4 = { vert4.position.z * DashCount, cro::Util::Easing::easeInQuad(std::abs(uvSpeed)) * sgn };
                            const glm::vec2 uv3 = { vert3.position.z * DashCount, uv4.y };
                            vert4.texCoord = glm::packHalf2x16(uv4);
                            vert3.texCoord = glm::packHalf2x16(uv3);

                            vert.position += vert.normal * SurfaceOffset;
                            vert2.position += vert2.normal * SurfaceOffset;
                            vert3.position += vert3.normal * SurfaceOffset;
                            vert4.position += vert4.normal * SurfaceOffset;

                            //do this last once we know everything was modified
                            //TODO this is a lazy addition where we could really skip
                            //all vert processing entirely when not needed, but it
                            //doesn't actually make processing time *worse*
                            if ((y % (GridDensity / 2) == 0))
                            {
                                m_slopeBuffer.push_back(vert);
                                m_slopeIndices.push_back(currIndex++);
                                m_slopeBuffer.push_back(vert2);
                                m_slopeIndices.push_back(currIndex++);
                            }

                            if ((x % (GridDensity / 2)) == 0)
                            {
                                m_slopeBuffer.push_back(vert3);
                                m_slopeIndices.push_back(currIndex++);
                                m_slopeBuffer.push_back(vert4);
                                m_slopeIndices.push_back(currIndex++);
                            }
                        }
                    }
                }
                
                //static constexpr float LowestHeight = -0.04f;
                //static constexpr float HighestHeight = 0.04f;
                //static constexpr float MaxHeight = HighestHeight - LowestHeight;
                ////if (MaxHeight != 0)
                //{
                //    for (auto& v : m_slopeBuffer)
                //    {
                //        auto vertHeight = (v.position.y - epsilon) - LowestHeight;
                //        vertHeight /= MaxHeight;
                //        //v.colour = { 0.f, 0.4f * vertHeight, 1.f - vertHeight, 0.8f };
                //        v.colour = 
                //        { 
                //            cro::Util::Easing::easeInQuint(std::max(0.f, (vertHeight - 0.5f) * 2.f)),
                //            //0.f,
                //            0.5f,
                //            cro::Util::Easing::easeInQuint(0.8f + (std::min(1.f, vertHeight * 2.f) * 0.2f)),
                //            0.8f
                //        };
                //    }
                //}

                m_slopeProperties.meshData->vertexCount = static_cast<std::uint32_t>(m_slopeBuffer.size());
            }

            m_wantsUpdate = false;
        }
        else
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }
}

void TerrainBuilder::updateCollisionMesh(bool forceUpdate)
{
    //skip this if we rendered the model the previous hole
    if (m_currentHole && !forceUpdate &&
        m_holeData[m_currentHole].modelEntity == m_holeData[m_currentHole - 1].modelEntity)
    {
        return;
    }

    const auto& meshData = m_holeData[m_currentHole].modelEntity.getComponent<cro::Model>().getMeshData();
    m_collisionMesh.updateCollisionMesh(meshData);
}