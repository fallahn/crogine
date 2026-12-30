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

//these are required by the tinygltf implementation below
#include "../detail/json_gltf.hpp"
#include "../detail/stb_image.h"
#include "../detail/stb_image_write.h"

//then this tells it to not try and include
//its own versions.
#define TINYGLTF_NO_INCLUDE_STB_IMAGE
#define TINYGLTF_NO_INCLUDE_STB_IMAGE_WRITE
#define TINYGLTF_NO_INCLUDE_JSON
#define TINYGLTF_IMPLEMENTATION

#include <crogine/core/Log.hpp>
#include <crogine/detail/Assert.hpp>
#include <crogine/detail/ModelBinary.hpp>

#include <crogine/detail/glm/vec3.hpp>
#include <crogine/detail/glm/mat4x4.hpp>

#include <crogine/ecs/components/Skeleton.hpp>

#include <crogine/graphics/GltfImport.hpp>
#include <crogine/graphics/MeshBuilder.hpp>
#include <crogine/graphics/MeshData.hpp>

namespace srgb
{
    float srgbToLinear(float x);
    double srgbToLinear(double x);

    float linearToSrgb(float x);
    double linearToSrgb(double x);

    std::uint8_t linearToSrgb8bit(float x);
    std::uint8_t linearToSrgb8bit(double x);
}

using namespace cro;

GltfImport::GltfImport()
    : m_sampleRate              (15.f),
    m_skipSecondUV              (true),
    m_convertVertexColourspace  (true)
{

}

//public
bool GltfImport::openFromFile(const std::filesystem::path& path)
{
    m_GLTFLoader = std::make_unique<tf::TinyGLTF>();
    m_GLTFScene = {};

    std::string warning;
    std::string error;
    const auto result = m_GLTFLoader->LoadBinaryFromFile(&m_GLTFScene, &error, &warning, U8PATH_CAST(path));

    if (!warning.empty())
    {
        LogW << warning << std::endl;
    }

    if (!error.empty())
    {
        LogE << error << std::endl;
    }
    return result;
}

std::uint32_t GltfImport::getSubmeshCount(std::uint32_t nodeIndex) const
{
    if (m_GLTFScene.nodes.empty()
        || nodeIndex >= m_GLTFScene.nodes.size())
    {
        //LogW << "glTF getSubmeshCount(): " << nodeIndex << " - node index out of range" << std::endl;
        return 0u;
    }

    const auto meshIndex = m_GLTFScene.nodes[nodeIndex].mesh;
    if(meshIndex == -1
        || meshIndex >= static_cast<std::int32_t>(m_GLTFScene.meshes.size()))
    {
        //LogW << "glTF Node at " << nodeIndex << " has mesh index of " << meshIndex << " but scene has no mesh at that index" << std::endl;
        return 0u;
    }

    return static_cast<std::uint32_t>(m_GLTFScene.meshes[meshIndex].primitives.size());
}

