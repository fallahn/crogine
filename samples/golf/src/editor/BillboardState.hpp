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

#include "../StateIDs.hpp"

#include <crogine/core/State.hpp>
#include <crogine/ecs/Scene.hpp>
#include <crogine/ecs/components/Sprite.hpp>
#include <crogine/gui/GuiClient.hpp>
#include <crogine/gui/Gui.hpp>
#include <crogine/graphics/Texture.hpp>

#include <vector>

struct ProjectSettings;
struct SharedStateData;
struct SharedMaterialData;
class BillboardState final : public cro::State, public cro::GuiClient
{
public:
    BillboardState(cro::StateStack&, cro::State::Context, /*SharedMaterialData&, */const ProjectSettings&);

    cro::StateID getStateID() const override { return StateID::EditorBillboard; }

    bool handleEvent(const cro::Event&) override;
    void handleMessage(const cro::Message&) override;
    bool simulate(float) override;
    void preRender() override;

    void render() override;

private:
    //SharedMaterialData& m_sharedMaterials;
    const ProjectSettings& m_projectSettings;
    cro::Scene m_uiScene;
    //TODO we don't really need this it points to the shared resources in the materials struct
    //cro::ResourceCollection& m_resources;

    //ugh this is getting duplicated everywhere
    //TODO refactor this!!
    ImVec4 m_messageColour;

    void addSystems();
    void loadAssets();
    void createScene();
    void createUI();


    struct SpriteDetails final
    {
        cro::Texture texture;
        std::filesystem::path texturePath;
        std::vector<cro::Sprite> sprites;
        std::uint32_t selectedIndex = 0u;
    };
    SpriteDetails m_sprites;
    SpriteDetails m_spritesLow;
    void createDefaultSprites(SpriteDetails&);

    std::pair<std::filesystem::path, std::filesystem::path> getFilePaths() const;
    void confirmAndSave();
    void saveFiles();

    /*BillboardStateWindows*/
    void drawMenuBar();
    void drawSidePanel();
    void drawPanelDetails(SpriteDetails&);
};