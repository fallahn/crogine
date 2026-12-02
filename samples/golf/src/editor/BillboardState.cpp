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

#include <crogine/ecs/components/Camera.hpp>
#include <crogine/ecs/components/Transform.hpp>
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

BillboardState::BillboardState(cro::StateStack& stack, cro::State::Context context, /*SharedMaterialData& sm,*/ const ProjectSettings& ps)
    : cro::State        (stack, context),
    m_projectSettings   (ps),
    m_uiScene           (context.appInstance.getMessageBus()),
    m_spriteIndex       (0)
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
        /*else if (evt.key.mod & SDL_KMOD_SHIFT)
        {

        }*/
    }

    if (ImGui::GetIO().WantCaptureMouse || ImGui::GetIO().WantCaptureKeyboard)
    {
        return true;
    }

    if (evt.type == SDL_EVENT_QUIT)
    {
        //handle this to the base state to
        //confirm saving first
        return true;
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
    m_uiScene.render();
}

//private
void BillboardState::addSystems()
{
    auto& mb = getContext().appInstance.getMessageBus();

    m_uiScene.addSystem<cro::SpriteSystem2D>(mb);
    m_uiScene.addSystem<cro::CameraSystem>(mb);
    m_uiScene.addSystem<cro::RenderSystem2D>(mb);
}

void BillboardState::loadAssets()
{
    const auto processSprites =
        [](const std::unordered_map<std::string, cro::Sprite>& sprites, std::vector<SpritePreview>& dst)
        {
            dst.clear();

            for (const auto& [_,s] : sprites)
            {
                dst.emplace_back().sprite = s;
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


    m_sprites[0].texturePath = m_projectSettings.workingDirectory / "golf/images/billboards" / (m_projectSettings.id + ".png");
    m_sprites[1].texturePath = m_projectSettings.workingDirectory / "golf/images/billboards" / (m_projectSettings.id + "_low.png");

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
                img.saveToFile(m_sprites[idx].texturePath);
                m_sprites[idx].texture.loadFromImage(img);

                createDefaultSprites(m_sprites[idx]);
            }
            else
            {
                processSprites(spriteSheet.getSprites(), m_sprites[idx].sprites);
                m_sprites[idx].texture.loadFromFile(m_sprites[idx].texturePath);
            }
        };

    const auto [pathA, pathB] = getFilePaths();
    loadSprites(0, pathA);
    loadSprites(1, pathB);

    saveFiles();
}

void BillboardState::createScene()
{

    auto resize = [](cro::Camera& cam)
    {
        glm::vec2 size(cro::App::getWindow().getSize());
        cam.viewport = {0.f, 0.f, 1.f, 1.f};
        cam.setOrthographic(0.f, size.x, 0.f, size.y, -0.1f, 10.f);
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
    target.sprites.clear();
    for (auto i = 0u; i < SpriteNames.size(); ++i)
    {
        auto& preview = target.sprites.emplace_back();
        preview.sprite.setName(SpriteNames[i]);
        preview.sprite.setTexture(target.texture);
        preview.sprite.setColour(SpriteColours[i]);
    }

    std::sort(target.sprites.begin(), target.sprites.end(), 
        [](const SpritePreview& a, const SpritePreview& b) { return a.sprite.getName() < b.sprite.getName(); });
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
    auto texturePath = writeFile(m_sprites[0], pathA);
    writeModel(texturePath, "shrubbery.cmt");

    texturePath = writeFile(m_sprites[1], pathB);
    writeModel(texturePath, "shrubbery_low.cmt");
}