bool GltfImport::parseGLTFNode(std::int32_t nodeIndex, bool loadAnims, GltfImport::ImportResult& output)
{
    if (!m_GLTFLoader ||
        m_GLTFScene.nodes.empty())
    {
        LogE << "Unable to parse glTF node - scene is not opened!" << std::endl;
        return false;
    }

    //traverse the node and acumulate any previous transforms in the tree

    //start with mesh. This contains a Primitive for each sub-mesh
    //which in turn contains the indices into the accessor array.

    //an accessor contains info about a buffer view, such as its index
    //in the bufferview array, and which data type the buffer contains
    //ie, vec2, vec3 etc. componentType matches the GL_ENUM for GL_FLOAT,
    //GL_UINT etc. It may contain an additional offset which should be
    //added to the beginning of the view offset, and subtracted from
    //the view's length

    //a buffer view contains the buffer index, the offset into that
    //buffer at which data starts, the length of the data, and the stride.

    std::uint16_t attribFlags = 0u;
    std::vector<float> vertices;
    std::vector<std::vector<std::uint32_t>> indices;
    std::vector<std::int32_t> primitiveTypes;
    std::size_t indexOffset = 0;

    CRO_ASSERT(m_GLTFScene.nodes[nodeIndex].mesh < m_GLTFScene.meshes.size(), "");
    const auto& mesh = m_GLTFScene.meshes[m_GLTFScene.nodes[nodeIndex].mesh];

    if (mesh.primitives.size() > cro::Mesh::IndexData::MaxBuffers)
    {
        LogE << "Model has " << mesh.primitives.size() << " sub-meshes. Maximum is 32. Model not loaded" << std::endl;
        return false;
    }

    for (const auto& prim : mesh.primitives)
    {
        std::uint16_t flags = 0;
        std::array<std::int32_t, cro::Mesh::Attribute::Total> attribIndices = {};
        std::fill(attribIndices.begin(), attribIndices.end(), -1);

        for (const auto& [name, idx] : prim.attributes)
        {
            if (name == "POSITION")
            {
                flags |= cro::VertexProperty::Position;
                attribIndices[cro::Mesh::Attribute::Position] = idx;

                //hmmm this only apply to sub-mesh, so not the total AABB
                //m_GLTFScene.accessors[prim.attributes.at(name)].maxValues;
            }
            else if (name == "NORMAL")
            {
                flags |= cro::VertexProperty::Normal;
                attribIndices[cro::Mesh::Attribute::Normal] = idx;
            }
            else if (name == "TANGENT")
            {
                flags |= cro::VertexProperty::Tangent | cro::VertexProperty::Bitangent;
                attribIndices[cro::Mesh::Attribute::Tangent] = idx;
            }
            else if (name == "TEXCOORD_0")
            {
                flags |= cro::VertexProperty::UV0;
                attribIndices[cro::Mesh::Attribute::UV0] = idx;
            }
            else if (name == "TEXCOORD_1"
                && !m_skipSecondUV)
            {
                flags |= cro::VertexProperty::UV1;
                attribIndices[cro::Mesh::Attribute::UV1] = idx;
            }
            else if (name == "COLOR_0")
            {
                flags |= cro::VertexProperty::Colour;
                attribIndices[cro::Mesh::Attribute::Colour] = idx;
            }
            else if (name == "JOINTS_0"
                && loadAnims)
            {
                flags |= cro::VertexProperty::BlendIndices;
                attribIndices[cro::Mesh::Attribute::BlendIndices] = idx;
            }
            else if (name == "WEIGHTS_0"
                && loadAnims)
            {
                flags |= cro::VertexProperty::BlendWeights;
                attribIndices[cro::Mesh::Attribute::BlendWeights] = idx;
            }
        }

        if ((flags & cro::VertexProperty::Position) == 0)
        {
            LogE << "No vertex positions found. Model not loaded." << std::endl;
            return false;
        }

        if (attribFlags != 0
            && attribFlags != flags)
        {
            //TODO ideally mesh format should account for these cases
            //after all each submesh has its own shader/material aaaanyway
            //but it also means creating multiple VBOs per VAO and... meh
            LogW << "submesh with differing vertex attribs found - skipping..." << std::endl;
            continue;
        }
        attribFlags = flags;



        //interleave and concat vertex data
        //TODO this might actually already be interleaved - and so would
        //be faster if we know this and do a straight copy...
        std::array<std::pair<std::vector<float>, std::size_t>, cro::Mesh::Attribute::Total> tempData; //float components, component size
        auto getComponentCount = [](int type)
            {
                switch (type)
                {
                default: return 0;
                case TINYGLTF_TYPE_SCALAR:
                    return 1;
                case TINYGLTF_TYPE_VEC2:
                    return 2;
                case TINYGLTF_TYPE_VEC3:
                    return 3;
                case TINYGLTF_TYPE_VEC4:
                    return 4;
                case TINYGLTF_TYPE_MAT2:
                    return 4;
                case TINYGLTF_TYPE_MAT3:
                    return 9;
                case TINYGLTF_TYPE_MAT4:
                    return 16;
                }
            };
        
        for (auto i = 0u; i < tempData.size(); ++i)
        {
            if (attribIndices[i] > -1)
            {
                const auto& accessor = m_GLTFScene.accessors[attribIndices[i]];
                const std::size_t componentCount = getComponentCount(accessor.type);
                tempData[i] = std::make_pair(std::vector<float>(), componentCount);

                output.vertexStride += componentCount;

                switch (accessor.componentType)
                {
                case GL_FLOAT:
                {
                    CRO_ASSERT(accessor.bufferView < m_GLTFScene.bufferViews.size(), "");
                    const auto& view = m_GLTFScene.bufferViews[accessor.bufferView];
                    CRO_ASSERT(view.buffer < m_GLTFScene.buffers.size(), "");
                    const auto& buffer = m_GLTFScene.buffers[view.buffer];

                    for (auto j = 0u; j < accessor.count; ++j)
                    {
                        std::size_t index = view.byteOffset + accessor.byteOffset;
                        if (view.byteStride)
                        {
                            index += view.byteStride * j;
                        }
                        else
                        {
                            index += componentCount * sizeof(float) * j;
                        }

                        for (auto k = 0u; k < componentCount; ++k)
                        {
                            float f = 0.f;
                            std::memcpy(&f, &buffer.data[index], sizeof(float));
                            tempData[i].first.push_back(f);
                            index += sizeof(float);
                        }
                    }
                }
                break;
                case GL_UNSIGNED_BYTE:
                {
                    //TODO in the case of blend indices this is actually
                    //wrong to convert to float, as well as it bloating
                    //the vertex data with unnecessary bytes...
                    //but some bright spark decided long ago that the
                    //vertex data should always be interleaved...

                    CRO_ASSERT(accessor.bufferView < m_GLTFScene.bufferViews.size(), "");
                    const auto& view = m_GLTFScene.bufferViews[accessor.bufferView];
                    CRO_ASSERT(view.buffer < m_GLTFScene.buffers.size(), "");
                    const auto& buffer = m_GLTFScene.buffers[view.buffer];

                    for (auto j = 0u; j < accessor.count; ++j)
                    {
                        std::size_t index = view.byteOffset + accessor.byteOffset + (std::max(componentCount, view.byteStride) * j);

                        for (auto k = 0u; k < componentCount; ++k)
                        {
                            std::uint8_t v = 0;
                            std::memcpy(&v, &buffer.data[index + k], sizeof(std::uint8_t));
                            if (i == cro::Mesh::Attribute::BlendIndices)
                            {
                                tempData[i].first.push_back(static_cast<float>(v));
                            }
                            else
                            {
                                //normalise (probably blendweight, could be UV though...)
                                float f = static_cast<float>(v) / std::numeric_limits<std::uint8_t>::max();
                                tempData[i].first.push_back(f);
                            }
                        }
                    }
                }
                break;
                case GL_UNSIGNED_SHORT:
                {

                    CRO_ASSERT(accessor.bufferView < m_GLTFScene.bufferViews.size(), "");
                    const auto& view = m_GLTFScene.bufferViews[accessor.bufferView];
                    CRO_ASSERT(view.buffer < m_GLTFScene.buffers.size(), "");
                    const auto& buffer = m_GLTFScene.buffers[view.buffer];

                    for (auto j = 0u; j < accessor.count; ++j)
                    {
                        std::size_t index = view.byteOffset + accessor.byteOffset;
                        if (view.byteStride)
                        {
                            index += view.byteStride * j;
                        }
                        else
                        {
                            index += componentCount * sizeof(std::uint16_t) * j;
                        }

                        for (auto k = 0u; k < componentCount; ++k)
                        {
                            std::uint16_t v = 0;
                            std::memcpy(&v, &buffer.data[index], sizeof(std::uint16_t));
                            if (i == cro::Mesh::Attribute::BlendIndices)
                            {
                                tempData[i].first.push_back(static_cast<float>(v));
                            }
                            else
                            {
                                //normalise (probably blendweight, could be UV though...)
                                float f = static_cast<float>(v) / std::numeric_limits<std::uint16_t>::max();
                                tempData[i].first.push_back(f);
                            }
                            index += sizeof(std::uint16_t);
                        }
                    }
                }
                break;
                case GL_UNSIGNED_INT:
                {
                    //TODO UVs may not be normalised and will
                    //have to be converted here. In the case of UVs
                    //in pixels we'll need to have loaded the texture
                    //data so we have an image size to normalise with
                }
                break;
                default: break;
                }
            }
        }



        CRO_ASSERT(!tempData[0].first.empty(), "Position data missing");

        if (tempData[cro::Mesh::Attribute::Colour].second == 3)
        {
            //correct for the fact we pad colours to 4 channels
            output.vertexStride++;
        }

        //calc a bounding box while we're here. TODO this gets
        //calculated AGAIN when loading the model data *sigh*
        output.aabb[0] = glm::vec3(std::numeric_limits<float>::max());
        output.aabb[1] = glm::vec3(std::numeric_limits<float>::lowest());
        for (std::size_t i = 0; i < tempData[0].first.size(); i += 3)
        {
            //min point
            if (output.aabb[0].x > tempData[0].first[i])
            {
                output.aabb[0].x = tempData[0].first[i];
            }
            if (output.aabb[0].y > tempData[0].first[i + 1])
            {
                output.aabb[0].y = tempData[0].first[i + 1];
            }
            if (output.aabb[0].z > tempData[0].first[i + 2])
            {
                output.aabb[0].z = tempData[0].first[i + 2];
            }

            //maxpoint
            if (output.aabb[1].x < tempData[0].first[i])
            {
                output.aabb[1].x = tempData[0].first[i];
            }
            if (output.aabb[1].y < tempData[0].first[i + 1])
            {
                output.aabb[1].y = tempData[0].first[i + 1];
            }
            if (output.aabb[1].z < tempData[0].first[i + 2])
            {
                output.aabb[1].z = tempData[0].first[i + 2];
            }
        }


        const auto vertexCount = tempData[0].first.size() / tempData[0].second;
        for (auto i = 0u; i < vertexCount; ++i)
        {
            for (auto j = 0u; j < tempData.size(); ++j)
            {
                const auto& [data, size] = tempData[j];

                if (data.empty())
                {
                    continue;
                }

                if (j == cro::Mesh::Attribute::Normal)
                {
                    auto index = i * size;
                    glm::vec3 normal(data[index], data[index + 1], data[index + 2]);
                    normal = glm::normalize(normal);

                    vertices.push_back(normal.x);
                    vertices.push_back(normal.y);
                    vertices.push_back(normal.z);
                }
                else if (j == cro::Mesh::Attribute::Tangent)
                {
                    //if (!data.empty())
                    {
                        //calc bitan and correct for sign
                        //NOTE we flip the sign because we also flip the UV
                        auto index = i * size;
                        auto normalIndex = i * (size - 1); //tangents have extra component containing sign
                        const auto& normalData = tempData[cro::Mesh::Attribute::Normal].first;

                        glm::vec3 normal(normalData[normalIndex], normalData[normalIndex + 1], normalData[normalIndex + 2]);
                        glm::vec3 tan(data[index], data[index + 1], data[index + 2]);
                        //tan = normalMat * tan;
                        float sign = std::min(1.f, std::max(-1.f, data[index + 3]));

                        normal = glm::normalize(normal);
                        tan = glm::normalize(tan);

                        glm::vec3 bitan = glm::normalize(glm::cross(normal, tan) * -sign);

                        vertices.push_back(tan.x);
                        vertices.push_back(tan.y);
                        vertices.push_back(tan.z);

                        vertices.push_back(bitan.x);
                        vertices.push_back(bitan.y);
                        vertices.push_back(bitan.z);
                    }
                }
                else if (j == cro::Mesh::Attribute::UV0
                    || (j == cro::Mesh::Attribute::UV1 && !m_skipSecondUV))
                {
                    //flip the V
                    auto index = i * size;
                    glm::vec2 uv(data[index], data[index + 1]);
                    uv.t = 1.f - uv.t;
                    vertices.push_back(uv.s);
                    vertices.push_back(uv.t);
                }
                else if (j == cro::Mesh::Attribute::Colour)
                {
                    //blender converts colour to sRGB space
                    //and we mostly want linear (at least, I do :) )
                    const auto index = i * size;
                    if (m_convertVertexColourspace)
                    {
                        //the model binary expects 4 colour channels,
                        //but the gltf may have fewer
                        for (auto k = 0u; k < size; ++k)
                        {
                            vertices.push_back(srgb::linearToSrgb(data[index + k]));
                        }

                        for (auto k = 0u; k < 4 - size; ++k)
                        {
                            vertices.push_back(1.f);
                        }
                    }
                    else
                    {
                        for (auto k = 0u; k < size; ++k)
                        {
                            vertices.push_back(data[index + k]);
                        }

                        for (auto k = 0u; k < 4 - size; ++k)
                        {
                            vertices.push_back(1.f);
                        }
                    }
                }
                else
                {
                    //if (!data.empty())
                    {
                        for (auto k = i * size; k < (i * size) + size; ++k)
                        {
                            vertices.push_back(data[k]);
                        }
                    }
                }
            }
        }

        //copy the index data
        indices.emplace_back();
        if (prim.indices > -1)
        {
            CRO_ASSERT(prim.indices < m_GLTFScene.accessors.size(), "");
            const auto& accessor = m_GLTFScene.accessors[prim.indices];
            CRO_ASSERT(accessor.bufferView < m_GLTFScene.bufferViews.size(), "");
            const auto& view = m_GLTFScene.bufferViews[accessor.bufferView];
            CRO_ASSERT(view.buffer < m_GLTFScene.buffers.size(), "");
            const auto& buffer = m_GLTFScene.buffers[view.buffer];

            for (auto j = 0u; j < accessor.count; ++j)
            {
                switch (accessor.componentType)
                {
                default:
                    LogW << "Unknown index type " << accessor.componentType << std::endl;
                    break;
                case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE:
                {
                    std::uint8_t v = 0;
                    std::size_t index = view.byteOffset + accessor.byteOffset + j;
                    std::memcpy(&v, &buffer.data[index], sizeof(std::uint8_t));
                    indices.back().push_back(v + static_cast<std::uint8_t>(indexOffset & 0xff));
                }
                break;
                case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT:
                {
                    std::uint16_t v = 0;
                    std::size_t index = view.byteOffset + accessor.byteOffset + (j * sizeof(std::uint16_t));
                    std::memcpy(&v, &buffer.data[index], sizeof(std::uint16_t));
                    indices.back().push_back(v + static_cast<std::uint16_t>(indexOffset & 0xffff));
                }
                break;
                case TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT:
                {
                    std::uint32_t v = 0;
                    std::size_t index = view.byteOffset + accessor.byteOffset + (j * sizeof(std::uint32_t));
                    std::memcpy(&v, &buffer.data[index], sizeof(std::uint32_t));
                    indices.back().push_back(v + static_cast<std::uint32_t>(indexOffset & 0xffffffff));
                }
                break;
                }
            }
        }
        else
        {
            auto vertCount = tempData[0].first.size() / tempData[0].second;
            for (auto j = 0u; j < vertCount; ++j)
            {
                indices.back().push_back(static_cast<std::uint32_t>(j + indexOffset));
            }
        }

        primitiveTypes.push_back(prim.mode); //GL_TRIANGLES etc.

        //offset indices for submesh as we're concatting the vertex data
        indexOffset += vertexCount;

        //prim.material; //TODO parse this later
    }
    
    output.vertexData.swap(vertices);
    output.indices.swap(indices);
    output.primitiveType = primitiveTypes[0];
    output.attributeFlags = attribFlags;
    //this will have been summed for every submesh (which in theory *could* have different vertex layouts...)
    //but as we assume they're all the same in the engine then we can correct the stride thusly:
    output.vertexStride /= output.indices.size();

    return true;
}

