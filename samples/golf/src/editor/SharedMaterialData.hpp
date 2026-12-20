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

#include "EditorConsts.hpp"
#include "../golf/GameConsts.hpp" //ShaderID and Uniform buffer structs

#include <crogine/ecs/systems/LightVolumeSystem.hpp>
#include <crogine/graphics/ModelDefinition.hpp>
#include <crogine/graphics/MultiRenderTexture.hpp>
#include <crogine/graphics/SimpleQuad.hpp>
#include <crogine/graphics/UniformBuffer.hpp>

#include <array>

struct MaterialID final
{
    enum
    {
        Horizon, HorizonSun, LensFlare, Cloud, CloudRing,
        Cel, CelTextured, CelTexturedMasked,
        CelTexturedSkinned, CelTexturedSkinnedMasked,
        Course, Billboard, BillboardShadow,
        Branch, Leaf,
        BranchShadow, LeafShadow,
        Terrain, TerrainShadow, Water,

        Glass,

        Count
    };
};

struct SharedMaterialData final
{
    std::array<std::int32_t, MaterialID::Count> materialIDs = {};

    //TODO make sure buffers are only ever active
    //in one state at a time as the nature of the
    //state stack means that all states will draw
    //with whichever values were set by the bottom
    //most active state...
    cro::UniformBuffer<float> scaleBuffer; //TODO we don't really need this but the shaders have to bind to something...
    cro::UniformBuffer<ResolutionData> resolutionBuffer;
    cro::UniformBuffer<WindData> windBuffer;

    cro::ResourceCollection sharedResources;

    cro::MultiRenderTexture sceneBuffer; //used by course preview, skybox editor and hole editor to render the scene
    cro::RenderTexture lightMap;
    cro::RenderTexture lightBlurTexture;
    cro::SimpleQuad lightBlurQuad;

    SharedMaterialData()
      : scaleBuffer     ("PixelScale"),
        resolutionBuffer("ScaledResolution"),
        windBuffer      ("WindValues")
    {
        scaleBuffer.setData(1.f);

        std::fill(materialIDs.begin(), materialIDs.end(), -1);
    }

    void doLightingPass(cro::Scene& scene)
    {
        auto& lightVolSystem = *scene.getSystem<cro::LightVolumeSystem>();
        lightVolSystem.setSourceBuffer(sceneBuffer.getTexture(MRTIndex::Normal), cro::LightVolumeSystem::BufferID::Normal);
        lightVolSystem.setSourceBuffer(sceneBuffer.getTexture(MRTIndex::Position), cro::LightVolumeSystem::BufferID::Position);
        lightVolSystem.updateTarget(scene.getActiveCamera(), lightMap);

        lightBlurTexture.clear();
        lightBlurQuad.draw();
        lightBlurTexture.display();
    }

    void recreateSceneBuffer(bool browserVisible)
    {
        //hmm do these need to be set every time? Probably OK as
        //this is only called on a window resize event...
        sceneBuffer.setPrecision(MRTIndex::Normal, cro::TexturePrecision::Default);
        sceneBuffer.setPrecision(MRTIndex::Light, cro::TexturePrecision::Default);
        sceneBuffer.setChannelCount(MRTIndex::Light, 3);
        sceneBuffer.setPrecision(MRTIndex::Position, cro::TexturePrecision::Low);
        sceneBuffer.setChannelCount(MRTIndex::Position, 1);

        const glm::vec2 windowSize = glm::vec2(cro::App::getWindow().getSize());
        const std::uint32_t buffWidth = static_cast<std::uint32_t>(windowSize.x - ProjectPanelWidth);
        std::uint32_t buffHeight = static_cast<std::uint32_t>(windowSize.y - (ToolBarHeight + InfoBarHeight));
        if (browserVisible)
        {
            buffHeight -= static_cast<std::uint32_t>(getBrowserHeight(windowSize.y));
        }

        sceneBuffer.create(buffWidth, buffHeight, MRTIndex::Count);

        ResolutionData rd;
        rd.resolution = glm::vec2(buffWidth, buffHeight);
        rd.nearFadeDistance = 0.5f;
        resolutionBuffer.setData(rd);

        
        lightMap.create(buffWidth, buffHeight, false);

        lightBlurTexture.create(buffWidth / 4u, buffHeight / 4u, false);
        lightBlurTexture.setSmooth(true);
        lightBlurQuad.setTexture(sceneBuffer.getTexture(MRTIndex::Light), glm::uvec2(buffWidth, buffHeight) / 4u);
        lightBlurQuad.setShader(sharedResources.shaders.get(ShaderID::Blur));        
    }
};