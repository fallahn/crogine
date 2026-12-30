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
#include <crogine/graphics/BoundingBox.hpp>

#include <filesystem>
#include <memory>

namespace tf = tinygltf;

namespace cro
{
    class Skeleton;

    /*!
    \brief Class for reading gtlf binary files and importing models from compatible nodes.
    Usage:
    First load a gltf file with openFromFile(). If this is successful the entire gltf scene
    will have been loaded into memory. Note that these can be quite large!
    Use getNodes() to retreive a list of gltf nodes in the scene. This returns all nodes
    supported by tinygltf, but note that the importer only supports a subset of nodes,
    specifically those with meshes, skins and skeletal data.
    After having inspected the nodes pass the index of the node in the list which you want
    to convert to parseGLTFNode(). Optionally then pass the index to parseGLTFAnimations()
    then parseGLTFSkin() respectively. Note that this has to be done in the correct order
    and only if the previous step returned successful!
    The data in GltfImport::ImportResult can be uploaded to the MeshData of a Model component,
    created with attribut flags and primitive type also returned in the result.
    Any animation data is applied to the given Skeleton component, which should be assigned to
    the same entity as the Model component containing the vertex data.
    Finally the ModelBinary writer can be used to write the completed entity to a new model file.
    */
    class CRO_EXPORT_API GltfImport final
    {
    public:
        /*!
        \brief Default constructor
        */
        GltfImport();


        /*!
        \brief Pass an instance of this to parseGLTFNode()
        If successful this will contain the unoptimised vertex data
        imported from the model node, along with the primitive type
        and attribute flags which can be used to fill cro::MeshData
        and be applied to a Model component.
        */
        struct ImportResult final
        {
            cro::Box aabb;

            std::vector<float> vertexData;
            std::vector<std::vector<std::uint32_t>> indices;
            std::uint32_t primitiveType = 0;
            std::uint16_t attributeFlags = 0;
            std::uint16_t vertexStride = 0; //number of *floats* per vertex - ie the stride of the vertex data array

            //TODO this is somewhat naive - though the
            //binary format stores this as raw data then
            //converts it to a more optimised format when
            //the model is loaded. Chances are the gltf
            //is *already* optimised and we're double converting
            //here for no reason other than making bloated binaries...
            //ALSO we should be allowing for multiple primitive types
            //for each sub-mesh
        };


        /*!
        \brief Opens a glTF file from disk. Note that this does not support
        paths mounted with cro::IOStream.
        \param path A std::filesystem::path to a *.glb binary file on disk
        This only opens the glTF file and reports if it is
        valid. The application then needs to browse the node
        tree and decide which ones to import into a model binary
        \returns true if opening the file was successful, else false and logs
        any warnings or errors to the console.
        */        
        bool openFromFile(const std::filesystem::path& path);


        /*!
        \brief Closes any open glTF file and frees its memory.
        This is automatically done when openFromFile() is called, but can
        be used to manually tidy up any large glTF scenes if they are open.
        */
        void closeFile() { m_GLTFLoader.reset(); m_GLTFScene = {}; }


        /*!
        \brief Sets the animation sample rate used when parseGLTFAnimations() is called.
        \param rate The frequency at which the imported animation should be sampled.

        glTF files use keyframes for animations which should be interpolated on playback,
        however crogine more crudely uses a fixed rate of keyframes, so the glTF must be
        resampled on import. The samplerate specifies how many times per second the animation
        should create keyframes.
        By default the value is 15, which is usually sufficient. Lower sample rates are possible
        though imported frames may fall between the sames and get lost. On the other hand
        increasing the sample rate (up to 60Hz maximum) will ensure all data is imported at the
        expense of very large animation files.
        */
        void setAnimationSampleRate(float rate) { m_sampleRate = std::clamp(rate, 1.f, 60.f); }