bool GltfImport::parseGLTFAnimations()
{
    //pre-processes the animation data for skinning
    m_animations.clear();
    m_animations.resize(m_GLTFScene.animations.size());

    if (m_animations.empty())
    {
        LogW << "Failed parsing animation data from glTF node" << std::endl;
        LogW << "Has a glTF file been loaded?" << std::endl;
        return false;
    }



    for (auto i = 0u; i < m_animations.size(); ++i)
    {
        const auto& glAnim = m_GLTFScene.animations[i];
        m_animations[i].name = glAnim.name;

        //process samplers...
        //inputs are the current global time in seconds
        //at which this key frame occurs. Outputs are the
        //channel values (TRS) at this point in time.
        m_animations[i].samplers.resize(glAnim.samplers.size());
        for (auto j = 0u; j < m_animations[i].samplers.size(); ++j)
        {
            const auto& glSampler = glAnim.samplers[j];
            auto& sampler = m_animations[i].samplers[j];
            sampler.interpType = glSampler.interpolation;

            //read input values from buffer
            {
                const auto& accessor = m_GLTFScene.accessors[glSampler.input];
                const auto& view = m_GLTFScene.bufferViews[accessor.bufferView];
                const auto& buffer = m_GLTFScene.buffers[view.buffer];
                auto index = accessor.byteOffset + view.byteOffset;

                for (auto k = 0u; k < accessor.count; ++k)
                {
                    float v = 0.f;
                    std::memcpy(&v, &buffer.data[index], sizeof(float));
                    sampler.inputs.push_back(v);
                    index += sizeof(float);
                }

                for (auto f : sampler.inputs)
                {
                    if (f < m_animations[i].start)
                    {
                        m_animations[i].start = f;
                    }

                    if (f > m_animations[i].end)
                    {
                        m_animations[i].end = f;
                    }
                }
            }

            //read output values from buffer
            {
                const auto& accessor = m_GLTFScene.accessors[glSampler.output];
                const auto& view = m_GLTFScene.bufferViews[accessor.bufferView];
                const auto& buffer = m_GLTFScene.buffers[view.buffer];
                auto index = accessor.byteOffset + view.byteOffset;

                switch (accessor.type)
                {
                case TINYGLTF_TYPE_VEC3:
                {
                    for (auto k = 0; k < accessor.count; ++k)
                    {
                        glm::vec3 v = glm::vec3(0.f);
                        std::memcpy(&v, &buffer.data[index + (k * sizeof(glm::vec3))], sizeof(glm::vec3));
                        sampler.outputs.push_back(glm::vec4(v, 0.f));
                    }
                }
                break;
                case TINYGLTF_TYPE_VEC4:
                {
                    for (auto k = 0; k < accessor.count; ++k)
                    {
                        glm::vec4 v = glm::vec4(0.f);
                        std::memcpy(&v, &buffer.data[index + (k * sizeof(glm::vec4))], sizeof(glm::vec4));
                        sampler.outputs.push_back(v);
                    }
                }
                break;
                default:
                    CRO_ASSERT(false, "");
                    LogW << "Unknown accessor type found in animation sampler for " << m_animations[i].name << std::endl;
                    break;
                }
            }
        }


        //process channels
        m_animations[i].channels.resize(glAnim.channels.size());
        for (auto j = 0u; j < m_animations[i].channels.size(); ++j)
        {
            const auto& glChannel = glAnim.channels[j];
            auto& channel = m_animations[i].channels[j];
            channel.path = glChannel.target_path;
            channel.node = glChannel.target_node;
            channel.samplerIndex = glChannel.sampler;

            m_animations[i].skinNames.push_back(m_GLTFScene.nodes[channel.node].name);
        }
        std::sort(m_animations[i].skinNames.begin(), m_animations[i].skinNames.end());
        m_animations[i].skinNames.erase(std::unique(m_animations[i].skinNames.begin(), m_animations[i].skinNames.end()), m_animations[i].skinNames.end());
    }

    return true;
}

