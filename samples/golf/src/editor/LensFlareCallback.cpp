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

#include "EditorConsts.hpp"
#include "../golf/GameConsts.hpp"

#include <crogine/ecs/Scene.hpp>

#include <crogine/ecs/components/Callback.hpp>
#include <crogine/ecs/components/Camera.hpp>
#include <crogine/ecs/components/Drawable2D.hpp>
#include <crogine/ecs/components/Transform.hpp>

#include <crogine/detail/glm/gtx/norm.hpp>

void LensFlareCallback::operator()(cro::Entity e, float dt)
{
    const auto& data = e.getComponent<cro::Callback>().getUserData<LensFlareData>();
    if (!data.visible)
    {
        e.getComponent<cro::Transform>().setScale(glm::vec2(0.f));
        return;
    }
    e.getComponent<cro::Transform>().setScale(glm::vec2(1.f));


    const auto ndc = skyScene.getActiveCamera().getComponent<cro::Camera>().getActivePass().viewProjectionMatrix * glm::vec4(data.position, 1.f);
    const bool visible = (ndc.w > 0);

    auto& verts = e.getComponent<cro::Drawable2D>().getVertexData();
    verts.clear();

    static constexpr std::int32_t FlareCount = 3; //set the initial stride from sun to screen centre - total is more than this
    static constexpr std::int32_t MaxPoints = 6; //max number of quads - may be few if point count is clipped by screen

    if (visible)
    {
        glm::vec2 screenPos(ndc);
        screenPos /= ndc.w;
        const auto occluded = !ndcVisible(screenPos);

        if (!occluded)
        {
            const glm::vec2 OutputSize = data.targetSize / 2.f;
            const glm::vec2 QuadSize(48.f * (OutputSize.y / 480.f)); //assumes 640x480 is 1:1 scale

            auto depthUV = screenPos + glm::vec2(1.f);
            depthUV /= 2.f;

            glUseProgram(shaderID);
            glUniform2f(positionUniform, depthUV.x, depthUV.y);

            //use length of screenPos to calc brightness / set vert colour
            //TODO if refactoring this for main scene include the attenuation value.
            const float Brightness = (cro::Util::Easing::easeOutCubic(1.f - std::min(1.f, glm::length(screenPos))) * 0.15f) + 0.05f;
            cro::Colour c = cro::Colour(Brightness * 0.35f/* m_lensFlare.attenuation **/ , 1.f, 1.f, 1.f);
            std::int32_t i = 0;

            //create the quads
            const glm::vec2 Stride = screenPos / FlareCount;
            do
            {
                screenPos -= Stride;

                auto point = screenPos;
                const auto basePos = (point * OutputSize) + OutputSize;
                constexpr float uWidth = (1.f / MaxPoints);
                const float u = uWidth * i;

                auto r = c.getRed();
                r *= (((1.f - std::min(1.f, glm::length2(glm::vec2(screenPos)))) * 0.8f) + 0.2f);
                c.setRed(r);


                //store the centre point of the quad texture so we can scale it in the shader
                //for an abberation effect
                c.setGreen(std::clamp(u + (uWidth / 2.f), 0.f, 1.f));
                c.setBlue(0.5f);

                verts.emplace_back(glm::vec2(basePos.x - QuadSize.x, basePos.y + QuadSize.y), glm::vec2(u, 1.f), c);
                verts.emplace_back(basePos - QuadSize, glm::vec2(u, 0.f), c);
                verts.emplace_back(basePos + QuadSize, glm::vec2(u + uWidth, 1.f), c);

                verts.emplace_back(basePos + QuadSize, glm::vec2(u + uWidth, 1.f), c);
                verts.emplace_back(basePos - QuadSize, glm::vec2(u, 0.f), c);
                verts.emplace_back(glm::vec2(basePos.x + QuadSize.x, basePos.y - QuadSize.y), glm::vec2(u + uWidth, 0.f), c);
                i++;

            } while (ndcVisible(screenPos) && i < MaxPoints);

            if (!verts.empty())
            {
                e.getComponent<cro::Drawable2D>().updateLocalBounds();
            }

            //make sure we're still visible in free cam mode/hidden UI
            //TODO we need to consider this if we refactor this func to be used in the main game.
            /*const float depth = m_courseEnt.getComponent<cro::Transform>().getOrigin().z;
            e.getComponent<cro::Transform>().setOrigin({ 0.f, 0.f, depth });*/
        }
    }
}