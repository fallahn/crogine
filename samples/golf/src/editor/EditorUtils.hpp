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

#include "EditorConsts.hpp"
#include "MessageIDs.hpp"
#include "SharedProjectData.hpp"

#include <crogine/core/App.hpp>
#include <crogine/core/Console.hpp>
#include <crogine/core/Mouse.hpp>
#include <crogine/detail/ModelBinary.hpp>
#include <crogine/ecs/components/Camera.hpp>
#include <crogine/ecs/components/Skeleton.hpp>
#include <crogine/graphics/Colour.hpp>
#include <crogine/graphics/GltfImport.hpp>
#include <crogine/gui/detail/imgui.h>

namespace
{
    std::string popupMessage;
}

//----string utils-----//

static inline constexpr std::array BadChars =
{
    '/', '\\', '\'', '\"', ':', '|', '?', '*',
    '<', '>', '^'
};

//filters filename in place to remove illegal file chars
static inline void filterFileName(std::string& filename)
{
    for (auto c : BadChars)
    {
        cro::Util::String::replace(filename, c, '_');
    }
    cro::Util::String::replace(filename, '\n', '_');
    cro::Util::String::replace(filename, '\r', '_');
    cro::Util::String::replace(filename, '\t', '_');
    cro::Util::String::replace(filename, '\a', '_');
    cro::Util::String::replace(filename, '\b', '_');
    cro::Util::String::replace(filename, '\v', '_');
    cro::Util::String::replace(filename, '\f', '_');
    //cro::Util::String::replace(filename, '\e', '_');
    cro::Util::String::replace(filename, ' ', '_');
    filename = cro::Util::String::toLower(filename);
}

//callback for text input
static inline int filterTextCallback(ImGuiInputTextCallbackData* data)
{
    if (data->EventChar > 127
        || data->EventChar < 32)
    {
        //discard non-ascii and control codes
        return 1;
    }

    //discard illegal filename chars
    if (std::find(BadChars.cbegin(), BadChars.cend(), data->EventChar) != BadChars.cend())
    {
        return 1;
    }

    if (data->EventChar == ' ')
    {
        data->EventChar = '_';
    }
    return 0; //0 allows char, else 1 will discard what was just input
}

//----- Util Windows-----//
static inline void showMessage(const std::string& msg)
{
    popupMessage = msg;
    ImGui::OpenPopup("show_message");
}

