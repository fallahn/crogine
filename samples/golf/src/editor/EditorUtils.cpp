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

#include "EditorUtils.hpp"

cro::Detail::ModelBinary::BinaryDataCollection prepareModelBinary(const cro::GltfImport::ImportResult& src, ModelMetaData& md)
{
    md.modelHeader.meshOffset = sizeof(cro::Detail::ModelBinary::HeaderV2);
    md.modelHeader.primitiveType = src.primitiveType;

    for (const auto& i : src.indices)
    {
        md.indexSizes.push_back(static_cast<std::uint32_t>(i.size()));
        md.indexData.insert(md.indexData.end(), i.begin(), i.end());
    }

    md.meshHeader.flags = src.attributeFlags;
    md.meshHeader.indexArrayCount = static_cast<std::uint16_t>(md.indexSizes.size());
    md.meshHeader.indexArrayOffset = md.modelHeader.meshOffset
        + static_cast<std::uint32_t>(sizeof(cro::Detail::ModelBinary::MeshHeader)
            + (md.indexSizes.size() * sizeof(std::uint32_t))
            + (src.vertexData.size() * sizeof(float)));

    cro::Detail::ModelBinary::BinaryDataCollection data;
    data.header = &md.modelHeader;
    data.meshHeader = &md.meshHeader;
    data.vertexData = src.vertexData;
    data.indexData = md.indexData;
    data.indexSizes = md.indexSizes;



    return data;
}