        /*!
        \brief Tells the importer to ignore all but the first UV channel.
        \param skip Set this to true to skip all but the first UV channel.
        This should be set before calling parseGLTFNode(). Default value is true.
        */
        void setSkipSecondUV(bool skip) { m_skipSecondUV = skip; }


        /*!
        \brief Tells the importer to convert any data on the model's vertex colour channel
        from sRGB to linear.
        \param convert Set this to true to convert when parsing, else set it to false. Default true.
        For example Blender will automatically encode vertex colour
        data as sRGB. If this channel is being use to store linear values for other data then
        this should be set to true before calling parseGLTFNode();
        */
        void setConvertColourspace(bool convert) { m_convertVertexColourspace = convert; }


        /*!
        \brief Returns the current animation sample rate
        \see setAnimationSampleRate()
        */
        float getAnimationSampleRate() const { return m_sampleRate; }


        /*!
        \brief Returns the current setting for skipping subsequent UV channels
        \see setSkipSecondUV()
        */
        bool getSkipSecondUV() const { return m_skipSecondUV; }


        /*!
        \brief Returns the current setting for converting colourspace on import
        \see setConvertColourspace()
        */
        bool getConvertColourspace() const { return m_convertVertexColourspace; }


        /*!
        \brief Returns the list of nodes imported into this class when calling openFromFile()
        This can be traversed to examine the contents of the gltf scene, and discover the
        indices of nodes to import.
        */
        const std::vector<tf::Node>& getNodes() const { return m_GLTFScene.nodes; }

        
        /*!
        \brief Returns the number of submeshes on the node at the given index.
        Returns 0 if node index is out of range, the node has no mesh data or
        if no glTF file has been opened.
        */
        std::uint32_t getSubmeshCount(std::uint32_t nodeIndex) const;


        /*!
        \brief Attempts to parse a node in the loaded scene at the given index.
        \param nodeIndex The index into the node list (returned by getNodes()) which to parse
        \param importAnims If this is true then any animation data found on the node is also
        imported. This will also need to be parsed with parseGLTFAnimations()
        \param output An instance of ImportResult which is filled with vertex data that can
        be uploaded to a MeshData object for rendering with cro::Model
        \returns true if the node was successfully parsed and the output struct was filled
        \see ImportResult


        Note that to use any animations then this fuction must first be called with importAnims
        set to true AND return successfully. The the same node index must be passed to parseGLTFAniamtions()
        */
        bool parseGLTFNode(std::int32_t nodeIndex, bool importAnims, ImportResult& output);


        /*!
        \brief Call this after parseGLTFNode() has been called with importAnims set to true.
        This will prepare the animation data in the glTF file ready for use with parseGLTFSkin()
        \returns true on succes else false if the animation data is empty
        */
        bool parseGLTFAnimations();


        /*!
        \brief Uses successfully parsed animation data to create the skeletal information
        for a cro::Skeleton component.
        \param nodeIndex The index of the node from which to retreive skin data. Note that
        this should be the same index used in a successful call to parseGLTFNode().
        \param destination A reference to a cro::Skeleton component to receive the animation data.
        Assuming a successful call to parseGLTFAnimations() (and hence previously parseGLTFNode())
        this function can be called with the same node index, passing in a reference
        to a cro::Skeleton component which will recieve the skin and animation data from the node.
        */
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
            //this is the names of the nodes targetted
            //by the channels in this animation - so by
            //searching this list when parsing the skin
            //we can map a particular animation to it if
            //the skin name appears in this list.
            std::vector<std::string> skinNames;
            std::string name;
            std::vector<AnimSampler> samplers;
            std::vector<AnimChannel> channels;
            float start = std::numeric_limits<float>::max();
            float end = std::numeric_limits<float>::min();
            float currentTime = 0.f;
        };

        std::vector<Anim> m_animations;


        float m_sampleRate;
        bool m_skipSecondUV;
        bool m_convertVertexColourspace;
    };
}