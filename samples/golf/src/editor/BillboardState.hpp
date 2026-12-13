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
#include "HelpWindow.hpp"

#include <crogine/core/State.hpp>
#include <crogine/ecs/Scene.hpp>
#include <crogine/ecs/components/Sprite.hpp>
#include <crogine/ecs/components/Transform.hpp>
#include <crogine/gui/GuiClient.hpp>
#include <crogine/gui/Gui.hpp>
#include <crogine/graphics/Texture.hpp>

#include <array>
#include <vector>

class HelpWindow;
struct EditorSettings;
struct ProjectSettings;
struct SharedProjectData;
class BillboardState final : public cro::State, public cro::GuiClient
{
public:
    BillboardState(cro::StateStack&, cro::State::Context, SharedProjectData&);
    ~BillboardState();

    BillboardState(const BillboardState&) = delete;
    BillboardState(BillboardState&&) = delete;

    BillboardState& operator = (const BillboardState&) = delete;
    BillboardState& operator = (BillboardState&&) = delete;

    cro::StateID getStateID() const override { return StateID::EditorBillboard; }

    bool handleEvent(const cro::Event&) override;
    void handleMessage(const cro::Message&) override;
    bool simulate(float) override;
    void preRender() override;

    void render() override;

private:
    const ProjectSettings& m_projectSettings;
    HelpWindow& m_helpWindow;
    EditorSettings& m_editorSettings;
    cro::Scene m_uiScene;

    void addSystems();
    void loadAssets();
    void createScene();
    void createUI();

    struct WindowSettings final
    {
        std::filesystem::path lastFilePath;
    }m_windowSettings;
    void loadSettings();
    void saveSettings() const;

    struct DragFlags final
    {
        enum
        {
            Move  = 1 << 0,
            SizeH = 1 << 1,
            SizeV = 1 << 2,
        };
    };
    std::uint32_t m_dragFlags;

    struct CursorIcon final
    {
        enum
        {
            Normal, Move, Vertical, Horizontal,
            Count
        };
    };
    std::array<SDL_Cursor*, CursorIcon::Count> m_cursorIcons = {};

    std::uint32_t m_activeIndex;
    struct SpritePreview final
    {
        cro::Sprite sprite;
        cro::Entity boundingbox;
        bool useWind = true;
        void updateBounds()
        {
            const auto& bounds = sprite.getTextureRect();
            const auto pos = glm::vec2(bounds.left, bounds.bottom);
            const auto scale = glm::vec2(bounds.width, bounds.height);
            boundingbox.getComponent<cro::Transform>().setPosition(pos);
            boundingbox.getComponent<cro::Transform>().setScale(scale);
        }
    };

    struct SpriteDetails final
    {
        cro::Texture texture;
        std::filesystem::path texturePath;
        std::vector<SpritePreview> sprites;
        std::uint32_t selectedIndex = 0u;
        float zoomScale = 1.f;
        cro::Entity previewNode;
    };
    std::array<SpriteDetails, 2u> m_spriteDetails = {};
    void createDefaultSprites(SpriteDetails&);
    void createPreview(std::uint32_t);
    glm::vec2 getRelativePosition(glm::vec2 mousePos);
    void selectBillboard(std::uint32_t);
    void nudgeBillboard(glm::vec2);
    void resizeBillboard(glm::vec2);

    std::pair<std::filesystem::path, std::filesystem::path> getFilePaths() const;
    void confirmAndSave();
    void saveFiles();

    /*BillboardStateWindows*/
    void drawMenuBar();
    void drawSidePanel();
    void drawPanelDetails();


    //NOTE that these are in the same
    //order as the sprite list after it
    //has been sorted, so we can index
    //these arrays based on our selection
    static inline const std::array SpriteNames =
    {
        std::string("flowers01"),
        std::string("flowers02"),
        std::string("flowers03"),
        std::string("grass01"),
        std::string("grass02"),
        std::string("hedge01"),
        std::string("hedge02"),
        std::string("tree01"),
        std::string("tree02"),
        std::string("tree03"),
        std::string("tree04"),
    };

    //default colours for wind application
    //DECREASING values increases the effect:
    //red channel low frequency
    //green channel high frequency,
    //blue channel bend
    //alpha fade distance - eg grass doesn't fade close to the camera
    static inline const std::array<cro::Colour, SpriteNames.size()> SpriteColours =
    {
        //flowers
        cro::Colour(0.f, 0.f, 0.6f, 1.f),
        cro::Colour(0.f, 0.f, 0.6f, 1.f),
        cro::Colour(0.f, 0.f, 0.6f, 1.f),
        //grass
        cro::Colour(0.f, 0.f, 0.8f, 0.f),
        cro::Colour(0.f, 0.f, 0.8f, 0.f),
        //hedge
        cro::Colour(0.399994f, 0.301971f, 0.6f, 1.f),
        cro::Colour(0.399994f, 0.301971f, 0.6f, 1.f),
        //trees
        cro::Colour(1.f, 1.f, 1.f, 1.f),
        cro::Colour(1.f, 1.f, 1.f, 1.f),
        cro::Colour(1.f, 1.f, 1.f, 1.f),
        cro::Colour(1.f, 1.f, 1.f, 1.f),
    };
};