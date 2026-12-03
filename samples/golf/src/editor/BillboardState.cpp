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

#include "BillboardState.hpp"
#include "EditorUtils.hpp"
#include "SharedMaterialData.hpp"
#include "../golf/SharedStateData.hpp"

#include <crogine/core/Mouse.hpp>

#include <crogine/ecs/components/Camera.hpp>
#include <crogine/ecs/components/Callback.hpp>
#include <crogine/ecs/components/Drawable2D.hpp>
#include <crogine/ecs/components/Sprite.hpp>

#include <crogine/ecs/systems/CameraSystem.hpp>
#include <crogine/ecs/systems/CallbackSystem.hpp>
#include <crogine/ecs/systems/SpriteSystem2D.hpp>
#include <crogine/ecs/systems/RenderSystem2D.hpp>

#include <crogine/graphics/SpriteSheet.hpp>
#include <crogine/util/Constants.hpp>

namespace
{

}

BillboardState::BillboardState(cro::StateStack& stack, cro::State::Context context, const ProjectSettings& ps)
    : cro::State        (stack, context),
    m_projectSettings   (ps),
    m_uiScene           (context.appInstance.getMessageBus()),
    m_dragFlags         (0),
    m_activeIndex       (0)
{
    cro::App::getWindow().setTitle("Super Video Golf - Billboard Editor (" + ps.name + ")");

    context.mainWindow.loadResources([this]() {
        loadSettings();
        addSystems();
        loadAssets();
        createScene();
        createUI();
    });
}

BillboardState::~BillboardState() 
{
    saveSettings();
    for (auto* c : m_cursorIcons)
    {
        SDL_DestroyCursor(c);
    }
}

