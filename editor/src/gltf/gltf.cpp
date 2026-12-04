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

#include "../ModelState.hpp"
#include "../UIConsts.hpp"

#include <crogine/detail/glm/gtc/type_ptr.hpp>
#include <crogine/detail/glm/gtc/matrix_inverse.hpp>
#include <crogine/detail/glm/gtx/quaternion.hpp>
#include <crogine/detail/glm/gtx/matrix_decompose.hpp>

#include <crogine/graphics/MeshBuilder.hpp>
#include <crogine/detail/OpenGL.hpp>
#include <crogine/gui/Gui.hpp>

#include <crogine/graphics/MeshData.hpp>

#include <crogine/util/Matrix.hpp>

#include <string>
#include <cstring>

namespace
{
    float sampleRate = 15.f;
    bool convertVertexColourspace = true;
    bool skipSecondUV = true;
}

void ModelState::showGLTFBrowser()
{
    std::int32_t ID = 2000;
    const std::function<void(std::int32_t, const std::vector<tf::Node>&)> drawNode
        = [&](std::int32_t idx, const std::vector<tf::Node>& nodes)
    {
        const auto& node = nodes[idx];
        if (node.mesh > -1)
        {
            std::string label = node.name + "##";
            std::string IDString = std::to_string(ID++);
            label += IDString;

            ImGui::SetNextItemOpen(ID == 2001, ImGuiCond_Once);
            if (ImGui::TreeNode(label.c_str()))
            {
                static bool importAnim = false;
                if (node.skin > -1)
                {
                    auto boxLabel = "Import Animation##" + IDString;
                    ImGui::Checkbox(boxLabel.c_str(), &importAnim);

                    if (importAnim)
                    {
                        ImGui::PushItemWidth(100.f);
                        if (ImGui::InputFloat("Resample Rate", &sampleRate, 1.f, 5.f, "%.1f"))
                        {
                            m_gltfImport.setAnimationSampleRate(std::min(60.f, std::max(2.f, sampleRate)));
                            sampleRate = m_gltfImport.getAnimationSampleRate();
                        }
                        ImGui::PopItemWidth();
                        ImGui::SameLine();
                        uiConst::showToolTip("Number of keyframes per second to resample the animation.\nLower values create smaller model files but may lose detail.\n15-20 is usually reasonable.");
                    }
                    ImGui::Separator();
                }
                else
                {
                    importAnim = false;
                }
                ImGui::PushStyleColor(ImGuiCol_Text, { 1.f, 0.f ,0.f, 1.f });
                ImGui::Text("UNCHECK this when importing from Blender > 3.2!!");
                ImGui::PopStyleColor();
                if (ImGui::Checkbox("Convert Vertex Colourspace", &convertVertexColourspace))
                {
                    m_gltfImport.setConvertColourspace(convertVertexColourspace);
                }
                ImGui::SameLine();
                uiConst::showToolTip("Converts incoming vertex colour data from sRGB to linear space.\nUseful if you have data rather than colour information stored in the vertex colour channel");

                if (ImGui::Checkbox("Skip UV1", &skipSecondUV))
                {
                    m_gltfImport.setSkipSecondUV(skipSecondUV);
                }
                ImGui::SameLine();
                uiConst::showToolTip("Only import the first UV channel (if it exists)");

                auto buttonLabel = "Import##" + IDString;
                if (ImGui::Button(buttonLabel.c_str()))
                {
                    //import the node
                    cro::GltfImport::ImportResult result;
                    const auto success = m_gltfImport.parseGLTFNode(idx, importAnim, result);

                    if (success)
                    {
                        CMFHeader header;
                        header.flags = result.attributeFlags;
                        header.animated = importAnim;
                        updateImportNode(header, result.vertexData, result.indices, result.primitiveType);

                        //do this afterwards as the ActiveModel is invalid until after updateImportNode()
                        if (importAnim)
                        {
                            //load animations if selected
                            m_gltfImport.parseGLTFAnimations(idx);
                            m_gltfImport.parseGLTFSkin(idx, m_entities[EntityID::ActiveModel].addComponent<cro::Skeleton>());
                            buildSkeleton(); //for display
                        }
                    }

                    m_gltfImport.closeFile();
                    m_browseGLTF = false;
                    ImGui::CloseCurrentPopup();
                }

                for (const auto& child : node.children)
                {
                    drawNode(child, nodes);
                }
                ImGui::TreePop();
            }
        }
    };

    //ImGui::ShowDemoWindow();
    ImGui::OpenPopup("Scene Browser");
    if (ImGui::BeginPopupModal("Scene Browser", &m_browseGLTF, ImGuiWindowFlags_AlwaysAutoResize))
    {
        const auto& nodes = m_gltfImport.getNodes();
        for (auto i = 0u; i < nodes.size(); ++i)
        {
            drawNode(static_cast<std::int32_t>(i), nodes);
        }

        ImGui::NewLine();
        if (ImGui::Button("Cancel", ImVec2(120, 0)))
        {
            m_gltfImport.closeFile();
            m_browseGLTF = false;
            ImGui::CloseCurrentPopup(); 
        }
        ImGui::EndPopup();
    }
}