static inline void displayMessage()
{
    if (ImGui::BeginPopupModal(popupMessage.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        if (ImGui::Button("OK"))
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

//displays a tool tip when hovering an item
static inline void toolTip(const std::string& desc)
{
    if (ImGui::IsItemHovered())
    {
        ImGui::PushStyleColor(ImGuiCol_Border, { 0.f, 0.f, 0.f, 1.f });
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 34.f);
        ImGui::TextUnformatted(desc.c_str());
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
        ImGui::PopStyleColor();
    }
}

//displays the tooltip but creates a ? icon to hover over
static inline void helpMarker(const std::string& desc)
{
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    toolTip(desc);
}

static inline void helpImage(const cro::Texture& texture, const ImVec2& size, const ImVec2& uv0 = { 0.f, 1.f }, const ImVec2& uv1 = { 1.f, 0.f })
{
    if (ImGui::IsItemHovered())
    {
        ImGui::PushStyleColor(ImGuiCol_Border, { 0.f, 0.f, 0.f, 1.f });
        ImGui::BeginTooltip();
        ImGui::Image(texture, size, uv0, uv1);
        ImGui::EndTooltip();
        ImGui::PopStyleColor();
    }
}

//sets the fixed size for modal pop-ups
static inline void setModalSizeAndPos(glm::vec2 displaySize = glm::vec2(380.f, 170.f))
{
    const auto winSize = glm::vec2(cro::App::getWindow().getSize());
    const auto displayPos = (winSize - displaySize) / 2.f;

    ImGui::SetNextWindowSize({ displaySize.x, displaySize.y });
    ImGui::SetNextWindowPos({ displayPos.x, displayPos.y });
}

static inline void drawInfoBar(ImVec4 colour)
{
    const auto winSize = glm::vec2(cro::App::getWindow().getSize());

    ImGui::SetNextWindowSize({ winSize.x, InfoBarHeight });
    ImGui::SetNextWindowPos({ 0.f, ToolBarHeight });
    ImGui::Begin("##infoBar", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove);
    const auto& str = cro::Console::getLastOutput();
    ImGui::Text("Console Message:");
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Text, colour);
    if (ImGui::Button(str.c_str(), { -1.f, 0.f }))
    {
        cro::Console::show(cro::Console::TabIndex::Console);
    }
    ImGui::PopStyleColor();

    ImGui::End();
}

static inline void beginPropertiesPanel(const std::string& title)
{
    const auto windowSize = glm::vec2(cro::App::getWindow().getSize());
    ImGui::SetNextWindowPos({ 0.f, ToolBarHeight + InfoBarHeight });
    ImGui::SetNextWindowSize({ ProjectPanelWidth, windowSize.y - ToolBarHeight - InfoBarHeight });
    ImGui::Begin(title.c_str(), nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDecoration);
}

static inline void drawBackgroundColour(cro::Colour& dst, bool* visible)
{
    if (*visible)
    {
        ImGui::OpenPopup("Background Colour");

        setModalSizeAndPos({380.f, 380.f});
        ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, { 0.f,0.f,0.f,0.f });
        if (ImGui::BeginPopupModal("Background Colour", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize))
        {
            ImVec4 c = dst;
            if (ImGui::ColorPicker3("##cc", &c.x))
            {
                dst = cro::Colour(c.x, c.y, c.z, 1.f);
                cro::App::getInstance().setClearColour(dst);
            }

            if (ImGui::Button("Close##bgCol"))
            {
                *visible = false;
                ImGui::CloseCurrentPopup();
            }

            ImGui::EndPopup();
        }
        ImGui::PopStyleColor();
    }
}


//-----Input configuration------//