//public
bool BillboardState::handleEvent(const cro::Event& evt)
{
    //handle hotkey/shortcuts here
    if (evt.type == SDL_EVENT_KEY_DOWN)
    {
        if (evt.key.mod & SDL_KMOD_CTRL)
        {
            switch (evt.key.key)
            {
            default: break;
            case SDLK_S:
                saveFiles();
                break;
            case SDLK_W:
                confirmAndSave();
                break;
            }
        }
        else if (evt.key.mod & SDL_KMOD_SHIFT)
        {
            switch (evt.key.key)
            {
            default:break;
            case SDLK_LEFT:
                resizeBillboard(glm::vec2(-1.f, 0.f));
                break;
            case SDLK_RIGHT:
                resizeBillboard(glm::vec2(1.f, 0.f));
                break;
            case SDLK_UP:
                resizeBillboard(glm::vec2(0.f, 1.f));
                break;
            case SDLK_DOWN:
                resizeBillboard(glm::vec2(0.f, -1.f));
                break;
            }
        }
        else
        {
            switch (evt.key.key)
            {
            default:break;
            case SDLK_LEFT:
                nudgeBillboard(glm::vec2(-1.f, 0.f));
                break;
            case SDLK_RIGHT:
                nudgeBillboard(glm::vec2(1.f, 0.f));
                break;
            case SDLK_UP:
                nudgeBillboard(glm::vec2(0.f, 1.f));
                break;
            case SDLK_DOWN:
                nudgeBillboard(glm::vec2(0.f, -1.f));
                break;
            }
        }
    }

    if (ImGui::GetIO().WantCaptureMouse || ImGui::GetIO().WantCaptureKeyboard)
    {
        return true;
    }

    switch (evt.type)
    {
    default: break;
    case SDL_EVENT_QUIT:
        confirmAndSave();
        //hand this to the base state to
        //confirm saving first
        return true;
    case SDL_EVENT_MOUSE_WHEEL:
    {
        auto scale = m_spriteDetails[m_activeIndex].previewNode.getComponent<cro::Transform>().getScale();
        const auto mousePos = m_uiScene.getActiveCamera().getComponent<cro::Camera>().pixelToCoords(cro::Mouse::getPosition());
        auto relPos = mousePos - m_spriteDetails[m_activeIndex].previewNode.getComponent<cro::Transform>().getPosition();
        relPos /= scale;

        scale.x = std::max(1.f, std::min(10.f, scale.x + evt.wheel.y));
        scale.y = std::max(1.f, std::min(10.f, scale.y + evt.wheel.y));

        scale.x = std::floor(scale.x);
        scale.y = std::floor(scale.y);

        m_spriteDetails[m_activeIndex].previewNode.getComponent<cro::Transform>().setScale(scale);
        relPos *= scale;
        m_spriteDetails[m_activeIndex].previewNode.getComponent<cro::Transform>().setPosition(glm::round(mousePos - relPos));

        m_spriteDetails[m_activeIndex].zoomScale = scale.x;
    }
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if (evt.motion.state & (SDL_BUTTON_MMASK | SDL_BUTTON_RMASK))
        {
            auto position = m_spriteDetails[m_activeIndex].previewNode.getComponent<cro::Transform>().getPosition();
            position.x += evt.motion.xrel;
            position.y -= evt.motion.yrel;

            position.x = std::floor(position.x);
            position.y = std::floor(position.y);
            m_spriteDetails[m_activeIndex].previewNode.getComponent<cro::Transform>().setPosition(position);
        }
        else if (m_dragFlags)
        {
            auto& box = m_spriteDetails[m_activeIndex].sprites[m_spriteDetails[m_activeIndex].selectedIndex].boundingbox;
            auto& tx = box.getComponent<cro::Transform>();

            if ((m_dragFlags & DragFlags::Move))
            {
                auto position = tx.getPosition();
                position.x += evt.motion.xrel / m_spriteDetails[m_activeIndex].zoomScale;
                position.y -= evt.motion.yrel / m_spriteDetails[m_activeIndex].zoomScale;

                tx.setPosition(position);
            }
            else if ((m_dragFlags & DragFlags::SizeH))
            {
                auto scale = tx.getScale();
                scale.x += evt.motion.xrel / m_spriteDetails[m_activeIndex].zoomScale;
                tx.setScale(scale);
            }
            else if ((m_dragFlags & DragFlags::SizeV))
            {
                auto scale = tx.getScale();
                scale.y -= evt.motion.yrel / m_spriteDetails[m_activeIndex].zoomScale;
                tx.setScale(scale);
            }
        }
        else
        {
            const glm::vec2 mousePos = m_uiScene.getActiveCamera().getComponent<cro::Camera>().pixelToCoords({ evt.button.x, evt.button.y });
            const auto relPos = getRelativePosition(mousePos);

            //see where the mouse is and update the cursor
            const auto& box = m_spriteDetails[m_activeIndex].sprites[m_spriteDetails[m_activeIndex].selectedIndex].boundingbox;
            const auto& tx = box.getComponent<cro::Transform>();
            const cro::FloatRect bounds(tx.getPosition(), tx.getScale());

            const float DragBoundsWidth = 3.f / m_spriteDetails[m_activeIndex].zoomScale;
            auto boundsVertSmall = bounds;
            boundsVertSmall.height -= DragBoundsWidth;
            auto boundsVertLarge = bounds;
            boundsVertLarge.height += DragBoundsWidth;

            auto boundsHorSmall = bounds;
            boundsHorSmall.width -= DragBoundsWidth;
            auto boundsHorLarge = bounds;
            boundsHorLarge.width += DragBoundsWidth;

            //check vertical space
            if (!boundsVertSmall.contains(relPos) && boundsVertLarge.contains(relPos))
            {
                SDL_SetCursor(m_cursorIcons[CursorIcon::Vertical]);
            }

            //then horizontal
            else if (!boundsHorSmall.contains(relPos) && boundsHorLarge.contains(relPos))
            {
                SDL_SetCursor(m_cursorIcons[CursorIcon::Horizontal]);
            }

            //and finally inner
            else if (bounds.contains(relPos))
            {
                //move icon
                SDL_SetCursor(m_cursorIcons[CursorIcon::Move]);
            }

            else
            {
                //normal icon
                SDL_SetCursor(m_cursorIcons[CursorIcon::Normal]);
            }
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (evt.button.button == SDL_BUTTON_LEFT)
        {
            const glm::vec2 mousePos = m_uiScene.getActiveCamera().getComponent<cro::Camera>().pixelToCoords({ evt.button.x, evt.button.y });
            //jump to pos
            if (cro::Keyboard::isKeyPressed(SDLK_LSHIFT))
            {
                const auto relPos = getRelativePosition(mousePos);
                m_spriteDetails[m_activeIndex].sprites[m_spriteDetails[m_activeIndex].selectedIndex].boundingbox.getComponent<cro::Transform>().setPosition(relPos);
            }
            else
            {
                //check if the cursor is set which means we're hovering the active billboard
                const auto cursor = SDL_GetCursor();
                if (cursor == m_cursorIcons[CursorIcon::Horizontal])
                {
                    m_dragFlags |= DragFlags::SizeH;
                }
                else if (cursor == m_cursorIcons[CursorIcon::Move])
                {
                    m_dragFlags |= DragFlags::Move;
                }
                else if (cursor == m_cursorIcons[CursorIcon::Vertical])
                {
                    m_dragFlags |= DragFlags::SizeV;
                }
                else
                {
                    //else find the sprite under the cursor
                    for (auto i = 0u; i < m_spriteDetails[m_activeIndex].sprites.size(); ++i)
                    {
                        const auto& box = m_spriteDetails[m_activeIndex].sprites[i].boundingbox;
                        const auto& tx = box.getComponent<cro::Transform>();
                        const cro::FloatRect bounds(tx.getPosition(), tx.getScale());

                        if (bounds.contains(getRelativePosition(mousePos)))
                        {
                            m_dragFlags |= DragFlags::Move;
                            selectBillboard(i);
                            break;
                        }
                    }
                }
            }
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (evt.button.button == SDL_BUTTON_LEFT)
        {
            if (m_dragFlags)
            {
                //update the associated sprite with any potential new position
                const auto i = m_spriteDetails[m_activeIndex].selectedIndex;
                auto& tx = m_spriteDetails[m_activeIndex].sprites[i].boundingbox.getComponent<cro::Transform>();
                auto pos = tx.getPosition();
                pos = glm::round(pos);
                //pita to set this separately but it's undone by the rounding. Which probably negates the usefulness of using glm to round... sigh
                pos.z = 0.1f;
                tx.setPosition(pos);

                auto scale = tx.getScale();
                scale = glm::round(scale);
                tx.setScale(scale);

                auto& sprite = m_spriteDetails[m_activeIndex].sprites[i].sprite;
                sprite.setTextureRect({ pos, scale });
            }

            m_dragFlags = 0;
        }
        break;
    }

    //if (evt.type == SDL_EVENT_KEY_DOWN)
    //{
    //    switch (evt.key.key)
    //    {
    //    default: break;
    //    case SDLK_BACKSPACE:
    //    case SDLK_ESCAPE:
    //        confirmAndSave();
    //        break;
    //    }
    //}

    m_uiScene.forwardEvent(evt);
    return false;
}

void BillboardState::handleMessage(const cro::Message& msg)
{
    switch (msg.id)
    {
    default: break;
    case cro::Message::ConsoleMessage:
    {
        const auto& data = msg.getData<cro::Message::ConsoleEvent>();
        if (data.type == cro::Message::ConsoleEvent::LinePrinted)
        {
            switch (data.level)
            {
            default:
            case cro::Message::ConsoleEvent::Info:
                m_messageColour = { 0.f,1.f,0.f,1.f };
                break;
            case cro::Message::ConsoleEvent::Warning:
                m_messageColour = { 1.f,0.5f,0.f,1.f };
                break;
            case cro::Message::ConsoleEvent::Error:
                m_messageColour = { 1.f,0.f,0.f,1.f };
                break;
            }
        }
    }
    break;
    }

    m_uiScene.forwardMessage(msg);
}

bool BillboardState::simulate(float dt)
{
    //TODO refactor this to stop duplication across so many states
    m_messageColour.w = 1.f;
    m_messageColour.x = std::min(m_messageColour.x + dt, 1.f);
    m_messageColour.y = std::min(m_messageColour.y + dt, 1.f);
    m_messageColour.z = std::min(m_messageColour.z + dt, 1.f);

    m_uiScene.simulate(dt);
    return false;
}

void BillboardState::preRender()
{
    //m_uiScene.preRender();
}

void BillboardState::render()
{
    //glDisable(GL_LINE_SMOOTH);
    m_uiScene.render();
}

//private
void BillboardState::addSystems()
{
    auto& mb = getContext().appInstance.getMessageBus();

    m_uiScene.addSystem<cro::CallbackSystem>(mb);
    m_uiScene.addSystem<cro::SpriteSystem2D>(mb);
    m_uiScene.addSystem<cro::CameraSystem>(mb);
    m_uiScene.addSystem<cro::RenderSystem2D>(mb);
}

void BillboardState::loadAssets()
{
    std::fill(m_cursorIcons.begin(), m_cursorIcons.end(), nullptr);
    m_cursorIcons[CursorIcon::Horizontal] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_EW_RESIZE);
    m_cursorIcons[CursorIcon::Move] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_MOVE);
    m_cursorIcons[CursorIcon::Vertical] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NS_RESIZE);
    m_cursorIcons[CursorIcon::Normal] = SDL_GetDefaultCursor();

    const auto processSprites =
        [](const std::unordered_map<std::string, cro::Sprite>& sprites, std::vector<SpritePreview>& dst)
        {
            dst.clear();

            for (const auto& [_,s] : sprites)
            {
                auto& preview = dst.emplace_back();
                preview.sprite = s;
                preview.useWind = s.getColour() != cro::Colour::White; //meh
            }
            
            //remove wrong names
            dst.erase(std::remove_if(dst.begin(), dst.end(), 
                [](const SpritePreview& spr)
                {
                    return std::find(SpriteNames.cbegin(), SpriteNames.cend(), spr.sprite.getName()) == SpriteNames.cend();
                }), dst.end());

            //sort by name
            std::sort(dst.begin(), dst.end(), [](const SpritePreview& a, const SpritePreview& b) { return a.sprite.getName() < b.sprite.getName(); });
        };


    m_spriteDetails[0].texturePath = m_projectSettings.workingDirectory / "golf/images/billboards" / (m_projectSettings.id + ".png");
    m_spriteDetails[1].texturePath = m_projectSettings.workingDirectory / "golf/images/billboards" / (m_projectSettings.id + "_low.png");

    //hmm we only need this for the sake of loading sprite sheets.
    //perhaps it's simpler to just read the files ourself
    cro::TextureResource textures; 

    const auto loadSprites =
        [this, &textures, &processSprites](std::uint32_t idx, const std::filesystem::path& path)
        {
            cro::SpriteSheet spriteSheet;
            if (!spriteSheet.loadFromFile(path, textures))
            {
                cro::Image img;
                img.create(16, 16, cro::Colour::Magenta);
                img.saveToFile(m_spriteDetails[idx].texturePath);
                m_spriteDetails[idx].texture.loadFromImage(img);

                createDefaultSprites(m_spriteDetails[idx]);
            }
            else
            {
                processSprites(spriteSheet.getSprites(), m_spriteDetails[idx].sprites);
                m_spriteDetails[idx].texture.loadFromFile(m_spriteDetails[idx].texturePath);
            }
        };

    const auto [pathA, pathB] = getFilePaths();
    loadSprites(0, pathA);
    loadSprites(1, pathB);

    saveFiles();

    createPreview(0);
    createPreview(1);
    selectBillboard(0);

    m_spriteDetails[1].previewNode.getComponent<cro::Transform>().setScale(glm::vec2(0.f));
}

