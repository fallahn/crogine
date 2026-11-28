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

#include "CourseState.hpp"
#include "../golf/SharedStateData.hpp"

#include <crogine/ecs/components/Camera.hpp>

void CourseState::loadSkybox()
{

}

void CourseState::updateSkybox(float dt)
{
    const auto activeCam = m_gameScene.getActiveCamera();

    const auto& srcCam = activeCam.getComponent<cro::Camera>();
    auto& dstCam = m_skyScene.getActiveCamera().getComponent<cro::Camera>();

    //we want the sky zoom to be less profound, to emulate distance
    const auto baseFov = m_sharedData.fov * cro::Util::Const::degToRad;
    const auto ratio = srcCam.getFOV() / baseFov;
    float diff = 1.f - ratio;
    diff -= (diff / 32.f);

    dstCam.viewport = srcCam.viewport;
    dstCam.setPerspective(baseFov * (1.f - diff), srcCam.getAspectRatio(), 0.01f, 14.f);

    static constexpr float HeightScale = 128.f;

    m_skyScene.getActiveCamera().getComponent<cro::Transform>().setRotation(activeCam.getComponent<cro::Transform>().getWorldRotation());
    auto pos = activeCam.getComponent<cro::Transform>().getWorldPosition();
    pos.x = 0.f;
    pos.y /= HeightScale;
    pos.z = 0.f;
    m_skyScene.getActiveCamera().getComponent<cro::Transform>().setPosition(pos);

    m_skyScene.simulate(dt);
}

void CourseState::loadShrubs()
{

}