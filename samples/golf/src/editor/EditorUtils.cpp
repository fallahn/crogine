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

void prepareModelAnimation(const cro::Skeleton& skeleton, cro::Detail::ModelBinary::BinaryDataCollection& destCollection, ModelMetaData& md)
{
    //update the main header with the beginning of the skel data
    md.modelHeader.skeletonOffset = md.meshHeader.indexArrayOffset
                                    + static_cast<std::uint32_t>(md.indexData.size() * sizeof(std::uint32_t));

    md.skelHeader = skeleton;

    for (const auto& anim : skeleton.getAnimations())
    {
        md.animations.emplace_back(anim);
    }

    const auto& notifications = skeleton.getNotifications();
    for (auto i = 0u; i < notifications.size(); ++i)
    {
        if (!notifications[i].empty())
        {
            for (auto j = 0u; j < notifications[i].size(); ++j)
            {
                auto& n = md.notifications.emplace_back(i, notifications[i][j].jointID, notifications[i][j].userID);
                auto len = std::min(cro::Attachment::MaxNameLength, notifications[i][j].name.size());
                std::memcpy(n.name, notifications[i][j].name.c_str(), len);
                n.name[len] = 0;
            }
        }
    }

    for (const auto& attachment : skeleton.getAttachments())
    {
        md.attachments.emplace_back(attachment);
    }

    const auto& ibp = skeleton.getInverseBindPose();
    CRO_ASSERT(!ibp.empty(), "inverse bind pose data is missing");
    md.inverseBindPose.resize(ibp.size() * 16);
    std::memcpy(md.inverseBindPose.data(), ibp.data(), sizeof(float) * md.inverseBindPose.size());


    destCollection.skeletonHeader = &md.skelHeader;
    destCollection.frames = skeleton.getFrames();
    destCollection.animations = md.animations;
    destCollection.notifications = md.notifications;
    destCollection.attachments = md.attachments;
    destCollection.inverseBindPose = md.inverseBindPose;
}