void BillboardState::createScene()
{

    auto resize = 
        [this](cro::Camera& cam)
    {
        glm::vec2 size = glm::vec2(cro::App::getWindow().getSize());
        const auto oldX = size.x;
        size.x -= ProjectPanelWidth;
        cam.viewport = { ProjectPanelWidth / oldX, 0.f, 1.f - (ProjectPanelWidth / oldX), 1.f};
        cam.setOrthographic(-size.x / 2.f, size.x / 2.f, -size.y / 2.f, size.y / 2.f, -0.5f, 10.f);
    };

    auto& cam = m_uiScene.getActiveCamera().getComponent<cro::Camera>();
    cam.resizeCallback = resize;
    resize(cam);
}

void BillboardState::createUI()
{
    registerWindow([this]()
        {
            drawMenuBar();
            drawInfoBar(m_messageColour);
            drawSidePanel();
        });
}

void BillboardState::loadSettings()
{
    const auto path = cro::App::getPreferencePath() / "billboard.set";
    cro::ConfigFile cfg;
    if (cfg.loadFromFile(path))
    {
        for (const auto& prop : cfg.getProperties())
        {
            const auto& name = prop.getName();
            if (name == "last_path")
            {
                m_editorSettings.lastFilePath = prop.getValue<std::filesystem::path>();
            }
        }
    }
}