void GltfImport::parseGLTFSkin(std::int32_t nodeIndex, cro::Skeleton& dest)
{
    //TODO model might have multple skins (ie for multiple meshes)
    //so we need to traverse the tree and parse all of them.

    //fetch the skin details
    const auto& currNode = m_GLTFScene.nodes[nodeIndex];
    CRO_ASSERT(currNode.skin > -1 && currNode.skin < m_GLTFScene.skins.size(), "");
    const auto& skin = m_GLTFScene.skins[currNode.skin];

    std::vector<glm::mat4> inverseBindPose(skin.joints.size());

    const auto& accessor = m_GLTFScene.accessors[skin.inverseBindMatrices];
    const auto& bufferView = m_GLTFScene.bufferViews[accessor.bufferView];
    const auto& buffer = m_GLTFScene.buffers[bufferView.buffer];
    std::size_t index = accessor.byteOffset + bufferView.byteOffset;

    //create a vector of parent IDs as nodes only track children
    std::vector<std::int32_t> parents(m_GLTFScene.nodes.size());
    std::fill(parents.begin(), parents.end(), -1);
    for (auto i = 0u; i < m_GLTFScene.nodes.size(); ++i)
    {
        const auto& node = m_GLTFScene.nodes[i];
        for (auto j = 0u; j < node.children.size(); ++j)
        {
            parents[node.children[j]] = static_cast<std::int32_t>(i);
        }
    }

    //read the inv bindpose
    std::memcpy(inverseBindPose.data(), buffer.data.data() + index, sizeof(glm::mat4) * inverseBindPose.size());
    index += sizeof(glm::mat4) * inverseBindPose.size();

    dest.setInverseBindPose(inverseBindPose);

    //copy the nodes as we'll modify the transforms for each key frame
    auto sceneNodes = m_GLTFScene.nodes;

    //functions to process a frame
    const auto getLocalJoint = [](const tf::Node& node)
        {
            glm::mat4 jointMat = glm::mat4(1.f);
            glm::vec3 translation(0.f);
            glm::quat rotation(1.f, 0.f, 0.f, 0.f);
            glm::vec3 scale(1.f);

            if (node.translation.size() == 3)
            {
                translation.x = static_cast<float>(node.translation[0]);
                translation.y = static_cast<float>(node.translation[1]);
                translation.z = static_cast<float>(node.translation[2]);
            }
            if (node.rotation.size() == 4)
            {
                rotation.w = static_cast<float>(node.rotation[3]);
                rotation.x = static_cast<float>(node.rotation[0]);
                rotation.y = static_cast<float>(node.rotation[1]);
                rotation.z = static_cast<float>(node.rotation[2]);
            }
            if (node.scale.size() == 3)
            {
                scale.x = static_cast<float>(node.scale[0]);
                scale.y = static_cast<float>(node.scale[1]);
                scale.z = static_cast<float>(node.scale[2]);
            }

            cro::Joint j(translation, rotation, scale);
            j.worldMatrix = cro::Joint::combine(j);

            return j;
        };

    const auto getWorldJoint = [&](std::int32_t i)
        {
            const auto& node = sceneNodes[i];
            auto tempJoint = getLocalJoint(node);
            tempJoint.parent = parents[i];

            std::int32_t currentParent = tempJoint.parent;
            while (currentParent != -1)
            {
                auto j = getLocalJoint(sceneNodes[currentParent]);
                tempJoint.worldMatrix = j.worldMatrix * tempJoint.worldMatrix;
                currentParent = parents[currentParent];
            }

            return tempJoint;
        };

    //if the mesh has a parent node, we want to apply its world
    //transform to the joints, as it will get pruned from the tree
    //when we move nodes into our frames
    glm::mat4 parentTx(1.f);
    if (parents[nodeIndex] != -1)
    {
        parentTx = getWorldJoint(parents[nodeIndex]).worldMatrix;
    }
    dest.setRootTransform(parentTx);

    auto inverseParentTx = glm::inverse(parentTx);

    const auto createFrame = [&]()
        {
            std::vector<cro::Joint> frame;
            for (auto i = 0u; i < inverseBindPose.size(); ++i)
            {
                auto& j = frame.emplace_back(getWorldJoint(skin.joints[i]));

                //remove any root transform here so it's applied during animation
                j.worldMatrix = inverseParentTx * j.worldMatrix;

                //skins are parented to a scene node, so we need to re-adjust
                //the frame's nodes parent IDs to be local to the frame.
                if (auto result = std::find(skin.joints.begin(), skin.joints.end(), parents[skin.joints[i]]); result == skin.joints.end())
                {
                    j.parent = -1;
                }
                else
                {
                    j.parent = static_cast<std::int32_t>(std::distance(skin.joints.begin(), result));
                }
            }
            dest.addFrame(frame);
        };

    //base frame
    if (m_animations.empty())
    {
        //animations need at least 2 frames
        createFrame();
        createFrame();

        //update the output so we have something to look at.
        cro::SkeletalAnim anim;
        anim.frameCount = 2;
        anim.name = "Default";
        dest.addAnimation(anim); //empty 1 frame anim
    }

    const auto animMatches = 
        [this, &parents, nodeIndex](const GltfImport::Anim& anim)
        {
            const auto parent = parents[nodeIndex];
            const auto r1 = std::find_if(anim.channels.cbegin(), anim.channels.cend(), 
                [parent](const GltfImport::AnimChannel c)
                {
                    return c.node == parent;
                });

            if (r1 != anim.channels.cend())
            {
                //LogI << "Anim mapped to parent" << std::endl;
                return true;
            }

            const auto r2 = std::find_if(anim.channels.cbegin(), anim.channels.cend(),
                [parent, &parents](const GltfImport::AnimChannel c)
                {
                    return parents[c.node] == parent;
                });

            if (r2 != anim.channels.cend())
            {
                //LogI << "Anim mapped to node parent" << std::endl;
                return true;
            }

            return false;
        };

    for (auto& anim : m_animations)
    {
        if (animMatches(anim))
        {
            cro::SkeletalAnim skelAnim;
            skelAnim.name = anim.name;
            skelAnim.startFrame = static_cast<std::uint32_t>(dest.getFrameCount());
            skelAnim.currentFrame = skelAnim.startFrame;

            //glTF doesn't use a fixed frame rate, rather it
            //supports poses at certain times. Ideally we should
            //adapt cro to this method, but for now we'll assume
            //a fixed frame rate and create series of samples
            //from which keyframes can be built.

            //the main problem with this approach is that, especially
            //at low sample rates, we may miss the actual keyframes
            //stored in the file. Higher samples rates, however,
            //cost more memory.

            //static constexpr float SampleRate = 20.f;
            const float FixedStep = 1.f / m_sampleRate;
            skelAnim.frameRate = m_sampleRate;

            while (anim.currentTime < anim.end)
            {
                //for each channel
                bool addFrame = false;
                for (const auto& channel : anim.channels)
                {
                    //get channel sampler
                    const auto& sampler = anim.samplers[channel.samplerIndex];
                    //TODO skip interpolation if type is 'STEP'
                    //TODO stop ignoring cubic spline and parse properly instead of interpolating

                    for (auto i = 0u; i < sampler.inputs.size() - 1; ++i)
                    {
                        //if current time lies between this sampler and next sampler
                        if ((anim.currentTime >= sampler.inputs[i])
                            && (anim.currentTime <= sampler.inputs[i + 1]))
                        {
                            //calculate an interpolated time and render results into
                            //node's transforms.
                            float t = (anim.currentTime - sampler.inputs[i]) / (sampler.inputs[i + 1] - sampler.inputs[i]);

                            if (channel.path == "translation")
                            {
                                glm::vec4 translation = glm::mix(sampler.outputs[i], sampler.outputs[i + 1], t);
                                sceneNodes[channel.node].translation = { translation.x, translation.y, translation.z };
                            }
                            else if (channel.path == "rotation")
                            {
                                glm::quat a = glm::quat(1.f, 0.f, 0.f, 0.f);
                                a.x = sampler.outputs[i].x;
                                a.y = sampler.outputs[i].y;
                                a.z = sampler.outputs[i].z;
                                a.w = sampler.outputs[i].w;

                                glm::quat b = glm::quat(1.f, 0.f, 0.f, 0.f);
                                b.x = sampler.outputs[i + 1].x;
                                b.y = sampler.outputs[i + 1].y;
                                b.z = sampler.outputs[i + 1].z;
                                b.w = sampler.outputs[i + 1].w;

                                glm::quat rot = glm::normalize(glm::slerp(a, b, t));
                                sceneNodes[channel.node].rotation = { rot.x, rot.y, rot.z, rot.w };
                            }
                            else if (channel.path == "scale")
                            {
                                glm::vec4 scale = glm::mix(sampler.outputs[i], sampler.outputs[i + 1], t);
                                sceneNodes[channel.node].scale = { scale.x, scale.y, scale.z };
                            }

                            addFrame = true;
                        }
                    }
                }

                if (addFrame)
                {
                    createFrame();
                    skelAnim.frameCount++;
                }
                anim.currentTime += FixedStep;
            }

            skelAnim.looped = true; //glTF doesn't have this property... 
            //TODO use the extras property to tag message triggers, looping etc?
            //or shall we make this part of the editor?

            //we won't get anything if the animation contains only one frame
            if (skelAnim.frameCount == 0)
            {
                createFrame();
                skelAnim.frameCount++;
            }

            dest.addAnimation(skelAnim);
        }
    }
}