static inline void drawMouseControls(EditorSettings& editorSettings)
{
    if (editorSettings.drawMouseSettings)
    {
        if (ImGui::OpenPopup("Mouse Controls"))
        {

        }

        setModalSizeAndPos({ 380.f, 160.f });
        if (ImGui::BeginPopupModal("Mouse Controls", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize))
        {
            ImGui::Text("Mouse Speed");
            ImGui::SetNextItemWidth(-1.f);
            ImGui::SliderFloat("##speed", &editorSettings.mouseSpeed, 0.1f, 2.f, "%.2f", ImGuiSliderFlags_ClampOnInput);

            bool invertX = editorSettings.invertX < 0;
            if (ImGui::Checkbox("Invert X Axis", &invertX))
            {
                editorSettings.invertX = invertX ? -1.f : 1.f;
            }

            bool invertY = editorSettings.invertY < 0;
            if (ImGui::Checkbox("Invert Y Axis", &invertY))
            {
                editorSettings.invertY = invertY ? -1.f : 1.f;
            }

            ImGui::NewLine();
            if (ImGui::Button("Close##mouse"))
            {
                editorSettings.drawMouseSettings = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }
}

static inline void drawCameraControls(EditorSettings& es, cro::Camera& cam)
{
    if (es.drawCameraSettings)
    {
        const auto WindowSize = glm::vec2(cro::App::getWindow().getSize());

        const auto DisplaySize = glm::vec2(ProjectPanelWidth, WindowSize.y - (InfoBarHeight + ToolBarHeight + CameraBarHeight + getBrowserHeight(WindowSize.y)));
        const auto DisplayPos = glm::vec2(WindowSize.x - DisplaySize.x, InfoBarHeight + ToolBarHeight + CameraBarHeight);

        ImGui::SetNextWindowSize(DisplaySize);
        ImGui::SetNextWindowPos(DisplayPos);

        if (ImGui::Begin("Controls", &es.drawCameraSettings, ImGuiWindowFlags_NoResize))
        {
            ImGui::SeparatorText("3D Camera");
            ImGui::Text("Hold Middle Mouse Button To Activate");
            //TODO this needs to read the real ACTIVE state as we might
            //not always toggle this on mouse click, eg when we're over a menu
            if (cro::App::getWindow().getMouseCaptured())
            {
                ImGui::PushStyleColor(ImGuiCol_Text, { 0.f ,1.f, 0.f, 1.f });
                ImGui::Text("Active");
            }
            else
            {
                ImGui::PushStyleColor(ImGuiCol_Text, { 1.f ,0.f, 0.f, 1.f });
                ImGui::Text("Not Active");
            }
            ImGui::PopStyleColor();

            ImGui::NewLine();

            //TODO it's unlikely the keyboard layout will change in the middle
            //of using the editor so we could do this once on construction...
            static const auto q = SDL_GetKeyName(SDL_GetKeyFromScancode(SDL_SCANCODE_Q, SDL_KMOD_NONE, false));
            static const auto w = SDL_GetKeyName(SDL_GetKeyFromScancode(SDL_SCANCODE_W, SDL_KMOD_NONE, false));
            static const auto e = SDL_GetKeyName(SDL_GetKeyFromScancode(SDL_SCANCODE_E, SDL_KMOD_NONE, false));
            static const auto a = SDL_GetKeyName(SDL_GetKeyFromScancode(SDL_SCANCODE_A, SDL_KMOD_NONE, false));
            static const auto s = SDL_GetKeyName(SDL_GetKeyFromScancode(SDL_SCANCODE_S, SDL_KMOD_NONE, false));
            static const auto d = SDL_GetKeyName(SDL_GetKeyFromScancode(SDL_SCANCODE_D, SDL_KMOD_NONE, false));

            ImGui::Text(" %s: Up\n %s: Down\n %s: Left\n %s: Right\n %s: Forwards\n %s: Backwards", q, e, a, d, w, s);
            ImGui::NewLine();
            ImGui::Text("Shift (Toggle): Increase move speed\nMouse Move: Look around");
            ImGui::NewLine();

            ImGui::Text("FOV");
            ImGui::SetNextItemWidth(-1.f);
            if (ImGui::SliderFloat("##fov", &es.fov, MinPreviewFOV, MaxPreviewFOV))
            {
                es.fov = std::clamp(es.fov, MinPreviewFOV, MaxPreviewFOV);
                cam.resizeCallback(cam);
            }

            ImGui::NewLine();
            ImGui::NewLine();
            ImGui::SeparatorText("Top Down Camera");
            ImGui::Text("Middle Mouse: Pan\nMouse Wheel: Zoom");


            ImGui::NewLine();
            ImGui::SeparatorText("Shortcuts");
            ImGui::Text("R: Rotate Model\nS: Scale Model\nM: Model Menu\nDelete: Remove Selected Model\n\nTab: Next Scene View\nShift+Tab: Previous Scene view\nShift+N: Toggle Night View");
            ImGui::NewLine();
            ImGui::Text("Ctrl+C: Copy Selected Transform\nCtrl+V: Paste Copied Transform To Selected Model\nCtrl+Z: Undo Last Transform");
            //ImGui::Text("Ctrl+R: Reset current transform.");
            //helpMarker("This resets the currently active transform (eg rotation or translation) to zero for the active model.");

        }
        ImGui::End();
    }
}


//-----3D scene navigation-----//

struct CameraIndex final
{
    enum
    {
        ThreeDee, Top,
        //Front, Side,
        Count
    };
};

static const std::array<std::string, CameraIndex::Count> CameraLabels = 
//{ std::string("3D"), std::string("Top"), std::string("Front"), std::string("Side") };
{ std::string("3D"), std::string("Top") };

static inline std::int32_t drawCameraBar(std::int32_t selectedIndex)
{
    std::int32_t ret = -1;

    const auto DisplaySize = glm::vec2(cro::App::getWindow().getSize());
    const auto WindowSize = glm::vec2(DisplaySize.x - ProjectPanelWidth, CameraBarHeight);
    const auto WindowPos = glm::vec2(ProjectPanelWidth, InfoBarHeight + ToolBarHeight);

    ImGui::SetNextWindowSize(WindowSize);
    ImGui::SetNextWindowPos(WindowPos);
    if (ImGui::Begin("##camera_tabs", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoResize))
    {
        ImGui::BeginTabBar("##camera_tabbar");

        for (auto i = 0; i < CameraIndex::Count; ++i)
        {
            auto flags = 0;
            if (selectedIndex == i)
            {
                flags = ImGuiTabItemFlags_SetSelected;
                ret = selectedIndex;
            }

            if (ImGui::BeginTabItem(CameraLabels[i].c_str(), nullptr, flags))
            {
                ImGui::EndTabItem();
            }
            toolTip("Tab/Shift+Tab: Cycle Cameras");
            if (ImGui::IsItemClicked())
            {
                ret = i;
            }
        }
        ImGui::EndTabBar();
    }
    ImGui::End();

    return ret;
}

static inline glm::vec2 mouseToWorldSpace(glm::vec2 mousePos, cro::Entity camEnt, glm::vec2 targetSize)
{
    const auto& cam = camEnt.getComponent<cro::Camera>();
    const auto pixelsPerUnit = targetSize / glm::vec2(cam.getOrthographicSize().width, cam.getOrthographicSize().height);
    mousePos /= pixelsPerUnit;
    return mousePos;
}

static inline glm::vec3 mouseToOrthoCoords(cro::Entity camEnt, glm::vec2 targetSize, glm::vec2 targetPosition)
{
    auto mousePos = cro::Mouse::getPosition();
    mousePos.y = cro::App::getWindow().getSize().y - mousePos.y;
    mousePos -= targetPosition;

    mousePos -= targetSize / 2.f;
    mousePos = mouseToWorldSpace(mousePos, camEnt, targetSize);

    glm::vec3 worldPos = { mousePos.x, 0.f, -mousePos.y };
    worldPos += camEnt.getComponent<cro::Transform>().getPosition();

    return worldPos;
}


//----Model browsing and input-----//

struct ModelInfo final
{
    std::filesystem::path path;
    cro::Texture* thumbnail = nullptr;

    enum
    {
        //whether this is a model shipped with the game
        //or with the project - just so we know where to
        //look for the files on load.
        Core, Project,
        Count
    };
    std::int32_t type = Core;
};

static inline void drawModelBrowser(const std::array<std::vector<ModelInfo>, ModelInfo::Count>& modelLists, bool* duplicate)
{
    static constexpr float ThumbWidth = 132.f;

    static const std::array<std::string, ModelInfo::Count> TabNames =
    {
        std::string("Default"), "Project"
    };

    const auto WindowSize = glm::vec2(cro::App::getWindow().getSize());
    const auto DisplaySize = glm::vec2(WindowSize.x - ProjectPanelWidth, getBrowserHeight(WindowSize.y));
    const auto DisplayPos = glm::vec2(ProjectPanelWidth, WindowSize.y - DisplaySize.y);

    const std::int32_t ColumnCount = static_cast<std::int32_t>(DisplaySize.x / ThumbWidth) - 1;

    ImGui::SetNextWindowSize(DisplaySize);
    ImGui::SetNextWindowPos(DisplayPos);

    ImGui::Begin("Model Browser", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBringToFrontOnFocus);
    if (duplicate)
    {
        ImGui::Checkbox("Duplicate to both scenes", duplicate);
        helpMarker("Add models to both day and night skyboxes. If this is unchecked then models will only be added to the active view");
    }

    if (ImGui::BeginTabBar("##model_tabs"))
    {
        std::int32_t i = 0;
        for (const auto& models : modelLists)
        {
            if (ImGui::BeginTabItem(TabNames[i++].c_str()))
            {
                ImGui::BeginChild("##child", { -1.f, 0.f });
                std::int32_t j = 0;
                for (const auto& info : models)
                {
                    const std::string uid = std::to_string(j++);

                    //hmmm seems there's not way to hide the scrollbar for children
                    ImGui::BeginChild(("##" + uid).c_str(), { ThumbWidth, ThumbWidth }, ImGuiChildFlags_Borders);
                    ImGui::Text("%s", U8PATH_CAST(info.path.filename()));
                    if (info.thumbnail)
                    {
                        ImGui::Image(*info.thumbnail, { 96.f, 96.f }, { 0.f, 1.f }, { 1.f, 0.f });

                        if (ImGui::IsItemHovered() //othwerise we get double clicked for entire frame...
                            && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)
                            && info.type == ModelInfo::Project)
                        {
                            //open model edit window
                            auto* msg = cro::App::postMessage<ModelBrowserEvent>(MessageID::ModelMessage);
                            msg->type = ModelBrowserEvent::Edit;
                            msg->info = &info;
                        }

                        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID))
                        {
                            //set payload to carry the model info
                            ImGui::SetDragDropPayload("MODEL", &info, sizeof(ModelInfo));

                            //display preview
                            ImGui::Text("%s", U8PATH_CAST(info.path.filename()));
                            if (info.thumbnail)
                            {
                                ImGui::Image(*info.thumbnail, { 64.f, 64.f }, { 0.f, 1.f }, { 1.f, 0.f });
                            }
                            ImGui::EndDragDropSource();
                        }

                        //right click options
                        if (info.type == ModelInfo::Project)
                        {
                            if (ImGui::BeginPopupContextItem(("##pop" + uid).c_str()))
                            {
                                if (ImGui::Selectable("Edit"))
                                {
                                    auto* msg = cro::App::postMessage<ModelBrowserEvent>(MessageID::ModelMessage);
                                    msg->type = ModelBrowserEvent::Edit;
                                    msg->info = &info;
                                }
                                if (ImGui::Selectable("Delete"))
                                {
                                    auto* msg = cro::App::postMessage<ModelBrowserEvent>(MessageID::ModelMessage);
                                    msg->type = ModelBrowserEvent::Delete;
                                    msg->info = &info;
                                }
                                ImGui::EndPopup();
                            }
                        }
                    }
                    ImGui::EndChild();
                    toolTip(info.path.filename().string() + "\nDouble click to edit\nRight click for options");
                    ImGui::SameLine();
                    if ((j % ColumnCount) == 0)
                    {
                        ImGui::NewLine();
                    }
                }

                ImGui::EndChild();
                ImGui::EndTabItem();
            }
        }

        ImGui::EndTabBar();
    }

    //to get drag/drop result use ImGui::BeginDragDropTargetViewport()
    //which isn't checked here as the result may be state-specific eg,
    //different between the hole editor and skybox editor
    
    ImGui::End();
}

//manages the lifetime of temp data while we import
struct ModelMetaData final
{
    cro::Detail::ModelBinary::HeaderV2 modelHeader;
    cro::Detail::ModelBinary::MeshHeader meshHeader;

    std::vector<std::uint32_t> indexSizes;
    std::vector<std::uint32_t> indexData;

    //skeleton output
    cro::Detail::ModelBinary::SkeletonHeaderV2 skelHeader;
    std::vector<cro::Detail::ModelBinary::SerialAnimation> animations;
    std::vector<cro::Detail::ModelBinary::SerialNotification> notifications;
    std::vector<cro::Detail::ModelBinary::SerialAttachment> attachments;
    std::vector<float> inverseBindPose;
};

cro::Detail::ModelBinary::BinaryDataCollection prepareModelBinary(const cro::GltfImport::ImportResult& src, ModelMetaData&);
void prepareModelAnimation(const cro::Skeleton& skel, cro::Detail::ModelBinary::BinaryDataCollection&, ModelMetaData&); //data collection is result of previous call to prepareModelBinary()