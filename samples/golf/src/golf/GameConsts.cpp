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

#include "GameConsts.hpp"
#include "Social.hpp"
#include "CollisionMesh.hpp"
#include "Terrain.hpp"
#include "BallSystem.hpp"
#include "../editor/SkyboxModelSystem.hpp"

#include <crogine/detail/OpenGL.hpp>
#include <crogine/graphics/MeshData.hpp>
#include <crogine/graphics/MultiRenderTexture.hpp>
#include <crogine/graphics/Shader.hpp>

#include "../ErrorCheck.hpp"

#ifdef USE_GNS
#include "Input.hpp"
#endif

bool hasPSLayout(std::int32_t controllerID)
{
#ifdef USE_GNS
    //big picture mode means we have native controller handles so querying SteamInput is useless
    if (Social::isSteamdeck(false)) 
    {
        return Input::isPSController(cro::GameController::getSteamHandle(controllerID));  
    }
#endif
    return cro::GameController::hasPSLayout(controllerID);
}

void ControllerEffect::trigger(std::int32_t controllerID, std::int32_t effect)
{
    const bool isPS = cro::GameController::hasPSLayout(controllerID);

    switch (effect)
    {
    default: break;
    case ControllerEffect::Firework:
        if (isPS)
        {
            cro::GameController::rumbleStart(controllerID, (std::numeric_limits<std::uint16_t>::max() / 5) * 3, 0, 150);
        }
        else
        {
            cro::GameController::rumbleStart(controllerID, 10000, (std::numeric_limits<std::uint16_t>::max() / 5) * 2, 150);
        }
        break;
    case ControllerEffect::HIO:
        if (isPS)
        {
            cro::GameController::rumbleStart(controllerID, (std::numeric_limits<std::uint16_t>::max() / 5) * 4, 0, 1500);
        }
        else
        {
            cro::GameController::rumbleStart(controllerID, 8000, (std::numeric_limits<std::uint16_t>::max() / 5) / 2, 1500);
        }
        break;
    case ControllerEffect::Bounce:
        if (isPS)
        {
            cro::GameController::rumbleStart(controllerID, 1000, (std::numeric_limits<std::uint16_t>::max() / 5) * 3, 100);
        }
        else
        {
            cro::GameController::rumbleStart(controllerID, 6000, (std::numeric_limits<std::uint16_t>::max() / 5) * 1, 150);
        }
        break;
    }
}

void renderToNormalMap(const cro::Mesh::Data meshData, cro::Shader& normalShader, cro::MultiRenderTexture& normalMap)
{
    std::size_t normalOffset = 0;
    for (auto i = 0u; i < cro::Mesh::Attribute::Normal; ++i)
    {
        normalOffset += meshData.attributes[i].componentCount;
    }

    const auto& attribs = normalShader.getAttribMap();
    auto vaoCount = static_cast<std::int32_t>(meshData.submeshCount);

    std::vector<std::uint32_t> vaos(vaoCount);
    glCheck(glGenVertexArrays(vaoCount, vaos.data()));

    for (auto i = 0u; i < vaos.size(); ++i)
    {
        //oh boy are these some ugly casts
        glCheck(glBindVertexArray(vaos[i]));
        glCheck(glBindBuffer(GL_ARRAY_BUFFER, meshData.vboAllocation.bufferID));

        glCheck(glEnableVertexAttribArray(attribs[cro::Mesh::Attribute::Position]));
        glCheck(glVertexAttribPointer(attribs[cro::Mesh::Attribute::Position], 3,
            GL_FLOAT, GL_FALSE,
            static_cast<std::int32_t>(meshData.vertexSize),
            reinterpret_cast<void*>(meshData.vboAllocation.offset)));


        glCheck(glEnableVertexAttribArray(attribs[cro::Mesh::Attribute::Normal]));
        glCheck(glVertexAttribPointer(attribs[cro::Mesh::Attribute::Normal], 3,
            meshData.attributes[cro::Mesh::Attribute::Normal].glType,
            meshData.attributes[cro::Mesh::Attribute::Normal].glNormalised,
            static_cast<std::int32_t>(meshData.vertexSize),
            (void*)(meshData.vboAllocation.offset + (normalOffset * sizeof(float)))));

        glCheck(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, meshData.indexData[i].iboAllocation.bufferID));
    }

    glCheck(glUseProgram(normalShader.getGLHandle()));
    glCheck(glDisable(GL_CULL_FACE));


    //clear the alpha to 0 so unrendered areas have zero height
    //then the heightmap image can be compared and highest value used
    static const cro::Colour ClearColour(0x7f7fff00);
    //static const cro::Colour ClearColour(0x7f7fffff);
    normalMap.clear(ClearColour);
    for (auto i = 0u; i < vaos.size(); ++i)
    {
        glCheck(glBindVertexArray(vaos[i]));
        glCheck(glDrawElements(meshData.indexData[i].primitiveType,
            meshData.indexData[i].indexCount, meshData.indexData[i].format,
            reinterpret_cast<void*>(meshData.indexData[i].iboAllocation.offset)));
    }
    normalMap.display();

    glCheck(glBindVertexArray(0));
    glCheck(glDeleteVertexArrays(vaoCount, vaos.data()));
}

