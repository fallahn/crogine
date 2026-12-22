/*-----------------------------------------------------------------------

Matt Marchant 2026
http://trederia.blogspot.com

crogine - Zlib license.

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

#include <any>
#include <cassert>
#include <deque>

struct MementoObject final
{
    MementoObject() = default;

    template <typename T>
    MementoObject(std::int32_t ID, const T& s)
        : id(ID),state(std::make_any<T>(s))
    {
        assert(id > -1);
    }

    std::int32_t id = -1;
    std::any state;
};

class MementoStack final
{
public:
    MementoStack();

    void push(const MementoObject&);
    MementoObject pull();

private:
    std::deque<MementoObject> m_stack;
    static constexpr std::size_t MaxStackSize = 20;
};