void BillboardState::saveSettings() const
{
    cro::ConfigFile cfg;
    cfg.addProperty("last_path").setValue(m_editorSettings.lastFilePath);

    const auto path = cro::App::getPreferencePath() / "billboard.set";
    cfg.saveToFile(path);
}

void BillboardState::createDefaultSprites(SpriteDetails& target)
{
    static constexpr float Spacing = 20.f;
    target.sprites.clear();
    for (auto i = 0u; i < SpriteNames.size(); ++i)
    {
        auto& preview = target.sprites.emplace_back();
        preview.sprite.setName(SpriteNames[i]);
        preview.sprite.setTexture(target.texture);
        preview.sprite.setColour(SpriteColours[i]);

        const float x = Spacing * (i % 4);
        const float y = Spacing * (i / 4);
        auto bounds = preview.sprite.getTextureRect();
        bounds.left = x;
        bounds.bottom = y;
        preview.sprite.setTextureRect(bounds);
    }

    std::sort(target.sprites.begin(), target.sprites.end(), 
        [](const SpritePreview& a, const SpritePreview& b) { return a.sprite.getName() < b.sprite.getName(); });
}

void BillboardState::createPreview(std::uint32_t index)
{
    const auto texSize = glm::vec2(m_spriteDetails[index].texture.getSize());

    m_spriteDetails[index].previewNode = m_uiScene.createEntity();
    m_spriteDetails[index].previewNode.addComponent<cro::Transform>().setPosition({ glm::round(-texSize / 2.f) });

    auto bgEnt = m_uiScene.createEntity();
    bgEnt.addComponent<cro::Transform>().setPosition({ 0.f, 0.f, -0.2f });
    bgEnt.addComponent<cro::Drawable2D>();
    bgEnt.addComponent<cro::Sprite>(m_spriteDetails[index].texture);
    bgEnt.addComponent<cro::Callback>().active = true;
    bgEnt.getComponent<cro::Callback>().setUserData<glm::vec2>(0.f);
    bgEnt.getComponent<cro::Callback>().function = 
        [this, index](cro::Entity e, float)
        {
            //hacky way of resizing sprite when texture changes (mostly unecessary...)
            const auto size = glm::vec2(e.getComponent<cro::Sprite>().getTexture()->getSize());
            auto& lastSize = e.getComponent<cro::Callback>().getUserData<glm::vec2>();

            if (size != lastSize)
            {
                e.getComponent<cro::Sprite>().setTextureRect({ glm::vec2(0.f), size });
                m_spriteDetails[index].previewNode.getComponent<cro::Transform>().setPosition(glm::vec3(glm::round(-size / 2.f), -0.5f));
                if (index == m_activeIndex)
                {
                    m_spriteDetails[index].previewNode.getComponent<cro::Transform>().setScale(glm::vec2(1.f));
                    m_spriteDetails[index].zoomScale = 1.f;
                }
                lastSize = size;
            }
        };
    m_spriteDetails[index].previewNode.getComponent<cro::Transform>().addChild(bgEnt.getComponent<cro::Transform>());

    for (auto &s : m_spriteDetails[index].sprites)
    {
        s.boundingbox = m_uiScene.createEntity();
        s.boundingbox.addComponent<cro::Transform>().setPosition({ 0.f, 0.f, 0.1f });
        s.boundingbox.addComponent<cro::Drawable2D>().setPrimitiveType(GL_LINE_STRIP);
        s.boundingbox.getComponent<cro::Drawable2D>().setVertexData(
            {
                cro::Vertex2D(glm::vec2(0.f), cro::Colour::Red),
                cro::Vertex2D(glm::vec2(1.f, 0.f), cro::Colour::Red),
                cro::Vertex2D(glm::vec2(1.f), cro::Colour::Red),
                cro::Vertex2D(glm::vec2(0.f, 1.f), cro::Colour::Red),
                cro::Vertex2D(glm::vec2(0.f), cro::Colour::Red),

                //shows the rotation point of the billboard
                cro::Vertex2D(glm::vec2(0.f), cro::Colour::Transparent),
                cro::Vertex2D(glm::vec2(0.5f, 0.1f), cro::Colour::Transparent),
                cro::Vertex2D(glm::vec2(0.5f, 0.1f), cro::Colour::Blue),
                cro::Vertex2D(glm::vec2(0.5f, -0.1f), cro::Colour::Blue),
            });

        s.updateBounds();

        bgEnt.getComponent<cro::Transform>().addChild(s.boundingbox.getComponent<cro::Transform>());
    }
}