std::vector<cro::Vertex2D> getStrokeIndicatorVerts(bool decimated)
{
    auto endColour = TextGoldColour;
    endColour.setAlpha(0.f);
    const cro::Colour Grey(0.419f, 0.435f, 0.447f);

    if (decimated)
    {
        static constexpr std::array Offsets =
        {
            0.0001f, 0.0002f, 0.0004f, 0.0008f
        };

        return
        {
            //gold
            cro::Vertex2D(glm::vec2(0.f, 0.5f), TextGoldColour),
            cro::Vertex2D(glm::vec2(0.f, -0.5f), TextGoldColour),


            //05 - 0.045 0.055
            cro::Vertex2D(glm::vec2(0.045f - Offsets[3], 0.5f), TextGoldColour),
            cro::Vertex2D(glm::vec2(0.045f - Offsets[3], -0.5f), TextGoldColour),

            cro::Vertex2D(glm::vec2(0.045f - Offsets[3], 0.5f), LeaderboardTextDark),
            cro::Vertex2D(glm::vec2(0.045f - Offsets[3], -0.5f), LeaderboardTextDark),

            cro::Vertex2D(glm::vec2(0.055f - Offsets[3], 0.5f), LeaderboardTextDark),
            cro::Vertex2D(glm::vec2(0.055f - Offsets[3], -0.5f), LeaderboardTextDark),

            cro::Vertex2D(glm::vec2(0.055f - Offsets[3], 0.5f), TextGoldColour),
            cro::Vertex2D(glm::vec2(0.055f - Offsets[3], -0.5f), TextGoldColour),


            //1 - 0.095 0.105
            cro::Vertex2D(glm::vec2(0.095f - Offsets[2], 0.5f), TextGoldColour),
            cro::Vertex2D(glm::vec2(0.095f - Offsets[2], -0.5f), TextGoldColour),

            cro::Vertex2D(glm::vec2(0.095f - Offsets[2], 0.5f), Grey),
            cro::Vertex2D(glm::vec2(0.095f - Offsets[2], -0.5f), Grey),

            cro::Vertex2D(glm::vec2(0.105f - Offsets[2], 0.5f), Grey),
            cro::Vertex2D(glm::vec2(0.105f - Offsets[2], -0.5f), Grey),

            cro::Vertex2D(glm::vec2(0.105f - Offsets[2], 0.5f), TextGoldColour),
            cro::Vertex2D(glm::vec2(0.105f - Offsets[2], -0.5f), TextGoldColour),


            //15 - 0.145 0.155
            cro::Vertex2D(glm::vec2(0.145f - Offsets[1], 0.5f), TextGoldColour),
            cro::Vertex2D(glm::vec2(0.145f - Offsets[1], -0.5f), TextGoldColour),

            cro::Vertex2D(glm::vec2(0.145f - Offsets[1], 0.5f), LeaderboardTextDark),
            cro::Vertex2D(glm::vec2(0.145f - Offsets[1], -0.5f), LeaderboardTextDark),

            cro::Vertex2D(glm::vec2(0.155f - Offsets[1], 0.5f), LeaderboardTextDark),
            cro::Vertex2D(glm::vec2(0.155f - Offsets[1], -0.5f), LeaderboardTextDark),

            cro::Vertex2D(glm::vec2(0.155f - Offsets[1], 0.5f), TextGoldColour),
            cro::Vertex2D(glm::vec2(0.155f - Offsets[1], -0.5f), TextGoldColour),


            //2 - 0.195 0.205
            cro::Vertex2D(glm::vec2(0.195f - Offsets[0], 0.5f), TextGoldColour),
            cro::Vertex2D(glm::vec2(0.195f - Offsets[0], -0.5f), TextGoldColour),

            cro::Vertex2D(glm::vec2(0.195f - Offsets[0], 0.5f), Grey),
            cro::Vertex2D(glm::vec2(0.195f - Offsets[0], -0.5f), Grey),

            cro::Vertex2D(glm::vec2(0.205f - Offsets[0], 0.5f), Grey),
            cro::Vertex2D(glm::vec2(0.205f - Offsets[0], -0.5f), Grey),

            cro::Vertex2D(glm::vec2(0.205f - Offsets[0], 0.5f), TextGoldColour),
            cro::Vertex2D(glm::vec2(0.205f - Offsets[0], -0.5f), TextGoldColour),



            //25 - 0.245 0.255
            cro::Vertex2D(glm::vec2(0.245f, 0.5f), TextGoldColour),
            cro::Vertex2D(glm::vec2(0.245f, -0.5f), TextGoldColour),

            cro::Vertex2D(glm::vec2(0.245f, 0.5f), /*LeaderboardTextDark*/TextHighlightColour),
            cro::Vertex2D(glm::vec2(0.245f, -0.5f), /*LeaderboardTextDark*/TextHighlightColour),

            cro::Vertex2D(glm::vec2(0.255f, 0.5f), /*LeaderboardTextDark*/TextHighlightColour),
            cro::Vertex2D(glm::vec2(0.255f, -0.5f), /*LeaderboardTextDark*/TextHighlightColour),

            cro::Vertex2D(glm::vec2(0.255f, 0.5f), TextGoldColour),
            cro::Vertex2D(glm::vec2(0.255f, -0.5f), TextGoldColour),


            //3 - 0.295 0.305
            cro::Vertex2D(glm::vec2(0.295f + Offsets[0], 0.5f), TextGoldColour),
            cro::Vertex2D(glm::vec2(0.295f + Offsets[0], -0.5f), TextGoldColour),

            cro::Vertex2D(glm::vec2(0.295f + Offsets[0], 0.5f), Grey),
            cro::Vertex2D(glm::vec2(0.295f + Offsets[0], -0.5f), Grey),

            cro::Vertex2D(glm::vec2(0.305f + Offsets[0], 0.5f), Grey),
            cro::Vertex2D(glm::vec2(0.305f + Offsets[0], -0.5f), Grey),

            cro::Vertex2D(glm::vec2(0.305f + Offsets[0], 0.5f), TextGoldColour),
            cro::Vertex2D(glm::vec2(0.305f + Offsets[0], -0.5f), TextGoldColour),


            //35 - 0.345 0.355
            cro::Vertex2D(glm::vec2(0.345f + Offsets[1], 0.5f), TextGoldColour),
            cro::Vertex2D(glm::vec2(0.345f + Offsets[1], -0.5f), TextGoldColour),

            cro::Vertex2D(glm::vec2(0.345f + Offsets[1], 0.5f), LeaderboardTextDark),
            cro::Vertex2D(glm::vec2(0.345f + Offsets[1], -0.5f), LeaderboardTextDark),

            cro::Vertex2D(glm::vec2(0.355f + Offsets[1], 0.5f), LeaderboardTextDark),
            cro::Vertex2D(glm::vec2(0.355f + Offsets[1], -0.5f), LeaderboardTextDark),

            cro::Vertex2D(glm::vec2(0.355f + Offsets[1], 0.5f), TextGoldColour),
            cro::Vertex2D(glm::vec2(0.355f + Offsets[1], -0.5f), TextGoldColour),


            //4 - 0.395 0.405
            cro::Vertex2D(glm::vec2(0.395f + Offsets[2], 0.5f), TextGoldColour),
            cro::Vertex2D(glm::vec2(0.395f + Offsets[2], -0.5f), TextGoldColour),

            cro::Vertex2D(glm::vec2(0.395f + Offsets[2], 0.5f), Grey),
            cro::Vertex2D(glm::vec2(0.395f + Offsets[2], -0.5f), Grey),

            cro::Vertex2D(glm::vec2(0.405f + Offsets[2], 0.5f), Grey),
            cro::Vertex2D(glm::vec2(0.405f + Offsets[2], -0.5f), Grey),

            cro::Vertex2D(glm::vec2(0.405f + Offsets[2], 0.5f), TextGoldColour),
            cro::Vertex2D(glm::vec2(0.405f + Offsets[2], -0.5f), TextGoldColour),



            //45 0.445 0. 455
            cro::Vertex2D(glm::vec2(0.445f + Offsets[3], 0.5f), TextGoldColour),
            cro::Vertex2D(glm::vec2(0.445f + Offsets[3], -0.5f), TextGoldColour),

            cro::Vertex2D(glm::vec2(0.445f + Offsets[3], 0.5f), LeaderboardTextDark),
            cro::Vertex2D(glm::vec2(0.445f + Offsets[3], -0.5f), LeaderboardTextDark),

            cro::Vertex2D(glm::vec2(0.455f + Offsets[3], 0.5f), LeaderboardTextDark),
            cro::Vertex2D(glm::vec2(0.455f + Offsets[3], -0.5f), LeaderboardTextDark),

            cro::Vertex2D(glm::vec2(0.455f + Offsets[3], 0.5f), TextGoldColour),
            cro::Vertex2D(glm::vec2(0.455f + Offsets[3], -0.5f), TextGoldColour),

            
            //olive
            cro::Vertex2D(glm::vec2(0.468f, 0.5f), TextGoldColour),
            cro::Vertex2D(glm::vec2(0.468f, -0.5f), TextGoldColour),

            cro::Vertex2D(glm::vec2(0.468f, 0.5f), CD32::Colours[CD32::Olive]),
            cro::Vertex2D(glm::vec2(0.468f, -0.5f), CD32::Colours[CD32::Olive]),

            cro::Vertex2D(glm::vec2(0.4775f, 0.5f), CD32::Colours[CD32::Olive]),
            cro::Vertex2D(glm::vec2(0.4775f, -0.5f), CD32::Colours[CD32::Olive]),

            cro::Vertex2D(glm::vec2(0.4775f, 0.5f), TextGoldColour),
            cro::Vertex2D(glm::vec2(0.4775f, -0.5f), TextGoldColour),


            //end
            cro::Vertex2D(glm::vec2(0.5f, 0.5f), endColour),
            cro::Vertex2D(glm::vec2(0.5f, -0.5f), endColour)
        };
    }

    return
    {
        //gold
        cro::Vertex2D(glm::vec2(0.f, 0.5f), TextGoldColour),
        cro::Vertex2D(glm::vec2(0.f, -0.5f), TextGoldColour),

        //grey
        cro::Vertex2D(glm::vec2(0.0188f, 0.5f), TextGoldColour),
        cro::Vertex2D(glm::vec2(0.0188f, -0.5f), TextGoldColour),

        cro::Vertex2D(glm::vec2(0.0188f, 0.5f), Grey),
        cro::Vertex2D(glm::vec2(0.0188f, -0.5f), Grey),

        cro::Vertex2D(glm::vec2(0.0288f, 0.5f), Grey),
        cro::Vertex2D(glm::vec2(0.0288f, -0.5f), Grey),

        cro::Vertex2D(glm::vec2(0.0288f, 0.5f), TextGoldColour),
        cro::Vertex2D(glm::vec2(0.0288f, -0.5f), TextGoldColour),


        //black
        cro::Vertex2D(glm::vec2(0.07f, 0.5f), TextGoldColour),
        cro::Vertex2D(glm::vec2(0.07f, -0.5f), TextGoldColour),

        cro::Vertex2D(glm::vec2(0.07f, 0.5f), LeaderboardTextDark),
        cro::Vertex2D(glm::vec2(0.07f, -0.5f), LeaderboardTextDark),

        cro::Vertex2D(glm::vec2(0.08f, 0.5f), LeaderboardTextDark),
        cro::Vertex2D(glm::vec2(0.08f, -0.5f), LeaderboardTextDark),

        cro::Vertex2D(glm::vec2(0.08f, 0.5f), TextGoldColour),
        cro::Vertex2D(glm::vec2(0.08f, -0.5f), TextGoldColour),

        //grey
        cro::Vertex2D(glm::vec2(0.1525f, 0.5f), TextGoldColour),
        cro::Vertex2D(glm::vec2(0.1525f, -0.5f), TextGoldColour),

        cro::Vertex2D(glm::vec2(0.1525f, 0.5f), Grey),
        cro::Vertex2D(glm::vec2(0.1525f, -0.5f), Grey),

        cro::Vertex2D(glm::vec2(0.1625f, 0.5f), Grey),
        cro::Vertex2D(glm::vec2(0.1625f, -0.5f), Grey),

        cro::Vertex2D(glm::vec2(0.1625f, 0.5f), TextGoldColour),
        cro::Vertex2D(glm::vec2(0.1625f, -0.5f), TextGoldColour),

        //black
        cro::Vertex2D(glm::vec2(0.245f, 0.5f), TextGoldColour),
        cro::Vertex2D(glm::vec2(0.245f, -0.5f), TextGoldColour),

        cro::Vertex2D(glm::vec2(0.245f, 0.5f), /*LeaderboardTextDark*/TextHighlightColour),
        cro::Vertex2D(glm::vec2(0.245f, -0.5f), /*LeaderboardTextDark*/TextHighlightColour),

        cro::Vertex2D(glm::vec2(0.255f, 0.5f), /*LeaderboardTextDark*/TextHighlightColour),
        cro::Vertex2D(glm::vec2(0.255f, -0.5f), /*LeaderboardTextDark*/TextHighlightColour),

        cro::Vertex2D(glm::vec2(0.255f, 0.5f), TextGoldColour),
        cro::Vertex2D(glm::vec2(0.255f, -0.5f), TextGoldColour),


        //grey
        cro::Vertex2D(glm::vec2(0.3175f, 0.5f), TextGoldColour),
        cro::Vertex2D(glm::vec2(0.3175f, -0.5f), TextGoldColour),

        cro::Vertex2D(glm::vec2(0.3175f, 0.5f), Grey),
        cro::Vertex2D(glm::vec2(0.3175f, -0.5f), Grey),

        cro::Vertex2D(glm::vec2(0.3275f, 0.5f), Grey),
        cro::Vertex2D(glm::vec2(0.3275f, -0.5f), Grey),

        cro::Vertex2D(glm::vec2(0.3275f, 0.5f), TextGoldColour),
        cro::Vertex2D(glm::vec2(0.3275f, -0.5f), TextGoldColour),


        //black
        cro::Vertex2D(glm::vec2(0.395f, 0.5f), TextGoldColour),
        cro::Vertex2D(glm::vec2(0.395f, -0.5f), TextGoldColour),

        cro::Vertex2D(glm::vec2(0.395f, 0.5f), LeaderboardTextDark),
        cro::Vertex2D(glm::vec2(0.395f, -0.5f), LeaderboardTextDark),

        cro::Vertex2D(glm::vec2(0.405f, 0.5f), LeaderboardTextDark),
        cro::Vertex2D(glm::vec2(0.405f, -0.5f), LeaderboardTextDark),

        cro::Vertex2D(glm::vec2(0.405f, 0.5f), TextGoldColour),
        cro::Vertex2D(glm::vec2(0.405f, -0.5f), TextGoldColour),

        //grey
        cro::Vertex2D(glm::vec2(0.4475f, 0.5f), TextGoldColour),
        cro::Vertex2D(glm::vec2(0.4475f, -0.5f), TextGoldColour),

        cro::Vertex2D(glm::vec2(0.4475f, 0.5f), Grey),
        cro::Vertex2D(glm::vec2(0.4475f, -0.5f), Grey),

        cro::Vertex2D(glm::vec2(0.4575f, 0.5f), Grey),
        cro::Vertex2D(glm::vec2(0.4575f, -0.5f), Grey),

        cro::Vertex2D(glm::vec2(0.4575f, 0.5f), TextGoldColour),
        cro::Vertex2D(glm::vec2(0.4575f, -0.5f), TextGoldColour),



        //olive
        cro::Vertex2D(glm::vec2(0.468f, 0.5f), TextGoldColour),
        cro::Vertex2D(glm::vec2(0.468f, -0.5f), TextGoldColour),

        cro::Vertex2D(glm::vec2(0.468f, 0.5f), CD32::Colours[CD32::Olive]),
        cro::Vertex2D(glm::vec2(0.468f, -0.5f), CD32::Colours[CD32::Olive]),

        cro::Vertex2D(glm::vec2(0.4775f, 0.5f), CD32::Colours[CD32::Olive]),
        cro::Vertex2D(glm::vec2(0.4775f, -0.5f), CD32::Colours[CD32::Olive]),

        cro::Vertex2D(glm::vec2(0.4775f, 0.5f), TextGoldColour),
        cro::Vertex2D(glm::vec2(0.4775f, -0.5f), TextGoldColour),



        //gold
        cro::Vertex2D(glm::vec2(0.5f, 0.5f), endColour),
        cro::Vertex2D(glm::vec2(0.5f, -0.5f), endColour)
    };
}

