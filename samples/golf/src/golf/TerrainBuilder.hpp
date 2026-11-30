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

#pragma once

#include "HoleData.hpp"
#include "Billboard.hpp"
#include "Treeset.hpp"
#include "ChunkVisSystem.hpp"
#include "CollisionMesh.hpp"

#include <crogine/gui/GuiClient.hpp>
#include <crogine/ecs/Entity.hpp>
#include <crogine/ecs/components/BillboardCollection.hpp>
#include <crogine/graphics/MeshData.hpp>
#include <crogine/graphics/Image.hpp>
#include <crogine/graphics/MultiRenderTexture.hpp>
#include <crogine/graphics/ArrayTexture.hpp>

#include <vector>
#include <thread>
#include <atomic>
#include <memory>
#include <array>
#include <future>

namespace cro
{
    struct ResourceCollection;
    class Scene;
    class Image;
}

static constexpr cro::Colour DefaultGrassColour = cro::Colour(0.137f, 0.274f, 0.231f, 1.f);
static constexpr cro::Colour DefaultGrassTint = cro::Colour(0.123f, 0.246f, 0.207f, 1.f);

struct ThemeSettings final
{
    std::string billboardModel;
    std::string billboardSprites;
    //cro::Colour grassColour = cro::Colour(0.1568f, 0.305f, 0.2627f, 1.f);
    cro::Colour grassColour = DefaultGrassColour;
    cro::Colour grassTint = DefaultGrassTint;
    std::string instancePath;
    std::string cloudPath;

    static constexpr std::size_t MaxTreeSets = 4;
    std::vector<Treeset> treesets;
};

//TODO find a good way to compress normals
struct TerrainVertex final
{
    glm::vec3 position = glm::vec3(0.f);
    cro::Detail::ColourLowP colour = glm::vec4(0.1568f, 0.305f, 0.2627f, 1.f);
    glm::vec3 normal = glm::vec3(0.f, 1.f, 0.f);

    //these actually get attached to tan/bitan attribs in the shader
    //but we'll use them as morph targets
    glm::vec3 targetPosition = glm::vec3(0.f);
    glm::vec3 targetNormal = glm::vec3(0.f, 1.f, 0.f);
};

struct TerrainProperties final
{
    std::uint32_t vbo = 0;
    std::uint32_t shaderID = 0;
    std::int32_t morphUniform = -1;
    std::uint32_t shaderIDShadow = 0;
    std::int32_t morphUniformShadow = -1;
    float morphTime = 0.f;
};

struct SharedStateData;
class TerrainBuilder final : public cro::GuiClient
{
public:
    TerrainBuilder(SharedStateData&, const std::vector<HoleData>&);
    ~TerrainBuilder();

    TerrainBuilder(const TerrainBuilder&) = delete;
    TerrainBuilder(TerrainBuilder&&) = delete;
    TerrainBuilder& operator = (const TerrainBuilder&) = delete;
    TerrainBuilder& operator = (TerrainBuilder&&) = delete;


    void create(cro::ResourceCollection&, cro::Scene&, const ThemeSettings&); //initial creation

    void applyHoleIndex(std::size_t idx); //used to force un update if loading a save game

    void update(std::size_t, bool forceAnim); //loads the configured data into the existing scene and signals the thread to queue upcoming data

    void setSlopePosition(glm::vec3);

    float getSlopeAlpha() const;

    void setSlopeVisible(bool);

    bool getSlopeVisible() const;

    void applyTreeQuality(const std::vector<cro::Entity>& billboardCameras); //list of cameras which should apply billboard callback

    void applyCrowdDensity();

    void applyGrassDensity();

    void setDistanceToPin(float);

private:
    static constexpr auto ChunkCount = ChunkVisSystem::RowCount * ChunkVisSystem::ColCount;
    
    SharedStateData& m_sharedData;
    const std::vector<HoleData>& m_holeData;
    std::size_t m_currentHole;

    std::vector<std::unique_ptr<cro::ArrayTexture<float, 4, cro::TexturePrecision::Low>>> m_arrayTextures;

    std::array<cro::Billboard, BillboardID::Count> m_billboardTemplates = {};
    std::vector<cro::Billboard> m_billboardBuffer;
    std::vector<cro::Billboard> m_billboardTreeBuffer;
    std::array<cro::Entity, 2u> m_billboardEntities = {};
    std::array<cro::Entity, 2u> m_billboardTreeEntities = {};
    std::array<cro::Entity, 2u> m_propRootEntities = {};
    std::size_t m_swapIndex; //might not swap every hole so we need to track this independently

    std::vector<glm::mat4> m_instanceTransforms; //water-side instances (not trees)
    std::array<cro::Entity, 2u> m_instancedEntities = {};

    static constexpr std::size_t MaxShrubInstances = 4;
    std::array<std::vector<glm::mat4>, MaxShrubInstances> m_shrubTransforms; //these are the incoming transforms and will be set next swap
    std::array<std::array<cro::Entity, MaxShrubInstances>, 2u> m_instancedShrubs = {};

    struct CellData
    {
        std::vector<glm::mat4> transforms;
        std::vector<glm::mat3> normalMats;
    };    
    
    std::array<std::vector<glm::mat4>, ChunkVisSystem::ChunkCount> m_grassTransforms = {};
    std::array<cro::Entity, ChunkCount> m_grassChunks = {};
    void readGrassData();

    void createGrassChunks(cro::ResourceCollection&, cro::Scene&, cro::Material::Data&);
    void setVisibilityStates(const ChunkVisSystem::VisStates&);


    //contains matrix data for current and next hole, indexed by m_swapIndex
    std::array<std::array<std::array<CellData, ChunkCount>, MaxShrubInstances>, 2> m_cellData = {};
    friend class ChunkVisSystem;
    void onChunkUpdate(const std::vector<std::int32_t>&);

    std::array<std::vector<cro::Entity>, 2u> m_crowdEntities = {};
    std::array<cro::Entity, 2u> m_umbrellaEntities = {};

    std::vector<TerrainVertex> m_terrainBuffer;

    TerrainProperties m_terrainProperties;
    cro::Entity m_terrainEntity;


    struct SlopeVertex final
    {
        glm::vec3 position = glm::vec3(0.f);
        cro::Detail::ColourLowP colour = glm::vec4(glm::vec3(1.f), 0.7f);
        glm::vec3 normal = glm::vec3(0.f);
        std::uint32_t texCoord = 0;
    };
    std::vector<SlopeVertex> m_slopeBuffer;
    std::vector<std::uint16_t> m_slopeIndices;
    struct SlopeProperties final
    {
        cro::Mesh::Data* meshData = nullptr;
        std::int32_t positionUniform = -1;
        std::int32_t radiusUniform = -1;
        std::int32_t alphaUniform = -1;
        std::uint32_t shader = 0;
        cro::Entity entity;
        float currentAlpha = 0.f;
    }m_slopeProperties;

    std::atomic_bool m_threadRunning;
    std::atomic_bool m_wantsUpdate;
    std::unique_ptr<std::thread> m_thread;

    void threadFunc();

    CollisionMesh m_collisionMesh;
    void updateCollisionMesh(bool forceUpdate = false); //don't call this from thread!! (Uses OpenGL)


#ifdef CRO_DEBUG_
    cro::Texture m_normalDebugTexture;
#endif 
};