glm::vec2 BillboardState::getRelativePosition(glm::vec2 mousePos)
{
    auto relPos = mousePos - glm::vec2(m_spriteDetails[m_activeIndex].previewNode.getComponent<cro::Transform>().getPosition());
    relPos /= glm::vec2(m_spriteDetails[m_activeIndex].previewNode.getComponent<cro::Transform>().getScale());
    relPos.x = std::floor(relPos.x);
    relPos.y = std::floor(relPos.y);
    return relPos;
}

void BillboardState::selectBillboard(std::uint32_t newIndex)
{
    auto& details = m_spriteDetails[m_activeIndex];
    const auto oldIndex = details.selectedIndex;

    auto& oldVerts = details.sprites[oldIndex].boundingbox.getComponent<cro::Drawable2D>().getVertexData();
    for (auto i = 0u; i < 5u; ++i) //only update the first 5 verts and ignore the pivot point
    {
        oldVerts[i].colour = cro::Colour::Red;
    }


    details.selectedIndex = newIndex;
    //details.sprites[newIndex].updateBounds();

    auto& newVerts = details.sprites[newIndex].boundingbox.getComponent<cro::Drawable2D>().getVertexData();
    for (auto i = 0u; i < 5u; ++i)
    {
        newVerts[i].colour = cro::Colour::Yellow;
    }
}