/*
 * sRGB transform (C++)
 *
 * Copyright (c) 2017 Project Nayuki. (MIT License)
 * https://www.nayuki.io/page/srgb-transform-library
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy of
 * this software and associated documentation files (the "Software"), to deal in
 * the Software without restriction, including without limitation the rights to
 * use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
 * the Software, and to permit persons to whom the Software is furnished to do so,
 * subject to the following conditions:
 * - The above copyright notice and this permission notice shall be included in
 *   all copies or substantial portions of the Software.
 * - The Software is provided "as is", without warranty of any kind, express or
 *   implied, including but not limited to the warranties of merchantability,
 *   fitness for a particular purpose and noninfringement. In no event shall the
 *   authors or copyright holders be liable for any claim, damages or other
 *   liability, whether in an action of contract, tort or otherwise, arising from,
 *   out of or in connection with the Software or the use or other dealings in the
 *   Software.
 */

#include <cmath>
#include <array>

namespace
{
    static constexpr std::array SRGB_8BIT_TO_LINEAR_FLOAT =
    {
        0.0f, 3.03527e-4f, 6.07054e-4f, 9.10581e-4f,
        0.001214108f, 0.001517635f, 0.001821162f, 0.0021246888f,
        0.002428216f, 0.002731743f, 0.00303527f, 0.0033465358f,
        0.0036765074f, 0.004024717f, 0.004391442f, 0.0047769537f,
        0.005181517f, 0.005605392f, 0.0060488335f, 0.006512091f,
        0.0069954107f, 0.007499032f, 0.008023193f, 0.008568126f,
        0.009134059f, 0.009721218f, 0.010329823f, 0.010960095f,
        0.011612245f, 0.012286489f, 0.0129830325f, 0.013702083f,
        0.014443845f, 0.015208516f, 0.015996294f, 0.016807377f,
        0.017641956f, 0.018500222f, 0.019382363f, 0.020288564f,
        0.021219011f, 0.022173885f, 0.023153368f, 0.024157634f,
        0.025186861f, 0.026241222f, 0.027320893f, 0.02842604f,
        0.029556835f, 0.030713445f, 0.031896032f, 0.033104766f,
        0.034339808f, 0.035601314f, 0.036889452f, 0.038204372f,
        0.039546236f, 0.0409152f, 0.04231141f, 0.04373503f,
        0.045186203f, 0.046665087f, 0.048171826f, 0.049706567f,
        0.051269464f, 0.05286065f, 0.05448028f, 0.056128494f,
        0.057805438f, 0.059511244f, 0.06124606f, 0.06301002f,
        0.06480327f, 0.066625945f, 0.068478175f, 0.0703601f,
        0.07227185f, 0.07421357f, 0.07618539f, 0.07818743f,
        0.08021983f, 0.082282715f, 0.084376216f, 0.086500466f,
        0.08865559f, 0.09084172f, 0.093058966f, 0.09530747f,
        0.097587354f, 0.09989873f, 0.10224174f, 0.10461649f,
        0.107023105f, 0.10946172f, 0.111932434f, 0.11443538f,
        0.11697067f, 0.119538434f, 0.122138776f, 0.12477182f,
        0.12743768f, 0.13013647f, 0.13286832f, 0.13563333f,
        0.13843162f, 0.14126329f, 0.14412847f, 0.14702727f,
        0.14995979f, 0.15292616f, 0.15592647f, 0.15896083f,
        0.16202939f, 0.1651322f, 0.1682694f, 0.17144111f,
        0.1746474f, 0.17788842f, 0.18116425f, 0.18447499f,
        0.18782078f, 0.19120169f, 0.19461784f, 0.19806932f,
        0.20155625f, 0.20507874f, 0.20863687f, 0.21223076f,
        0.21586053f, 0.21952623f, 0.22322798f, 0.2269659f,
        0.23074007f, 0.23455061f, 0.2383976f, 0.24228115f,
        0.24620135f, 0.2501583f, 0.25415212f, 0.25818288f,
        0.2622507f, 0.26635563f, 0.27049783f, 0.27467734f,
        0.2788943f, 0.28314877f, 0.28744087f, 0.29177067f,
        0.2961383f, 0.3005438f, 0.30498734f, 0.30946895f,
        0.31398875f, 0.3185468f, 0.32314324f, 0.32777813f,
        0.33245155f, 0.33716366f, 0.34191445f, 0.3467041f,
        0.35153264f, 0.35640016f, 0.36130682f, 0.36625263f,
        0.3712377f, 0.37626216f, 0.38132605f, 0.38642946f,
        0.3915725f, 0.39675525f, 0.4019778f, 0.40724024f,
        0.41254264f, 0.4178851f, 0.4232677f, 0.42869052f,
        0.43415368f, 0.4396572f, 0.44520122f, 0.45078582f,
        0.45641103f, 0.46207702f, 0.4677838f, 0.4735315f,
        0.4793202f, 0.48514995f, 0.4910209f, 0.496933f,
        0.5028865f, 0.50888133f, 0.5149177f, 0.5209956f,
        0.52711517f, 0.53327644f, 0.5394795f, 0.5457245f,
        0.55201143f, 0.55834043f, 0.5647115f, 0.57112485f,
        0.57758045f, 0.58407843f, 0.59061885f, 0.5972018f,
        0.60382736f, 0.61049557f, 0.6172066f, 0.62396044f,
        0.63075715f, 0.6375969f, 0.6444797f, 0.65140563f,
        0.65837485f, 0.66538733f, 0.67244315f, 0.6795425f,
        0.6866853f, 0.6938718f, 0.7011019f, 0.7083758f,
        0.71569353f, 0.7230551f, 0.73046076f, 0.73791045f,
        0.74540424f, 0.7529422f, 0.7605245f, 0.76815116f,
        0.7758222f, 0.7835378f, 0.791298f, 0.7991027f,
        0.8069523f, 0.8148466f, 0.82278574f, 0.8307699f,
        0.838799f, 0.8468732f, 0.8549926f, 0.8631572f,
        0.8713671f, 0.8796224f, 0.8879231f, 0.8962694f,
        0.9046612f, 0.91309863f, 0.92158186f, 0.9301109f,
        0.9386857f, 0.9473065f, 0.9559733f, 0.9646863f,
        0.9734453f, 0.9822506f, 0.9911021f, 1.0f,
    };


