/*-----------------------------------------------------------------------

Matt Marchant 2020 - 2026
http://trederia.blogspot.com

crogine editor - Zlib license.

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

#include "gltf/tiny_gltf.h"

#include <crogine/Config.hpp>
#include <crogine/detail/glm/vec4.hpp>

#include <filesystem>
#include <memory>

namespace tf = tinygltf;

namespace cro
{
    class Skeleton;
    class CRO_EXPORT_API GltfImport final
    {
    public:
        GltfImport() = default;

        //passed to the import function and filled withthe resulting
        //imported data in ModelBinary format
        struct ImportResult final
        {
            //TODO this is somewhat naive - though the
            //binary format store this as raw data then
            //converts it to a more optimised format when
            //the model is loaded. Chances are the gltf
            //is *already* optimised and we're double converting
            //here for no reason other than making bloated binaries...
            //ALSO we should be allowing for multiple primitive types
            //for each sub-mesh
            std::vector<float> vertexData;
            std::vector<std::vector<std::uint32_t>> indices;
            std::uint32_t primitiveType = 0;
            std::uint16_t attributeFlags = 0;
        };

        //this only opens the glTF file and reports if it is
        //valid. The application then needs to browse the node
        //tree and decide which ones to import into a model binary
        bool openFromFile(const std::filesystem::path&);

        //TODO this probably isn't necessary as the file is reset
        //next time we load something *anyway* btu we can use this
        //to forcefully free / clean up some memory
        void closeFile() { m_GLTFLoader.reset(); }

        void setAnimationSampleRate(float rate) { m_sampleRate = rate; assert(rate > 0); }
        void setSkipSecondUV(bool skip) { m_skipSecondUV = skip; }
        void setConvertColourspace(bool convert) { m_convertVertexColourspace = convert; }

        float getAnimationSampleRate() const { return m_sampleRate; }
        const std::vector<tf::Node>& getNodes() const { return m_GLTFScene.nodes; }

        //TODO these must be performed in this order and only if
        //the previous tep was successful.
        //TODO these should all do nothing if the call to openFromFile() returned false
        bool parseGLTFNode(std::int32_t nodeIndex, bool importAnims, ImportResult& output);
        void parseGLTFAnimations(std::int32_t nodeIndex);
        void parseGLTFSkin(std::int32_t nodeIndex, cro::Skeleton& destination);

    private:
        tf::Model m_GLTFScene;
        std::unique_ptr<tf::TinyGLTF> m_GLTFLoader;

        struct AnimSampler final
        {
            std::string interpType;
            std::vector<float> inputs;
            std::vector<glm::vec4> outputs;
        };

        struct AnimChannel final
        {
            std::string path;
            std::int32_t samplerIndex = -1;
            std::int32_t node = -1;
        };

        struct Anim final
        {
            std::string name;
            std::vector<AnimSampler> samplers;
            std::vector<AnimChannel> channels;
            float start = std::numeric_limits<float>::max();
            float end = std::numeric_limits<float>::min();
            float currentTime = 0.f;
        };

        std::vector<Anim> m_animations;


        float m_sampleRate = 15.f;
        bool m_skipSecondUV = true;
        bool m_convertVertexColourspace = true;
    };
}