void BillboardState::nudgeBillboard(glm::vec2 move)
{
    auto& detail = m_spriteDetails[m_activeIndex].sprites[m_spriteDetails[m_activeIndex].selectedIndex];
    detail.boundingbox.getComponent<cro::Transform>().move(move);

    const auto pos = detail.boundingbox.getComponent<cro::Transform>().getPosition();
    auto bounds = detail.sprite.getTextureRect();
    bounds.left = pos.x;
    bounds.bottom = pos.y;
    detail.sprite.setTextureRect(bounds);
}

void BillboardState::resizeBillboard(glm::vec2 size)
{
    auto& detail = m_spriteDetails[m_activeIndex].sprites[m_spriteDetails[m_activeIndex].selectedIndex];
    auto scale = detail.boundingbox.getComponent<cro::Transform>().getScale();
    scale += glm::vec3(size, 0.f);

    scale = glm::max(scale, glm::vec3(1.f));

    detail.boundingbox.getComponent<cro::Transform>().setScale(scale);

    auto bounds = detail.sprite.getTextureRect();
    bounds.width = scale.x;
    bounds.height = scale.y;
    detail.sprite.setTextureRect(bounds);
}

std::pair<std::filesystem::path, std::filesystem::path> BillboardState::getFilePaths() const
{
    auto pathA = m_projectSettings.workingDirectory / "golf/sprites" / m_projectSettings.id;
    pathA.replace_extension(".spt");

    auto pathB = m_projectSettings.workingDirectory / "golf/sprites" / (m_projectSettings.id + "_low");
    pathB.replace_extension(".spt");

    return { pathA, pathB };
}