    static constexpr std::array SRGB_8BIT_TO_LINEAR_DOUBLE =
    {
        0.0, 3.035269835488375e-4, 6.07053967097675e-4, 9.105809506465125e-4,
        0.00121410793419535, 0.0015176349177441874, 0.001821161901293025, 0.0021246888848418626,
        0.0024282158683907, 0.0027317428519395373, 0.003035269835488375, 0.003346535763899161,
        0.003676507324047436, 0.004024717018496307, 0.004391442037410293, 0.004776953480693729,
        0.005181516702338386, 0.005605391624202723, 0.006048833022857054, 0.006512090792594475,
        0.006995410187265387, 0.007499032043226175, 0.008023192985384994, 0.008568125618069307,
        0.009134058702220787, 0.00972121732023785, 0.010329823029626936, 0.010960094006488246,
        0.011612245179743885, 0.012286488356915872, 0.012983032342173012, 0.013702083047289686,
        0.014443843596092545, 0.01520851442291271, 0.01599629336550963, 0.016807375752887384,
        0.017641954488384078, 0.018500220128379697, 0.019382360956935723, 0.0202885630566524,
        0.021219010376003555, 0.022173884793387385, 0.02315336617811041, 0.024157632448504756,
        0.02518685962736163, 0.026241221894849898, 0.027320891639074894, 0.028426039504420793,
        0.0295568344378088, 0.030713443732993635, 0.03189603307301153, 0.033104766570885055,
        0.03433980680868217, 0.03560131487502034, 0.03688945040110004, 0.0382043715953465,
        0.03954623527673284, 0.04091519690685319, 0.042311410620809675, 0.043735029256973465,
        0.04518620438567554, 0.046665086336880095, 0.04817182422688942, 0.04970656598412723,
        0.05126945837404324, 0.052860647023180246, 0.05448027644244237, 0.05612849004960009,
        0.05780543019106723, 0.0595112381629812, 0.06124605423161761, 0.06301001765316767,
        0.06480326669290577, 0.06662593864377289, 0.06847816984440017, 0.07036009569659588,
        0.07227185068231748, 0.07421356838014963, 0.07618538148130785, 0.07818742180518633,
        0.08021982031446832, 0.0822827071298148, 0.08437621154414882, 0.08650046203654976,
        0.08865558628577294, 0.09084171118340768, 0.09305896284668745, 0.0953074666309647,
        0.09758734714186246, 0.09989872824711389, 0.10224173308810132, 0.10461648409110419,
        0.10702310297826761, 0.10946171077829933, 0.1119324278369056, 0.11443537382697373,
        0.11697066775851084, 0.11953842798834562, 0.12213877222960187, 0.12477181756095049,
        0.12743768043564743, 0.1301364766903643, 0.13286832155381798, 0.13563332965520566,
        0.13843161503245183, 0.14126329114027164, 0.14412847085805777, 0.14702726649759498,
        0.14995978981060856, 0.15292615199615017, 0.1559264637078274, 0.1589608350608804,
        0.162029375639111, 0.1651321945016676, 0.16826940018969075, 0.1714411007328226,
        0.17464740365558504, 0.17788841598362912, 0.18116424424986022, 0.184474994500441,
        0.18782077230067787, 0.19120168274079138, 0.1946178304415758, 0.19806931955994886,
        0.20155625379439707, 0.20507873639031693, 0.20863687014525575, 0.21223075741405523,
        0.21586050011389926, 0.2195261997292692, 0.2232279573168085, 0.22696587351009836,
        0.23074004852434915, 0.23455058216100522, 0.238397573812271, 0.24228112246555486,
        0.24620132670783548, 0.25015828472995344, 0.25415209433082675, 0.2581828529215958,
        0.26225065752969623, 0.26635560480286247, 0.2704977910130658, 0.27467731206038465,
        0.2788942634768104, 0.2831487404299921, 0.2874408377269175, 0.29177064981753587,
        0.2961382707983211, 0.3005437944157765, 0.3049873140698863, 0.30946892281750854,
        0.31398871337571754, 0.31854677812509186, 0.32314320911295075, 0.3277780980565422,
        0.33245153634617935, 0.33716361504833037, 0.3419144249086609, 0.3467040563550296,
        0.35153259950043936, 0.3564001441459435, 0.3613067797835095, 0.3662525955988395,
        0.3712376804741491, 0.3762621229909065, 0.38132601143253014, 0.386429433787049,
        0.39157247774972326, 0.39675523072562685, 0.4019777798321958, 0.4072402119017367,
        0.41254261348390375, 0.4178850708481375, 0.4232676699860717, 0.4286904966139066,
        0.43415363617474895, 0.4396571738409188, 0.44520119451622786, 0.45078578283822346,
        0.45641102318040466, 0.4620769996544071, 0.467783796112159, 0.47353149614800955,
        0.4793201831008268, 0.4851499400560704, 0.4910208498478356, 0.4969329950608704,
        0.5028864580325687, 0.5088813208549338, 0.5149176653765214, 0.5209955732043543,
        0.5271151257058131, 0.5332764040105052, 0.5394794890121072, 0.5457244613701866,
        0.5520114015120001, 0.5583403896342679, 0.5647115057049292, 0.5711248294648731,
        0.5775804404296506, 0.5840784178911641, 0.5906188409193369, 0.5972017883637634,
        0.6038273388553378, 0.6104955708078648, 0.6172065624196511, 0.6239603916750761,
        0.6307571363461468, 0.6375968739940326, 0.6444796819705821, 0.6514056374198242,
        0.6583748172794485, 0.665387298282272, 0.6724431569576875, 0.6795424696330938,
        0.6866853124353135, 0.6938717612919899, 0.7011018919329731, 0.7083757798916868,
        0.7156935005064807, 0.7230551289219693, 0.7304607400903537, 0.7379104087727308,
        0.7454042095403874, 0.7529422167760779, 0.7605245046752924, 0.768151147247507,
        0.7758222183174236, 0.7835377915261935, 0.7912979403326302, 0.799102738014409,
        0.8069522576692516, 0.8148465722161012, 0.8227857543962835, 0.8307698767746546,
        0.83879901174074, 0.846873231509858, 0.8549926081242338, 0.8631572134541023,
        0.8713671191987972, 0.8796223968878317, 0.8879231178819663, 0.8962693533742664,
        0.9046611743911496, 0.9130986517934192, 0.9215818562772946, 0.9301108583754237,
        0.938685728457888, 0.9473065367331999, 0.9559733532492861, 0.9646862478944651,
        0.9734452903984125, 0.9822505503331171, 0.9911020971138298, 1.0,
    };
}


