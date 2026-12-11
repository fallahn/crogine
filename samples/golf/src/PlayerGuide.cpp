/*-----------------------------------------------------------------------

Matt Marchant 2025 - 2026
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

#include "Colordome-32.hpp"
#include "PlayerGuide.hpp"
#include "golf/GameConsts.hpp"
#include "rss/pugixml.hpp"

#include <Social.hpp>

#include <crogine/audio/AudioMixer.hpp>
#include <crogine/detail/IOStream.hpp>
#include <crogine/ecs/systems/UIElementSystem.hpp>
#include <crogine/graphics/TextureResource.hpp>

namespace
{
#ifndef __APPLE__
    cro::TTSSpeaker t2sReader;
#endif
}

namespace pg
{
    void parseDocument(const std::filesystem::path& path, std::vector<Item>& items, const std::filesystem::path& texturePath, cro::TextureResource& textureResource)
    {
        auto stream = cro::IOResource::open(path);
        if (stream)
        {
            std::vector<pugi::char_t> buffer(SDL_SeekIO(stream.filePtr(), 0, SDL_IO_SEEK_END));
            SDL_SeekIO(stream.filePtr(), 0, SDL_IO_SEEK_SET);
            SDL_ReadIO(stream.filePtr(), buffer.data(), buffer.size());
            buffer.push_back(0);

            pugi::xml_document doc;
            if (const auto res = doc.load_string(buffer.data()); !res)
            {
                LogE << "Could not open guide doc " << path << std::endl;
                LogE << res.description() << std::endl;
            }

            for (const auto& c : doc.child("root").children())
            {
                //oh the fun of utf8 preservation in C++...
                if (std::strcmp(c.name(), "text") == 0
                    || std::strcmp(c.name(), "title") == 0
                    || std::strcmp(c.name(), "h") == 0)
                {
                    std::u8string s(reinterpret_cast<const char8_t*>(c.text().as_string()));

                    if (!s.empty())
                    {
                        auto& item = items.emplace_back();
                        item.type = std::strcmp(c.name(), "title") == 0 ? pg::Item::Title
                            : std::strcmp(c.name(), "h") == 0 ? pg::Item::Header : pg::Item::Text;
                        item.string.swap(s);
                    }
                }
                else if (std::strcmp(c.name(), "image") == 0)
                {
                    const std::string imgName = c.text().as_string();
                    auto& img = textureResource.get(texturePath / imgName);
                    img.setSmooth(false); //hm this probably makes no odds to textures drawn with ImGui
                    auto& item = items.emplace_back();
                    item.type = pg::Item::Image;
                    item.image = &img;
                    item.frameSize = img.getSize();

                    //if we have this attribute assume the image is animated
                    if (c.attribute("w") && c.attribute("h"))
                    {
                        auto frameCount = item.frameSize;

                        item.frameSize.x = c.attribute("w").as_float();
                        item.frameSize.y = c.attribute("h").as_float();

                        frameCount /= item.frameSize;

                        item.animation.frameCount = frameCount;
                        item.animation.frameSizeNorm = item.frameSize / glm::vec2(img.getSize());
                        item.animation.active = true;

                        if (c.attribute("fps"))
                        {
                            item.animation.FPS = 1.f / c.attribute("fps").as_float(1.f);
                        }
                    }
                }
                else if (std::strcmp(c.name(), "hr") == 0)
                {
                    auto& item = items.emplace_back();
                    item.type = pg::Item::Separator;
                }
            }
        }
        else
        {
            //hmm IOResource should log a warning anyway
        }
    }

    void drawItem(Item& item, std::int32_t uid, const std::function<void()>& navCallback)
    {
        switch (item.type)
        {
        default: break;
        case pg::Item::Separator:
            ImGui::NewLine();
            ImGui::Separator();
            ImGui::NewLine();
            break;
        case pg::Item::Title:
            ImGui::PushStyleColor(ImGuiCol_Text, CD32::Colours[CD32::Yellow]);
            ImGui::Text("%s", reinterpret_cast<const char*>(item.string.data()));
            ImGui::PopStyleColor();

            if (navCallback)navCallback();

            break;
        case pg::Item::Header:
            ImGui::NewLine();
            ImGui::PushStyleColor(ImGuiCol_Text, CD32::Colours[CD32::BlueLight]);
            ImGui::Text("%s", reinterpret_cast<const char*>(item.string.data()));
            ImGui::PopStyleColor();
            break;
        case pg::Item::Text:
        {
#ifndef USE_GNS
#ifndef __APPLE__
            if (!Social::isSteamdeck(true))
            {
                const auto label = "Click to read out loud##" + std::to_string(uid);
                if (ImGui::Button(label.c_str()))
                {
                    t2sReader.speak(item.string, cro::AudioMixer::getVolume(MixerChannel::TextToSpeech));
                }
            }
#endif
#endif
            ImGui::TextWrapped("%s", reinterpret_cast<const char*>(item.string.data()));
        }
        break;
        case pg::Item::Image:
        {
            ImGui::NewLine();
            const auto viewScale = std::clamp(cro::UIElementSystem::getViewScale(), 1.f, 3.f);
            const auto imgSize = item.frameSize * std::max(1.f, viewScale - 1.f);


            cro::FloatRect frame = { 0.f, 0.f, 1.f, 1.f };
            if (item.animation.active)
            {
                frame = item.animation.update();
            }
            const auto oldPos = ImGui::GetCursorPos();
            ImGui::SetCursorPos({ (ImGui::GetWindowSize().x - imgSize.x) * 0.5f, oldPos.y });
            ImGui::Image(*item.image, { imgSize.x, imgSize.y }, { frame.left, 1.f - frame.bottom }, { frame.width, 1.f - frame.height });
            ImGui::SetCursorPos({ oldPos.x, oldPos.y + imgSize.y });
            ImGui::NewLine();
        }
        break;
        }
    }

}