void BillboardState::confirmAndSave()
{
    if (cro::FileSystem::showMessageBox("Confirm", "Do you wish to save the current billboards?", cro::FileSystem::ButtonType::YesNo))
    {
        saveFiles();
    }
    requestStackPop();
}

void BillboardState::saveFiles()
{
    const auto writeFile =
        [this](const SpriteDetails& spr, const std::filesystem::path& path)
        {
            cro::ConfigFile cfg("spritesheet", m_projectSettings.name);
            
            //correct texture path!!
            const auto p = "assets" / std::filesystem::relative(spr.texturePath, m_projectSettings.workingDirectory);
            cfg.addProperty("src").setValue(p);
            cfg.addProperty("smooth").setValue(false);
            cfg.addProperty("repeat").setValue(false);

            for (const auto& preview : spr.sprites)
            {
                cro::Colour noWind = cro::Colour::White;
                noWind.setAlpha(preview.sprite.getColour().getAlpha());

                auto* obj = cfg.addObject("sprite", preview.sprite.getName());
                obj->addProperty("bounds").setValue(preview.sprite.getTextureRect());
                obj->addProperty("colour").setValue(preview.sprite.getColour());
            }
            cfg.saveToFile(path);

            return p;
        };

    //TODO this probably only needs doing once when
    //files are first created, but eh...
    const auto writeModel =
        [this](const std::filesystem::path& texturePath, const std::filesystem::path& filename)
        {
            cro::ConfigFile cfg("model", "shrubbery");
            cfg.addProperty("mesh").setValue("billboard");
            cfg.addProperty("cast_shadows").setValue(true);

            auto obj = cfg.addObject("material", "Unlit");
            obj->addProperty("diffuse").setValue(texturePath);
            obj->addProperty("alpha_clip").setValue(0.2f);
            obj->addProperty("blendmode").setValue("none");
            obj->addProperty("lock_rotation").setValue(true);

            cfg.saveToFile(m_projectSettings.workingDirectory / "golf/models" / m_projectSettings.id / filename);
        };

    const auto [pathA, pathB] = getFilePaths();
    auto texturePath = writeFile(m_spriteDetails[0], pathA);
    writeModel(texturePath, "shrubbery.cmt");

    texturePath = writeFile(m_spriteDetails[1], pathB);
    writeModel(texturePath, "shrubbery_low.cmt");
}