glm::vec3 getImpactPoint(glm::vec3 pos, glm::vec3& impulse, float sideSpin, glm::vec3 windVec, glm::vec3 pin, CollisionMesh& collisionMesh, float dt)
{
    //the below loop actually takes quite some time
    //and has an impact on perf. Increasing dt reduces
    //the number of loops (significantly) at the cost of accuracy.
    dt *= 3.f;

    float groundHeight = -1.f;
    const auto sideVec = glm::cross(glm::normalize(glm::vec3(impulse.x, 0.f, impulse.z)), cro::Transform::Y_AXIS);
    TerrainResult t;
    //int count = 0;
    do
    {
        t = collisionMesh.getTerrain(pos);
        groundHeight = t.height;

        //TODO this is lifted from the BallSystem - would prefer not to replicate.
        const auto windHeight = std::clamp(groundHeight, 0.f, 60.f);
        const auto windMultiplier = getWindMultiplier(windHeight, glm::length(pin - pos)) * 1.36f;

        //TODO sidespin  = +/-1 from input parser
        //TODO side vec = cross(norm(imp.xz), y_up)
        //TODO spin *= flight decay
        //TODO impulse += sideVec * spin * BallSystetm::SideSpinInf * dt

        impulse += sideVec * BallSystem::estimateSidespin(sideSpin) * dt;

        pos += impulse * dt;
        impulse += Gravity * dt;
        impulse += windVec * windMultiplier * dt;
        //count++;
    } while (pos.y > groundHeight);
    
    //LogI << count << std::endl;

    impulse = glm::reflect(impulse, t.normal) * Restitution[t.terrain];
    return pos;
}