/*---- sRGB values to linear intensities ----*/

float srgb::srgbToLinear(float x)
{
    if (x <= 0.0f)
    {
        return 0.0f;
    }
    else if (x >= 1.0f)
    {
        return 1.0f;
    }
    else if (x < 0.04045f)
    {
        return x / 12.92f;
    }

    return std::pow((x + 0.055f) / 1.055f, 2.4f);
}

double srgb::srgbToLinear(double x)
{
    if (x <= 0.0)
    {
        return 0.0;
    }
    else if (x >= 1.0)
    {
        return 1.0;
    }
    else if (x < 0.04045)
    {
        return x / 12.92;
    }

    return std::pow((x + 0.055) / 1.055, 2.4);
}


/*---- Linear intensities to sRGB values ----*/

float srgb::linearToSrgb(float x)
{
    if (x <= 0.0f)
    {
        return 0.0f;
    }
    else if (x >= 1.0f)
    {
        return 1.0f;
    }
    else if (x < 0.0031308f)
    {
        return x * 12.92f;
    }

    return std::pow(x, 1.0f / 2.4f) * 1.055f - 0.055f;
}

double srgb::linearToSrgb(double x)
{
    if (x <= 0.0)
    {
        return 0.0;
    }
    else if (x >= 1.0)
    {
        return 1.0;
    }
    else if (x < 0.0031308)
    {
        return x * 12.92;
    }

    return std::pow(x, 1.0 / 2.4) * 1.055 - 0.055;
}

std::uint8_t srgb::linearToSrgb8bit(float x)
{
    if (x <= 0.0)
    {
        return 0;
    }
    if (x >= 1.0)
    {
        return 255;
    }

    const float* TABLE = SRGB_8BIT_TO_LINEAR_FLOAT.data();
    std::uint8_t y = 0;

    for (std::uint8_t i = 128u; i != 0; i >>= 1)
    {
        if (TABLE[y + i] <= x)
        {
            y += i;
        }
    }
    if (x - TABLE[y] <= TABLE[y + 1] - x)
    {
        return y;
    }

    return y + 1;
}

std::uint8_t srgb::linearToSrgb8bit(double x)
{
    if (x <= 0.0)
    {
        return 0;
    }
    if (x >= 1.0)
    {
        return 255;
    }

    const double* TABLE = SRGB_8BIT_TO_LINEAR_DOUBLE.data();
    std::uint8_t y = 0;

    for (std::uint8_t i = 128u; i != 0; i >>= 1)
    {
        if (TABLE[y + i] <= x)
        {
            y += i;
        }
    }
    if (x - TABLE[y] <= TABLE[y + 1] - x)
    {
        return y;
    }

    return y + 1;
}