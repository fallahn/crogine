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

#include <crogine/ecs/System.hpp>

#include <filesystem>
#include <string>

struct PropModel final
{
    std::string name;
    std::filesystem::path path;

    //----skybox specific properties---//

    //tracks submesh indices which have Horizon type
    //materals, ie not custom so we can toggle Horizon/HorizonSun material
    std::vector<std::uint32_t> materialIndices;
    float rotation = 0.f; //ie should this model rotate around the centre of the skybox
    bool skylight = false; //gets darker with lack of sunlight else 'self-illuminates'

    bool selected = false;
};

//provides a way of filtering out scene-specific entities as well
//as creating preview animations such as sky rotation
class PropModelSystem final : public cro::System
{
public:
    PropModelSystem(cro::MessageBus&);

    void process(float) override;

private:

};