//assumes the 2D points are already in map-space
std::vector<cro::Vertex2D> strokeIndicatorFromPoints(const std::vector<glm::vec2>& points, float offsetScale)
{
    //SIGH ofc these colours are the wrong way around when we switch to decimated...
    static constexpr std::array col = { cro::Colour(0.419f, 0.435f, 0.447f), cro::Colour(0.f,0.f,0.f), TextHighlightColour};
    const std::size_t ColourOffset = (points.size() - 9) / 2; //so we hack around by looking at size diff

    const float OffsetX = 1.f * offsetScale;
    const float OffsetY = 0.5f * offsetScale;

    //assumes we're using triangle strip
    CRO_ASSERT(!points.empty(), "");
    std::vector<cro::Vertex2D> ret;

    for (auto i = 0u; i < points.size() - 2; ++i)
    {
        ret.emplace_back(points[i] + glm::vec2(OffsetX, OffsetY), TextGoldColour);
        ret.emplace_back(points[i] + glm::vec2(OffsetX, -OffsetY), TextGoldColour);
        
        ret.emplace_back(points[i + 1] + glm::vec2(-OffsetX, OffsetY), TextGoldColour);
        ret.emplace_back(points[i + 1] + glm::vec2(-OffsetX, -OffsetY), TextGoldColour);
        

        const auto colIndex = i == ((points.size() / 2) - 2) ? 2 :
            (i + ColourOffset)%2;
        ret.emplace_back(points[i + 1] + glm::vec2(-OffsetX, OffsetY), col[colIndex]);
        ret.emplace_back(points[i + 1] + glm::vec2(-OffsetX, -OffsetY), col[colIndex]);

        ret.emplace_back(points[i+1] + glm::vec2(OffsetX, OffsetY), col[colIndex]);
        ret.emplace_back(points[i+1] + glm::vec2(OffsetX, -OffsetY), col[colIndex]);
    }

    //hack to hide the confusing last impact point
    for (auto i = 1; i < 5; ++i)
    {
        ret[ret.size() - i].colour = CD32::Colours[CD32::Olive];// TextHighlightColour;
    }

    //add a tail
    /*const auto dir = points.back() - points[points.size() - 2];
    const auto tail = points.back() + dir;*/
    constexpr auto TailColour = 
        cro::Colour(TextGoldColour.getRed(), TextGoldColour.getGreen(), TextGoldColour.getBlue(), 0.f);

    ret.emplace_back(points[points.size() - 2] + glm::vec2(OffsetX, OffsetY), TextGoldColour);
    ret.emplace_back(points[points.size() - 2] + glm::vec2(OffsetX, -OffsetY), TextGoldColour);

    ret.emplace_back(points.back() + glm::vec2(0.f, OffsetY), TailColour);
    ret.emplace_back(points.back() + glm::vec2(0.f, -OffsetY), TailColour);

    return ret;
}

cro::Entity loadSkybox(const std::filesystem::path& path, cro::Scene& skyScene, cro::ResourceCollection& resources, SkyboxMaterials& materials)
{
    const bool noRain = (materials.weatherType != WeatherType::Rain && materials.weatherType != WeatherType::Snow);

    auto skyTop = noRain || materials.nightTime ? SkyTop : CD32::Colours[CD32::GreyMid];
    auto skyMid = TextNormalColour;
    float stars = 0.f;
    bool loadClouds = noRain;

    cro::ConfigFile cfg;

    struct PropData final
    {
        std::string path;
        glm::vec3 position = glm::vec3(0.f);
        glm::vec3 scale = glm::vec3(0.f);
        float rotation = 0.f;
        bool useSunlight = false;
    };
    std::vector<PropData> propModels;

    if (!path.empty()
        && cfg.loadFromFile(path))
    {
        {
            const auto& props = cfg.getProperties();
            for (const auto& p : props)
            {
                const auto& name = p.getName();
                if (name == "sky_top"
                    && (noRain || materials.nightTime))
                {
                    skyTop = p.getValue<cro::Colour>();
                }
                else if (name == "sky_bottom")
                {
                    skyMid = p.getValue<cro::Colour>();
                }
                else if (name == "stars"
                    && noRain)
                {
                    stars = p.getValue<float>();
                }
                else if (name == "sun_pos")
                {
                    materials.requestLensFlare = true;
                    materials.sunPos = p.getValue<glm::vec3>();
                }
                else if (name == "sun_colour")
                {
                    materials.sunColour = p.getValue<cro::Colour>();
                }
                else if (name == "clouds")
                {
                    loadClouds = p.getValue<bool>()
                        && loadClouds;
                }
                else if (name == "water")
                {
                    materials.showWater = p.getValue<bool>();
                }
            }
        }

        const auto& objs = cfg.getObjects();
        for (const auto& obj : objs)
        {
            const auto& name = obj.getName();
            if (name == "prop")
            {
                auto& data = propModels.emplace_back();
                const auto& props = obj.getProperties();
                for (const auto& p : props)
                {
                    const auto& propName = p.getName();
                    if (propName == "model")
                    {
                        data.path = p.getValue<std::string>();
                    }
                    else if (propName == "position")
                    {
                        data.position = p.getValue<glm::vec3>();
                    }
                    else if (propName == "rotation")
                    {
                        data.rotation = p.getValue<float>();
                    }
                    else if (propName == "scale")
                    {
                        data.scale = p.getValue<glm::vec3>();
                    }
                    else if (propName == "skylight")
                    {
                        data.useSunlight = p.getValue<bool>();
                    }
                }
            }
        }
    }

    cro::ModelDefinition md(resources);
    for (const auto& model : propModels)
    {
        if (md.loadFromFile(model.path))
        {
            auto entity = skyScene.createEntity();
            entity.addComponent<cro::Transform>().setPosition(model.position);
            entity.getComponent<cro::Transform>().rotate(cro::Transform::Y_AXIS, model.rotation * cro::Util::Const::degToRad);
            entity.getComponent<cro::Transform>().setScale(model.scale);
            entity.setLabel(U8PATH_CAST(cro::FileSystem::getFileName(model.path)));
            if (materials.isEditorPreview)
            {
                entity.addComponent<SkyboxModel>().name = entity.getLabel();
                entity.getComponent<SkyboxModel>().rotation = std::max(0.f, model.rotation - 360.f);
                entity.getComponent<SkyboxModel>().skylight = model.useSunlight;
            }
            md.createModel(entity);

            std::int32_t matID = -1;
            if (model.useSunlight
                && materials.horizonSun != -1)
            {
                matID = materials.horizonSun;
            }
            else
            {
                //might have a moon shader
                if (!entity.getComponent<cro::Model>().getMaterialData(cro::Mesh::IndexData::Final, 0).customShader)
                {
                    matID = materials.horizon;
                }
            }

            if (matID > -1)
            {
                auto material = resources.materials.get(matID);

                if (md.hasSkeleton() && materials.skinned > -1)
                {
                    material = resources.materials.get(materials.skinned);
                    entity.getComponent<cro::Skeleton>().play(0);
                }

                for (auto i = 0u; i < entity.getComponent<cro::Model>().getMeshData().submeshCount; ++i)
                {
                    if (md.hasTag(i, "glass"))
                    {
                        if (materials.glass != -1)
                        {
                            auto glassMat = resources.materials.get(materials.glass);
                            applyMaterialData(md, glassMat, i);
                            entity.getComponent<cro::Model>().setMaterial(i, glassMat);
                        }
                        else
                        {
                            LogW << "Model " << model.path << " has glass material but no material available." << std::endl;
                            applyMaterialData(md, material, i);
                            entity.getComponent<cro::Model>().setMaterial(i, material);
                        }
                    }
                    else
                    {
                        //don't apply this material if a custom one was loaded with the model
                        if (!entity.getComponent<cro::Model>().getMaterialData(cro::Mesh::IndexData::Final, i).customShader)
                        {
                            applyMaterialData(md, material, i);
                            entity.getComponent<cro::Model>().setMaterial(i, material);
                        }
                    }

                    //track the indices if this is for the editor
                    if (materials.isEditorPreview)
                    {
                        if (matID == materials.horizon
                            || matID == materials.horizonSun)
                        {
                            entity.getComponent<SkyboxModel>().materialIndices.push_back(i);
                        }
                    }
                }
            }

            //add auto rotation if this model is set to > 360
            if (model.rotation > 360
                && !materials.isEditorPreview)
            {
                const float speed = (std::fmod(model.rotation, 360.f) * cro::Util::Const::degToRad) / 4.f;

                entity.addComponent<cro::Callback>().active = true;
                entity.getComponent<cro::Callback>().setUserData<float>(1.f); //tracks the wind strength
                entity.getComponent<cro::Callback>().function =
                    [speed](cro::Entity e, float dt)
                    {
                        const auto currSpeed = speed * e.getComponent<cro::Callback>().getUserData<float>();
                        e.getComponent<cro::Transform>().rotate(cro::Transform::Y_AXIS, currSpeed * dt);
                    };
            }

            //TODO move this
            else if (materials.isEditorPreview)
            {
                //hmm this has a little too much duplication of above - could be refactored.
                //in fact as the SkyboxModelSystem does nothing it could be moved there...
                entity.addComponent<cro::Callback>().active = true;
                entity.getComponent<cro::Callback>().function =
                    [](cro::Entity e, float dt)
                    {
                        const auto currSpeed = (e.getComponent<SkyboxModel>().rotation * cro::Util::Const::degToRad) / 4.f;
                        e.getComponent<cro::Transform>().rotate(cro::Transform::Y_AXIS, currSpeed * dt);
                    };
            }
        }
    }


    const auto skyBottom = materials.nightTime ? SkyBottom.getVec4() * SkyNight.getVec4() : SkyBottom;
    skyScene.enableSkybox();
    skyScene.setSkyboxColours(skyBottom, skyMid, skyTop);
    skyScene.setStarsAmount(stars);

    //sun colour is only applied in the day time so we can dim it here
    if (!noRain)
    {
        glm::vec4 c = materials.sunColour.getVec4();
        c *= 0.55f;
        materials.sunColour = c;
    }

    cro::Entity cloudEnt;
    if (loadClouds &&
        md.loadFromFile(std::filesystem::path("assets/golf/models/skybox/cloud_ring.cmt")))
    {
        auto entity = skyScene.createEntity();
        entity.addComponent<cro::Transform>();
        md.createModel(entity);

        const float speed = cro::Util::Const::degToRad / 4.f;
        entity.addComponent<cro::Callback>().active = true;
        entity.getComponent<cro::Callback>().setUserData<float>(1.f);
        entity.getComponent<cro::Callback>().function =
            [speed](cro::Entity e, float dt)
            {
                auto currSpeed = speed * e.getComponent<cro::Callback>().getUserData<float>();
                e.getComponent<cro::Transform>().rotate(cro::Transform::Y_AXIS, currSpeed * dt);
            };

        cloudEnt = entity;
    }

    return cloudEnt;
}