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

#include "MenuState.hpp"
#include "MenuSoundDirector.hpp"
#include "Utility.hpp"
#include "CommandIDs.hpp"
#include "MenuConsts.hpp"
#include "MenuCallbacks.hpp"
#include "PoissonDisk.hpp"
#include "GolfCartSystem.hpp"
#include "NameScrollSystem.hpp"
#include "CloudSystem.hpp"
#include "MessageIDs.hpp"
#include "SharedProfileData.hpp"
#include "spooky2.hpp"
#include "Clubs.hpp"
#include "Career.hpp"
#include "League.hpp"
#include "RopeSystem.hpp"
#include "LightmapProjectionSystem.hpp"
#include "FireworksSystem.hpp"
#include "InterpolationSystem.hpp"
#include "BehaviourRabbit.hpp"
#include "../Colordome-32.hpp"
#include "../ErrorCheck.hpp"
#include "../WebsocketServer.hpp"
#include "server/ServerPacketData.hpp"

#include <Achievements.hpp>
#include <AchievementStrings.hpp>
#include <CompetitionLeague.hpp>
#include <Social.hpp>
#include <Timeline.hpp>

#ifdef USE_GNS
#include <SteamBeta.hpp>
#endif

#include <crogine/audio/AudioScape.hpp>
#include <crogine/audio/AudioMixer.hpp>
#include <crogine/core/App.hpp>
#include <crogine/core/GameController.hpp>
#include <crogine/core/Mouse.hpp>
#include <crogine/gui/Gui.hpp>
#include <crogine/detail/GlobalConsts.hpp>
#include <crogine/graphics/SpriteSheet.hpp>
#include <crogine/graphics/SphereBuilder.hpp>
#include <crogine/util/String.hpp>
#include <crogine/util/Random.hpp>
#include <crogine/util/Wavetable.hpp>

#include <crogine/ecs/InfoFlags.hpp>
#include <crogine/ecs/components/ShadowCaster.hpp>
#include <crogine/ecs/components/Transform.hpp>
#include <crogine/ecs/components/Text.hpp>
#include <crogine/ecs/components/Camera.hpp>
#include <crogine/ecs/components/CommandTarget.hpp>
#include <crogine/ecs/components/Sprite.hpp>
#include <crogine/ecs/components/Drawable2D.hpp>
#include <crogine/ecs/components/Callback.hpp>
#include <crogine/ecs/components/AudioEmitter.hpp>
#include <crogine/ecs/components/UIInput.hpp>
#include <crogine/ecs/components/ParticleEmitter.hpp>
#include <crogine/ecs/components/SpriteAnimation.hpp>

#include <crogine/ecs/systems/TextSystem.hpp>
#include <crogine/ecs/systems/CameraSystem.hpp>
#include <crogine/ecs/systems/CommandSystem.hpp>
#include <crogine/ecs/systems/SpriteAnimator.hpp>
#include <crogine/ecs/systems/SkeletalAnimator.hpp>
#include <crogine/ecs/systems/SpriteSystem2D.hpp>
#include <crogine/ecs/systems/SpriteSystem3D.hpp>
#include <crogine/ecs/systems/RenderSystem2D.hpp>
#include <crogine/ecs/systems/ShadowMapRenderer.hpp>
#include <crogine/ecs/systems/UISystem.hpp>
#include <crogine/ecs/systems/UIElementSystem.hpp>
#include <crogine/ecs/systems/CallbackSystem.hpp>
#include <crogine/ecs/systems/ModelRenderer.hpp>
#include <crogine/ecs/systems/ParticleSystem.hpp>
#include <crogine/ecs/systems/BillboardSystem.hpp>
#include <crogine/ecs/systems/AudioSystem.hpp>
#include <crogine/ecs/systems/AudioPlayerSystem.hpp>

#include <cstring>

using namespace cl;

namespace
{
#include "shaders/CelShader.inl"
#include "shaders/BillboardShader.inl"
//#include "shaders/ClothShader.inl"
#include "shaders/CloudShader.inl"
#include "shaders/Glass.inl"
#include "shaders/ShaderIncludes.inl"
#include "shaders/ShadowMapping.inl"
#include "shaders/ShopItems.inl"
#include "shaders/Lantern.inl"
#include "shaders/Weather.inl"
#include "shaders/WireframeShader.inl"

    constexpr std::array<MenuSky, TimeOfDay::Count> Skies =
    {
        MenuSky(glm::vec3(-0.2505335f, 0.62932f, 0.590418f), cro::Colour(0.396f, 0.404f, 0.698f, 1.f),       cro::Colour(0.004f, 0.035f, 0.105f,1.f),        cro::Colour(0.176f,0.239f,0.321f,1.f),          1.f),
        MenuSky(glm::vec3(-0.505335f,0.600000f,0.590418f),   cro::Colour(0.565738f,0.498943f,0.877451f,1.f), cro::Colour(0.817771f,0.716792f,0.931373f,1.f), cro::Colour(0.882353f,0.612660f,0.423875f,1.f), 0.252f),
        MenuSky(glm::vec3(-0.2505335f, 1.62932f, 0.590418f), cro::Colour(1.f,1.f,1.f,1.f),                   cro::Colour(0.723f, 0.847f, 0.792f, 1.f),       cro::Colour(1.f, 0.973f, 0.882f, 1.f),          0.f),
        MenuSky(glm::vec3(0.505335f,0.629320f,0.590418f),    cro::Colour(0.473237f,0.403427f,0.799020f,1.f), cro::Colour(0.710784f,0.546615f,0.400687f,1.f), cro::Colour(0.877451f,0.742618f,0.288182f,1.f), 0.252f)
    };

    const std::unordered_map<std::string, std::string> MissingCourses =
    {
        std::make_pair("course_13", "Requires Adventurer DLC"),
        std::make_pair("course_14", "Requires Putt-Stop DLC"),
        std::make_pair("course_15", "Requires Craewall DLC"),
        std::make_pair("course_16", "Requires Craewall DLC"),
    };

    bool checkCommandLine = true;

    /*ImVec4 C(1.f, 1.f, 1.f, 1.f);
    float strength = 0.f;*/

    void refreshCourseAchievements()
    {
        //TODO HMMMMMM the stat IDs aren't in order for non-gns
#ifdef USE_GNS
        constexpr std::int32_t MaxStat = StatID::Course12Complete;
#else
        constexpr std::int32_t MaxStat = StatID::Course10Complete;
#endif
        bool awarded = true;
        for (std::int32_t i = StatID::Course01Complete; i < MaxStat + 1; ++i)
        {
            if (Achievements::getStat(StatStrings[i])->value == 0)
            {
                awarded = false;
            }
            else
            {
                //used to retroactively award the achievements
                Achievements::awardAchievement(AchievementStrings[AchievementID::Complete01 + (i - StatID::Course01Complete)]);
            }
        }
        if (awarded)
        {
            Achievements::awardAchievement(AchievementStrings[AchievementID::GrandTour]);
        }
    }
}

MainMenuContext::MainMenuContext(MenuState* state)
{
    uiScene = &state->m_uiScene;
    currentMenu = &state->m_currentMenu;
    menuEntities = state->m_menuEntities.data();

    menuPositions = state->m_menuPositions.data();
    viewScale = &state->m_viewScale;
    sharedData = &state->m_sharedData;
}

MenuState::MenuState(cro::StateStack& stack, cro::State::Context context, SharedStateData& sd, SharedProfileData& sp)
    : cro::State            (stack, context),
    m_sharedData            (sd),
    m_profileData           (sp),
    m_connectedClientCount  (0),
    m_connectedPlayerCount  (0),
    m_canActive             (false),
    m_textChat              (m_uiScene, sd),
    //m_voiceChat             (m_sharedData),
    m_matchMaking           (context.appInstance.getMessageBus(), checkCommandLine),
    m_uiScene               (context.appInstance.getMessageBus(), 1024),
    m_backgroundScene       (context.appInstance.getMessageBus(), 512/*, cro::INFO_FLAG_SYSTEMS_ACTIVE*/),
    m_avatarScene           (context.appInstance.getMessageBus(), 1536/*, cro::INFO_FLAG_SYSTEMS_ACTIVE*/),
    m_scaleBuffer           ("PixelScale"),
    m_resolutionBuffer      ("ScaledResolution"),
    m_windBuffer            ("WindValues"),
    m_selectedDisplayMember (0),
    m_lobbyExpansion        (0.f),
    m_avatarCallbacks       (std::numeric_limits<std::uint32_t>::max(), std::numeric_limits<std::uint32_t>::max()),
    m_currentMenu           (MenuID::Main),
    m_prevMenu              (MenuID::Main),
    m_viewScale             (1.f),
    m_scrollSpeed           (1.f),
    m_serverMapAvailable    (true),
    m_avUpdateCount         (0),
    m_lobbyDirty            (false),
    m_lobbyMenu             (*this, sd)
{
    m_uiScene.setTitle("Menu UI");
    m_backgroundScene.setTitle("Menu Background");
    m_avatarScene.setTitle("Menu Avatars");

    Timeline::setGameMode(Timeline::GameMode::LoadingScreen);
    Timeline::setTimelineDesc("Main Menu");

    //reset controller and mouse status
    for (auto i = 0; i < 4; ++i)
    {
        cro::GameController::applyDSTriggerEffect(i, cro::GameController::DSTriggerBoth, {});
    }
    if (cro::App::getWindow().getMouseCaptured())
    {
        cro::App::getWindow().setMouseCaptured(false);
    }

    checkCommandLine = false;
    sd.courseData = &m_sharedCourseData;
    sd.baseState = StateID::Menu;
    sd.activeResources = &m_resources;
    //sd.leagueRoundID = LeagueRoundID::Club; //leave this and let selecting freeplay set it - that way the career menu can return to last league selected
    sd.preferredClubSet = std::clamp(sd.preferredClubSet, 0, 2);
    sd.clubSet = sd.preferredClubSet;
    Club::setClubLevel(sd.preferredClubSet);

    std::fill(m_readyState.begin(), m_readyState.end(), false);
    sd.minimapData = {};

    //auto size = glm::vec2(GolfGame::getActiveTarget()->getSize());
    m_viewScale = glm::vec2(getViewScale());

    Achievements::setActive(true);

    //launches a loading screen (registered in MyApp.cpp)
    CRO_ASSERT(!isCached(), "Don't use loading screen on cached states!");
    sd.clientConnection.launchThread(); //pumps any message queue while we wait for loading to complete
    context.mainWindow.loadResources([this, &context, &sd]() {
#ifdef USE_GNS
        sd.clientConnection.netClient.warningCallback = [&](const std::string& msg) {m_textChat.printToScreen(msg, CD32::Colours[CD32::Red]); };
        Social::findLeaderboards(Social::BoardType::Courses);

        //cached menu states depend on steam stats being
        //up to date so this hacks in a delay and pumps the callback loop
        cro::Clock cl;
        while (cl.elapsed().asSeconds() < 3.5f)
        {
            //seems excessive but if we don't at least request
            //the monthly scores the menu crashes in the lobby
            Achievements::update();
        }
        CompetitionLeague::refreshTotal(CompetitionLeague::getCourseIndex());
#ifndef DEMO
        checkBeta();
#endif
#endif

        updateUnlockedItems(); //do this before attempting to load the assets...
        addSystems();
        loadAssets();
        auto rootNode = createScene();
        setVoiceCallbacks();

        cacheState(StateID::Unlock);
        cacheState(StateID::Options);
        cacheState(StateID::Profile);
        cacheState(StateID::Practice);
        cacheState(StateID::Career);
        cacheState(StateID::Tournament);
        cacheState(StateID::ProLeague);
        cacheState(StateID::EditTournament);
        cacheState(StateID::FreePlay);
        //cacheState(StateID::Keyboard);
        cacheState(StateID::Leaderboard);
        cacheState(StateID::League);
        cacheState(StateID::News);
        cacheState(StateID::Stats);
        cacheState(StateID::PlayerManagement);
        cacheState(StateID::Shop);
        cacheState(StateID::ClubInfo);

        context.mainWindow.setCursorVisible(true);

        //sd.inputBinding.controllerID = 0;
        sd.mapDirectory = m_sharedCourseData.courseData[courseOfTheMonth()].directory;

        sd.clientConnection.ready = false;

        //remap the selected ball model indices - this is always applied
        //as the avatar IDs are loaded from the config, above
        for (auto i = 0u; i < ConstVal::MaxPlayers; ++i)
        {
            auto idx = indexFromBallID(m_sharedData.localConnectionData.playerData[i].ballID);

            if (idx == -1
                || idx >= m_profileData.ballDefs.size()) //checks we're not trying to load a locked ball
            {
                m_sharedData.localConnectionData.playerData[i].ballID = 0;
            }
        }

        //if we returned from a career game create a delayed
        //entity to push the correct state
        if (sd.gameMode == GameMode::Career
            || sd.gameMode == GameMode::Tournament
            || sd.competitionLeague)
        {
            const auto state = sd.gameMode == GameMode::Career ? 
                StateID::Career : 
                sd.competitionLeague ? StateID::ProLeague : StateID::Tournament;

            auto entity = m_uiScene.createEntity();
            entity.addComponent<cro::Callback>().active = true;
            entity.getComponent<cro::Callback>().function =
                [&, state](cro::Entity e, float)
                {
                    e.getComponent<cro::Callback>().active = false;
                    m_uiScene.destroyEntity(e);

                    requestStackPush(state);
                };

            //scales down main menu
            auto ent = m_uiScene.createEntity();
            ent.addComponent<cro::Callback>().active = true;
            ent.getComponent<cro::Callback>().setUserData<float>(1.f);
            ent.getComponent<cro::Callback>().function =
                [&](cro::Entity e, float dt)
                {
                    auto& currTime = e.getComponent<cro::Callback>().getUserData<float>();
                    currTime = std::max(0.f, currTime - (dt * 2.f));

                    const float scale = cro::Util::Easing::easeInCubic(currTime);
                    m_menuEntities[MenuID::Main].getComponent<cro::Transform>().setScale(glm::vec2(scale, 1.f));

                    if (currTime == 0)
                    {
                        e.getComponent<cro::Callback>().active = false;
                        m_uiScene.destroyEntity(e);
                    }
                };

            sd.clientConnection.connected = false;
            sd.clientConnection.connectionID = ConstVal::NullValue;
            sd.clientConnection.ready = false;
            sd.clientConnection.netClient.disconnect();
        }

        //reset the state if we came from the tutorial (this is
        //also set if the player quit the game from the pause menu)
        if ((sd.gameMode != GameMode::FreePlay
            || sd.quickplayOpponents != 0 //we were playing quickplay
            || sd.activeTournament != TournamentIndex::NullVal) //or a tournament (although the above ought to be set to 1 in this case...)
            && !sd.competitionLeague)
        {
            if (sd.gameMode == GameMode::Tutorial)
            {
                //show further tip
                sd.errorMessage = "more_info";
                requestStackPush(StateID::MessageOverlay);
            }

            //m_voiceChat.disconnect();

            sd.serverInstance.stop();
            sd.hosting = false;

            sd.gameMode = GameMode::FreePlay;
            sd.clientConnection.connected = false;
            sd.clientConnection.connectionID = ConstVal::NullValue;
            sd.clientConnection.ready = false;
            sd.clientConnection.netClient.disconnect();

            sd.mapDirectory = m_sharedCourseData.courseData[courseOfTheMonth()].directory;

            sd.reverseCourse = 0;
            sd.nightTime = 0;
            sd.weatherType = WeatherType::Clear;
        }
        sd.quickplayOpponents = 0; //make sure to always reset this
        sd.activeTournament = TournamentIndex::NullVal; //make sure to always reset this
        sd.competitionLeague = false;

        //we returned from a previous game (this will have been disconnected above, otherwise)
        if (sd.clientConnection.connected)
        {
            //repopulate the display list
            struct SortData final
            {
                std::uint8_t client = 0;
                std::uint8_t player = 0;
                std::int32_t team = -1;
            };
            std::vector<SortData> displayMembers;
            for (auto i = 0u; i < m_sharedData.connectionData.size(); ++i)
            {
                for (auto j = 0u; j < m_sharedData.connectionData[i].playerCount; ++j)
                {
                    auto& dm = displayMembers.emplace_back();
                    dm.client = i;
                    dm.player = j;
                    dm.team = m_sharedData.connectionData[i].playerData[j].teamIndex;
                }
            }
            std::sort(displayMembers.begin(), displayMembers.end(),
                [](const SortData& a, const SortData& b)
                {
                    if (a.team == b.team)
                    {
                        if (a.client == b.client)
                        {
                            return a.player < b.player;
                        }
                        return a.client < b.client;
                    }
                    return a.team < b.team;
                });

            for (const auto& [client, player, _] : displayMembers)
            {
                m_displayOrder.emplace_back(client, player);
            }

            updateLobbyAvatars();
            createPreviousScoreCard(rootNode);

            //switch to lobby view - send as a command
            //to ensure it's delayed by a frame
            cro::Command cmd;
            cmd.targetFlags = CommandID::Menu::RootNode;
            cmd.action = [&](cro::Entity e, float)
                {
                    m_uiScene.getSystem<cro::UISystem>()->setActiveGroup(MenuID::Dummy);
#ifdef NEW_LOBBY
                    m_menuEntities[m_currentMenu].getComponent<cro::Callback>().getUserData<MenuData>().targetMenu = MenuID::LobbyV2;
#else
                    m_menuEntities[m_currentMenu].getComponent<cro::Callback>().getUserData<MenuData>().targetMenu = MenuID::Lobby;
#endif
                    m_menuEntities[m_currentMenu].getComponent<cro::Callback>().active = true;

                    //we also want to delay this so let's do it here
                    for (const auto& cd : sd.connectionData)
                    {
                        if (cd.playerCount)
                        {
                            updateRemoteContent(cd);
                        }
                    }
                };
            m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);

            std::int32_t spriteID = 0;
            cro::String connectionString;

            if (m_sharedData.hosting)
            {
                spriteID = SpriteID::StartGame;
                connectionString = "Hosting on: localhost:" + std::to_string(ConstVal::GamePort);

                //auto ready up if host
                m_sharedData.clientConnection.netClient.sendPacket(
                    PacketID::LobbyReady, std::uint16_t(m_sharedData.clientConnection.connectionID << 8 | std::uint8_t(1)),
                    net::NetFlag::Reliable, ConstVal::NetChannelReliable);


                //set the course selection menu
                addCourseSelectButtons();

                //send a UI refresh to correctly place buttons
                glm::vec2 size(GolfGame::getActiveTarget()->getSize());
                cmd.targetFlags = CommandID::Menu::UIElement;
                cmd.action =
                    [&, size](cro::Entity e, float)
                    {
                        const auto& element = e.getComponent<UIElement>();
                        auto pos = element.absolutePosition;
                        pos += element.relativePosition * size / m_viewScale;

                        pos.x = std::floor(pos.x);
                        pos.y = std::floor(pos.y);

                        e.getComponent<cro::Transform>().setPosition(glm::vec3(pos, element.depth));
                    };
                m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);


                //send the initially selected map/course
                m_sharedData.mapDirectory = m_sharedCourseData.courseData[m_sharedData.courseIndex].directory;
                auto data = serialiseString(m_sharedData.mapDirectory);
                m_sharedData.clientConnection.netClient.sendPacket(PacketID::MapInfo, data.data(), data.size(), net::NetFlag::Reliable, ConstVal::NetChannelStrings);

                //create a new lobby - message handler makes sure everyone joins it
                //TODO - if the updated method works, note that clients other than the
                //host don't actually join the steam lobby
                m_matchMaking.createLobby(ConstVal::MaxClients, Server::GameMode::Golf);
            }
            else
            {
                spriteID = SpriteID::ReadyUp;
                connectionString = "Connected to: " + m_sharedData.targetIP + ":" + std::to_string(ConstVal::GamePort);
            }
            refreshLobbyButtons(); //makes sure indices point to correct target

            cmd.targetFlags = CommandID::Menu::ReadyButton;
            cmd.action = [&, spriteID](cro::Entity e, float)
                {
                    e.getComponent<cro::Sprite>() = m_sprites[spriteID];
                    e.getComponent<cro::UIInput>().area = m_sprites[spriteID].getTextureBounds();
                };
            m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);

            cmd.targetFlags = CommandID::Menu::ServerInfo;
            cmd.action = [connectionString](cro::Entity e, float)
                {
                    e.getComponent<cro::Text>().setString(connectionString);
                };
            m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);
        }
        else
        {
            //we ought to be resetting previous data here?
            for (auto& cd : m_sharedData.connectionData)
            {
                cd.playerCount = 0;

                for (auto& p : cd.playerData)
                {
                    p.teamIndex = -1;
                }
            }
            m_sharedData.hosting = false;

            //we might have switched here from an invite received while in the clubhouse
            if (m_sharedData.inviteID)
            {
                //do this via message handler to allow state to fully load
                auto* msg = postMessage<MatchMaking::Message>(MatchMaking::MessageID);
                msg->gameType = Server::GameMode::Golf;
                msg->hostID = m_sharedData.inviteID;
                msg->type = MatchMaking::Message::LobbyInvite;
            }
        }
        m_sharedData.inviteID = 0;
        m_sharedData.lobbyID = 0;
        });
    sd.clientConnection.quitThread();
    Timeline::setGameMode(Timeline::GameMode::Menu);

    //make sure to send this if we re-populated it returning to the menu from the game
    if (!m_displayOrder.empty()
        && m_sharedData.hosting)
    {
        refreshDisplayMembers();
    }

#ifndef __APPLE__
#ifndef DEMO
    //registerCommand("tree_ed", [&](const std::string&)
    //    {
    //        if (getStateCount() == 1)
    //        {
    //            requestStackPush(StateID::Bush);
    //        }
    //    });

    registerCommand("clubhouse", [&](const std::string&)
        {
            if (getStateCount() == 1
                && m_currentMenu == MenuID::Main)
            {
                //forces clubhouse state to clear any existing net connection
                m_sharedData.gameMode = GameMode::FreePlay;

                m_sharedData.courseIndex = 0;

                requestStackClear();
                requestStackPush(StateID::Clubhouse);
            }
            else
            {
                cro::Console::print("Must be on main menu to launch clubhouse");
            }
        });

    registerCommand("designer", [&](const std::string&)
        {
            if (getStateCount() == 1
                && m_currentMenu == MenuID::Main)
            {
                requestStackClear();
                requestStackPush(StateID::Playlist);
            }
            else
            {
                cro::Console::print("Must be on main menu to launch designer");
            }
        });
#endif
#endif
#ifdef USE_GNS
    //registerCommand("restore_xp", [](const std::string&)
    //    {
    //        bunnage();
    //    });
#else
    registerCommand("connect", [&](const std::string& address)
        {
            if (getStateCount() != 1)
            {
                return;
            }

            if (!address.empty())
            {
                m_sharedData.targetIP = address;
                if (!m_sharedData.clientConnection.connected)
                {
                    m_matchMaking.joinGame(0, Server::GameMode::Golf);
                }
                else
                {
                    cro::Console::print("Already connected to a host");
                }
            }
            else
            {
                cro::Console::print("Usage: connect <dest_address> eg connect 255.255.255.255");
            }
        });
#endif
    registerCommand("sv_team_mode", [&](const std::string& param)
        {
            if (param == "1")
            {
                if (m_sharedData.hosting
                    && m_sharedData.clientConnection.connected)
                {
                    m_sharedData.teamMode = 1;
                    m_sharedData.clientConnection.netClient.sendPacket(
                        PacketID::TeamMode, m_sharedData.teamMode, net::NetFlag::Reliable, ConstVal::NetChannelReliable);

                    cro::Console::print("Team mode set to 1");

                    //updates team index assignments
                    updateLobbyAvatars();
                }
                else
                {
                    cro::Console::print("Not connected to a lobby");
                }
            }
            else if (param == "0")
            {

                if (m_sharedData.hosting
                    && m_sharedData.clientConnection.connected)
                {
                    m_sharedData.teamMode = 0;
                    m_sharedData.clientConnection.netClient.sendPacket(
                        PacketID::TeamMode, m_sharedData.teamMode, net::NetFlag::Reliable, ConstVal::NetChannelReliable);

                    cro::Console::print("Team mode set to 0");
                }
            }
            else
            {
                cro::Console::print("Usage: sv_team_mode <0|1>");
            }
        });

    registerCommand("sv_snek_enable", [&](const std::string& param) 
        {
            if (param == "1")
            {
                if (m_sharedData.hosting
                    && m_sharedData.clientConnection.connected)
                {
                    constexpr std::uint16_t d = (std::uint8_t(RuleMod::Snek) << 8) | std::uint8_t(1);
                    m_sharedData.clientConnection.netClient.sendPacket(PacketID::RuleMod, d, net::NetFlag::Reliable, ConstVal::NetChannelReliable);

                    cro::Console::print("snek enabled");
                }
            }
            else if (param == "0")
            {
                if (m_sharedData.hosting
                    && m_sharedData.clientConnection.connected)
                {
                    //yes, OR'ing 0 is redundant, but it's explicit
                    constexpr std::uint16_t d = (std::uint8_t(RuleMod::Snek) << 8) | std::uint8_t(0);
                    m_sharedData.clientConnection.netClient.sendPacket(PacketID::RuleMod, d, net::NetFlag::Reliable, ConstVal::NetChannelReliable);

                    cro::Console::print("snek disabled");
                }
            }
            else
            {
                cro::Console::print("Usage: sv_snek_enable <0|1>");
            }
        });

    registerCommand("sv_bigballs_enable", [&](const std::string& param)
        {
            if (param == "1")
            {
                if (m_sharedData.hosting
                    && m_sharedData.clientConnection.connected)
                {
                    constexpr std::uint16_t d = (std::uint8_t(RuleMod::BigBalls) << 8) | std::uint8_t(1);
                    m_sharedData.clientConnection.netClient.sendPacket(PacketID::RuleMod, d, net::NetFlag::Reliable, ConstVal::NetChannelReliable);

                    cro::Console::print("big balls enabled");
                }
            }
            else if (param == "0")
            {
                if (m_sharedData.hosting
                    && m_sharedData.clientConnection.connected)
                {
                    //yes, OR'ing 0 is redundant, but it's explicit
                    constexpr std::uint16_t d = (std::uint8_t(RuleMod::BigBalls) << 8) | std::uint8_t(0);
                    m_sharedData.clientConnection.netClient.sendPacket(PacketID::RuleMod, d, net::NetFlag::Reliable, ConstVal::NetChannelReliable);

                    cro::Console::print("big balls disabled");
                }
            }
            else
            {
                cro::Console::print("Usage: sv_bigballs_enable <0|1>");
            }
        });

    registerCommand("sv_group_mode", [&](const std::string& param)
        {
            const std::array GroupStrings =
            {
                std::string("None"),
                std::string("Even"),
                std::string("One"),
                std::string("Two"),
                std::string("Three"),
                std::string("Four"),
            };

            const auto updateServer = [&]()
                {
                    if (m_sharedData.hosting
                        && m_sharedData.clientConnection.connected)
                    {
                        /*m_sharedData.clientConnection.netClient.sendPacket(
                            PacketID::TeamMode, m_sharedData.groupMode, net::NetFlag::Reliable, ConstVal::NetChannelReliable);*/
                        m_sharedData.clientConnection.netClient.sendPacket(
                            PacketID::GroupMode, m_sharedData.groupMode, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
                    }
                    cro::Console::print("Grouping set to " + GroupStrings[m_sharedData.groupMode]);

                    m_sharedData.groupMode = ClientGrouping::None;
                };

            if (param == "0")
            {
                m_sharedData.groupMode = ClientGrouping::None;
                updateServer();
            }
            else if (param == "even")
            {
                m_sharedData.groupMode = ClientGrouping::Even;
                updateServer();
            }
            else if (param == "1")
            {
                m_sharedData.groupMode = ClientGrouping::One;
                updateServer();
            }
            else if (param == "2")
            {
                m_sharedData.groupMode = ClientGrouping::Two;
                updateServer();
            }
            else if (param == "3")
            {
                m_sharedData.groupMode = ClientGrouping::Three;
                updateServer();
            }
            else if (param == "4")
            {
                m_sharedData.groupMode = ClientGrouping::Four;
                updateServer();
            }
            else
            {
                cro::Console::print("Usage: group_mode <mode>");
                cro::Console::print("Possible Modes:");
                cro::Console::print("0: Disable Grouping");
                cro::Console::print("even: Balanced Grouping");
                cro::Console::print("1: 1 Player Per Group");
                cro::Console::print("2: 2 Players Per Group");
                cro::Console::print("3: 3 Players Per Group");
                cro::Console::print("4: 4 Players Per Group");
            }
        });


#if defined USE_WORKSHOP && !defined SDL_PLATFORM_APPLE && !defined DEMO
    if (!Social::isSteamdeck())
    {
        registerCommand("workshop",
            [&](const std::string&)
            {
                requestStackClear();
                requestStackPush(StateID::Workshop);
            });
    }
#endif

    WebSock::broadcastPacket(Social::setStatus(Social::InfoID::Menu, { "Main Menu" }));
    Social::setGroup(0); //hmm should we only do this if we're not connected?
    m_textChat.setBackgroundAlpha(0.7f);

    //registerWindow([&]()
    //    {
    //        if (ImGui::Begin("buns"))
    //        {
    //            auto size = glm::vec2(LabelTextureSize);
    //            for (const auto& t : m_sharedData.nameTextures)
    //            {
    //                ImGui::Image(t.getTexture(), { size.x, size.y }, { 0.f, 1.f }, { 1.f, 0.f });
    //                ImGui::SameLine();
    //            }
    //        }
    //        ImGui::End();
    //    });

#ifdef CRO_DEBUG_
#ifdef USE_GNS
    registerCommand("dump_monthly", [](const std::string&) {Social::dumpMonthlyToText(); });
#endif

#endif
    //registerWindow([&]() 
    //    {
    //        if (ImGui::Begin("buns"))
    //        {
    //            /*for (auto i = 0u; i < cro::GameController::getControllerCount(); ++i)
    //            {
    //                ImGui::Text("%s", cro::GameController::getName(i).c_str());
    //            }*/
    //            for (auto i = 0u; i < m_displayOrder.size(); ++i)
    //            {
    //                ImGui::Text("%s", (const char*)m_sharedData.connectionData[m_displayOrder[i].client].playerData[m_displayOrder[i].player].name.toUtf8().c_str());
    //                if (i == m_selectedDisplayMember)
    //                {
    //                    ImGui::SameLine();
    //                    ImGui::Text("X");
    //                }
    //            }
    //            if (!m_displayOrder.empty())
    //            {
    //                ImGui::PushItemWidth(70.f);
    //                if (ImGui::InputInt("Selected", reinterpret_cast<int*>(&m_selectedDisplayMember)))
    //                {
    //                    m_selectedDisplayMember %= m_displayOrder.size();
    //                }
    //                ImGui::PopItemWidth();
    //                ImGui::SameLine();
    //                if (ImGui::Button("Up"))
    //                {
    //                    moveDisplayMemberUp();
    //                }
    //                ImGui::SameLine();
    //                if (ImGui::Button("Down"))
    //                {
    //                    moveDisplayMemberDown();
    //                }
    //            }
    //        }
    //        ImGui::End();
    //    });

    createDebugWindows();
    cro::App::getInstance().resetFrameTime();
    simulate(0.f);

    //check career achievement
    {
        std::int32_t bestCount = 0;
        for (auto i = 0u; i < /*Career::MaxLeagues*/6; ++i) //we only want the 6 included leagues, not the DLC
        {
            const auto pos = Career::instance(m_sharedData).getLeagueTables()[i].getCurrentBest();
            bestCount += pos;
            //LogI << "League " << (i + 1) << " rank is " << pos << std::endl;
        }

        if (bestCount == 6)
        {
            Achievements::awardAchievement(AchievementStrings[AchievementID::AllTime]);
            //LogI << "Awarded All Time Career Achievement" << std::endl;
        }
        /*else
        {
            LogI << "Career Gold Leagues is " << bestCount << std::endl;
        }*/
    }



    //registerWindow([this]()
    //{
    //    ImGui::Begin("leagues");
    //    for (auto i = 0; i < 8; ++i)
    //    {
    //        const auto& leagueData = Career::instance(m_sharedData).getLeagueData()[i];
    //        const auto& league = Career::instance(m_sharedData).getLeagueTables()[i];

    //        ImGui::Text("%d, %s", leagueData.leagueID, leagueData.title.toUtf8().data());
    //        ImGui::Text("Iter: %d", league.getCurrentIteration());
    //    }

    //    ImGui::End();
    //});
}

MenuState::~MenuState()
{
    //these MUST be cleared as they hold a reference to this state's resources    
    m_profileData.ballDefs.clear();
    m_profileData.hairDefs.clear();
    m_profileData.avatarDefs.clear();

    m_profileData.profileMaterials.reset();

    m_sharedData.courseData = nullptr;
    m_sharedData.activeResources = nullptr;
#ifdef USE_GNS
    m_sharedData.clientConnection.netClient.warningCallback = {};
#endif
}

//public
bool MenuState::handleEvent(const cro::Event& evt)
{
    const auto startCan = 
        [&]()
        {
            cro::Command cmd;
            cmd.targetFlags = CommandID::Menu::CanControl;
            cmd.action = [&](cro::Entity e, float)
                {
                    auto& d = e.getComponent<cro::Callback>().getUserData<CanControl>();
                    d.active = true;
                    d.idx = 0;

                    m_uiScene.getActiveCamera().getComponent<cro::Camera>().active = true;
                };
            m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);
        };
    const auto endCan = 
        [&]()
        {
            //TODO check this is actually active first
            cro::Command cmd;
            cmd.targetFlags = CommandID::Menu::CanControl;
            cmd.action = [&](cro::Entity e, float)
                {
                    auto& d = e.getComponent<cro::Callback>().getUserData<CanControl>();
                    
                    //send launch packet
                    const float power = ((d.Max - d.Min) * d.waveTable[d.idx]) + d.Min;
                    m_sharedData.clientConnection.netClient.sendPacket(PacketID::CoinSpawn, power, net::NetFlag::Reliable, ConstVal::NetChannelReliable);

                    d.active = false;
                    d.idx = 0;

                };
            m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);
        };

    const auto doNext = [&]()
        {
            if (m_sharedData.hosting
                && m_currentMenu == MenuID::Lobby)
            {
                if (m_lobbyWindowEntities[LobbyEntityID::HoleSelection].getComponent<cro::Transform>().getScale().x != 0)
                {
                    nextCourse();
                }
                else if (m_lobbyWindowEntities[LobbyEntityID::Info].getComponent<cro::Transform>().getScale().x == 0)
                {
                    nextRules();
                }
            }
            else if (m_currentMenu == MenuID::Avatar)
            {
                auto i = m_rosterMenu.profileIndices[m_rosterMenu.activeIndex];
                i = (i + 1) % m_profileData.playerProfiles.size();
                setProfileIndex(i);
                m_audioEnts[AudioID::Back].getComponent<cro::AudioEmitter>().play();
            }
        };

    const auto doPrev = [&]()
        {
            if (m_sharedData.hosting
                && m_currentMenu == MenuID::Lobby)
            {
                if (m_lobbyWindowEntities[LobbyEntityID::HoleSelection].getComponent<cro::Transform>().getScale().x != 0)
                {
                    prevCourse();
                }
                else if (m_lobbyWindowEntities[LobbyEntityID::Info].getComponent<cro::Transform>().getScale().x == 0)
                {
                    prevRules();
                }
            }
            else if (m_currentMenu == MenuID::Avatar)
            {
                auto i = m_rosterMenu.profileIndices[m_rosterMenu.activeIndex];
                i = (i + (m_profileData.playerProfiles.size() - 1)) % m_profileData.playerProfiles.size();
                setProfileIndex(i);
                m_audioEnts[AudioID::Accept].getComponent<cro::AudioEmitter>().play();
            }
        };

    const auto showOptions = [&]()
        {
            if (m_currentMenu == MenuID::Lobby)
            {
                requestStackPush(StateID::Options);

                if (!m_sharedData.hosting)
                {
                    //unready ourself so the host can't start when we're in the options menu
                    m_readyState[m_sharedData.clientConnection.connectionID] = 0;
                    m_sharedData.clientConnection.netClient.sendPacket(PacketID::LobbyReady,
                        std::uint16_t(m_sharedData.clientConnection.connectionID << 8 | 0),
                        net::NetFlag::Reliable, ConstVal::NetChannelReliable);
                }
            }
        };

    const auto showPlayerManagement = 
        [&]()
        {
            if (m_currentMenu == MenuID::Lobby
                && m_sharedData.hosting)
            {
                requestStackPush(StateID::PlayerManagement);
            }
        };

    const auto setChatHint = //also sets the hint icons for switching courses
        [&](bool controller, std::int32_t joyID)
        {
            cro::Command cmd;
            cmd.targetFlags = CommandID::Menu::ChatHint;
            if (controller)
            {
                cmd.action = 
                    [&](cro::Entity e, float)
                {
                    if (e.hasComponent<cro::Sprite>())
                    {
                        e.getComponent<cro::Transform>().setScale(glm::vec2(1.f));
                        m_uiScene.getActiveCamera().getComponent<cro::Camera>().active = true;
                        if (hasPSLayout(0))
                        {
                            e.getComponent<cro::SpriteAnimation>().play(1);
                        }
                        else
                        {
                            e.getComponent<cro::SpriteAnimation>().play(0);
                        }
                    }
                    else
                    {
                        e.getComponent<cro::Text>().setString("     to Chat");
                    }
                };
            }
            else
            {
                cmd.action =
                    [](cro::Entity e, float)
                {
                    if (e.hasComponent<cro::Sprite>())
                    {
                        e.getComponent<cro::Transform>().setScale(glm::vec2(0.f));
                    }
                    else
                    {
                        e.getComponent<cro::Text>().setString("Press F4 to Chat");
                    }
                };
            }
            m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);

            //minigame button
            cmd.targetFlags = CommandID::Menu::CanButton;
            cmd.action = [controller](cro::Entity e, float)
                {
                    if (controller)
                    {
                        e.getComponent<cro::SpriteAnimation>().play(hasPSLayout(0) ? 1 : 0);
                    }
                    else
                    {
                        e.getComponent<cro::SpriteAnimation>().play(2);
                    }
                };
            m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);

            //update the hint about switching courses
            cmd.targetFlags = CommandID::Menu::CourseHint;
            if (controller)
            {
                cmd.action = [](cro::Entity e, float)
                    {
                        if (e.hasComponent<cro::Sprite>())
                        {
                            e.getComponent<cro::Drawable2D>().setFacing(cro::Drawable2D::Facing::Front);
                            e.getComponent<cro::Callback>().active = true; //updates the animation
                        }
                        else
                        {
                            e.getComponent<cro::Drawable2D>().setFacing(cro::Drawable2D::Facing::Back);
                        }
                    };
            }
            else
            {
                cmd.action = [](cro::Entity e, float)
                    {
                        if (e.hasComponent<cro::Sprite>())
                        {
                            e.getComponent<cro::Drawable2D>().setFacing(cro::Drawable2D::Facing::Back);
                        }
                        else
                        {
                            e.getComponent<cro::Drawable2D>().setFacing(cro::Drawable2D::Facing::Front);
                            e.getComponent<cro::Callback>().active = true; //updates the string
                        }
                    };
            }
            m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);
        };

    const auto quitMenu = 
        [&]()
    {
        switch (m_currentMenu)
        {
        default: break;
        case MenuID::ProfileFlyout:
            //menu handler deals with this
            break;
        case MenuID::Avatar:
            m_audioEnts[AudioID::Back].getComponent<cro::AudioEmitter>().play();
            m_uiScene.getSystem<cro::UISystem>()->setActiveGroup(MenuID::Dummy);
            m_menuEntities[m_currentMenu].getComponent<cro::Callback>().getUserData<MenuData>().targetMenu = MenuID::Main;
            m_menuEntities[m_currentMenu].getComponent<cro::Callback>().active = true;
            break;
        case MenuID::Join:
            applyTextEdit();
            m_uiScene.getSystem<cro::UISystem>()->setActiveGroup(MenuID::Dummy);
            m_menuEntities[m_currentMenu].getComponent<cro::Callback>().getUserData<MenuData>().targetMenu = MenuID::Avatar;
            m_menuEntities[m_currentMenu].getComponent<cro::Callback>().active = true;
            break;
#ifdef NEW_LOBBY
        case MenuID::LobbyV2:
#else
        case MenuID::Lobby:
#endif
            if (m_textChat.isVisible())
            {
                break;
            }
            //TODO the active menu might be a sub-group of the lobby
            //however m_currentMenu is still set to Lobby as this is
            //used by the window resize callback (which I can't find
            //any more...) so we have to test for the actual active menu


            //LATER NOTE - since the new lobby menu none of the above comment
            //is true any more and the only case handled below is that of
            //the scorecard when viewing post-game scores.
            switch (m_uiScene.getSystem<cro::UISystem>()->getActiveGroup())
            {
            default:
#ifndef NEW_LOBBY
                //TODO hmmm this is a bit of a fudge really
                //as this gets called in the new lobby sometimes
                //despite the active group never actually supposed
                //to be set to this value, so there's a deeper bug somewhere.
            case MenuID::Lobby:
                enterConfirmCallback(true);
#endif
                break;
            case MenuID::ConfirmQuit:
                quitConfirmCallback();
                break;
            case MenuID::Weather:
                quitWeatherCallback();
                break;
            case MenuID::Scorecard:
            case MenuID::Dummy:
                togglePreviousScoreCard();
                break;
            }
            break;
        case MenuID::Main:
            if (m_uiScene.getSystem<cro::UISystem>()->getActiveGroup() == MenuID::CareerSelect)
            {
                quitCareerCallback(-1);
            }
            break;
        /*case MenuID::ConfirmQuit:
            quitConfirmCallback();
            break;*/
        case MenuID::Dummy:
            //this does nothing if the scorecard is not visible
            //togglePreviousScoreCard();
            break;
        }
    };

    if (evt.type != SDL_EVENT_MOUSE_MOTION
        && evt.type != SDL_EVENT_GAMEPAD_BUTTON_DOWN
        && evt.type != SDL_EVENT_GAMEPAD_BUTTON_UP)
    {
        if (/*cro::Console::isVisible() &&*/
            (ImGui::GetIO().WantCaptureKeyboard || ImGui::GetIO().WantCaptureMouse))
        {
            if (evt.type == SDL_EVENT_KEY_UP)
            {
                switch (evt.key.key)
                {
                default: break;
                case SDLK_ESCAPE:
                    if (m_textChat.isVisible())
                    {
                        m_textChat.toggleWindow(false, false, false);
                    }
                    break;
                /*case SDLK_F8:
                    if (evt.key.mod & SDL_KMOD_SHIFT)
                    {
                        m_textChat.toggleWindow();
                    }
                    break;*/
                }
            }
            else if (evt.type == SDL_EVENT_KEY_DOWN)
            {
                switch (evt.key.key)
                {
                default: break;
                case SDLK_F4:
                    if (m_textChat.isVisible())
                    {
                        m_textChat.toggleWindow(false, false, false);
                    }
                    break;
                }
            }
            return true;
        }
    }


    if (evt.type == SDL_EVENT_KEY_UP)
    {
        setChatHint(false, 0);

        if (evt.key.scancode == m_sharedData.inputBinding.scancodes[InputBinding::PrevClub])
        {
            doPrev();
        }
        else if (evt.key.scancode == m_sharedData.inputBinding.scancodes[InputBinding::NextClub])
        {
            doNext();
        }


        switch (evt.key.key)
        {
        default: break;
        case SDLK_PAGEUP:
            /*m_sharedData.useOSKBuffer = true;
            requestStackPush(StateID::Keyboard);*/
            //requestStackPush(StateID::Profile);
            break;
        case SDLK_PAUSE:
            if (evt.key.mod & SDL_KMOD_SHIFT)
            {
#ifdef USE_GNS
                if (Social::isAuth())
#endif
                {
                    m_sharedData.clientConnection.netClient.sendPacket(
                        PacketID::ServerCommand, std::uint16_t(ServerCommand::SpawnCan), net::NetFlag::Reliable, ConstVal::NetChannelReliable);
                }
            }
            break;
        /*case SDLK_F3:
            m_lobbyMenu.create({});
            m_uiScene.getSystem<cro::UISystem>()->setActiveGroup(MenuID::LobbyV2);
            break;*/
#ifdef CRO_DEBUG_
//#ifdef USE_GNS
//        case SDLK_PAGEUP:
//            /*LogI << "resetting achievements" << std::endl;
//            Achievements::resetAll();*/
//            Achievements::awardAchievement(AchievementStrings[AchievementID::JoinTheClub]);
//            break;
//        case SDLK_PAGEDOWN:
//            Achievements::resetAchievement(AchievementStrings[AchievementID::JoinTheClub]);
//            break;
//#endif
        case SDLK_SPACE:
            cro::App::getInstance().resetFrameTime();
            break;
        case SDLK_F2:
            requestStackPush(StateID::Profile);
            break;
        case SDLK_F3:
            
            break;
        case SDLK_F4:
            //requestStackClear();
            //requestStackPush(StateID::PuttingRange);
            requestStackPush(StateID::Credits);
            break;
        case SDLK_KP_0:
        {
            auto size = m_backgroundTexture.getSize();
            m_backgroundTexture.create(size.x, size.y);
        }
            break;
        case SDLK_KP_1:
            refreshUI();
            break;
        case SDLK_KP_2:
        {
            auto size = m_backgroundTexture.getSize();
            m_backgroundTexture.create(size.x, size.y, true, false, 2);
        }
            break;
        case SDLK_KP_3:
        {
            static bool aa = false;
            aa = !aa;
            toggleAntialiasing(m_sharedData, aa, 8);
        }
            break;
        case SDLK_KP_4:
        {
            auto size = m_backgroundTexture.getSize();
            m_backgroundTexture.create(size.x, size.y, true, false, 4);
        }
            break;
        case SDLK_KP_5:
            requestStackPush(StateID::News);
            break;
        case SDLK_KP_6:
            requestStackPush(StateID::Trophy);
            break;
        case SDLK_KP_7:
        {
            auto size = m_backgroundTexture.getSize();
            m_backgroundTexture.create(size.x, size.y, true, false, 8);
        }
            break;
        case SDLK_KP_8:
        {
            //m_sharedData.errorMessage = "Join Failed:\n\nEither full\nor\nno longer exists.";
            m_sharedData.errorMessage = "Welcome";
            requestStackPush(StateID::MessageOverlay);
        }
            break;
        case SDLK_KP_MULTIPLY:
            cro::GameController::setLEDColour(0, cro::Colour::Red);
            break;
        case SDLK_KP_DIVIDE:
            cro::GameController::setLEDColour(0, cro::Colour::Magenta);
            break;
#endif
        case SDLK_RETURN:
        case SDLK_RETURN2:
        case SDLK_KP_ENTER:
            if (m_textEdit.string)
            {
                applyTextEdit();
            }
            break;
        case SDLK_ESCAPE:
        case SDLK_BACKSPACE:
            quitMenu();
            break;
        //case SDLK_F3:
        //    //Social::chatTest();
        //    requestStackPush(StateID::League);
        //    break;
        case SDLK_F6:
            m_uiScene.getActiveCamera().getComponent<cro::Camera>().active = true;
            break;
        case SDLK_TAB:
            //well this was clashing with the previous score card
            //so I guess no one will notice if I change this...
            /*if (m_currentMenu == MenuID::Lobby
                && m_sharedData.hosting)
            {
                requestStackPush(StateID::PlayerManagement);
            }*/
            endCan();
            break;
        case SDLK_P:
            showPlayerManagement();
            break;
        /*case SDLK_HOME:
            launchQuickPlay();
            break;*/
        //case SDLK_K:
        //    m_voiceChat.connect();
        //    break;
        //case SDLK_L:
        //    m_voiceChat.disconnect();
        //    break;
        }
    }
    else if (evt.type == SDL_EVENT_KEY_DOWN)
    {
        handleTextEdit(evt);
        switch (evt.key.key)
        {
        default: break;
        case SDLK_UP:
        case SDLK_DOWN:
        case SDLK_LEFT:
        case SDLK_RIGHT:
            cro::App::getWindow().setCursorVisible(false);
            break;
        case SDLK_TAB:
            //togglePreviousScoreCard(); //let's see if anyone notices this has gone...
            if (!evt.key.repeat)
            {
                startCan();
            }
            break;
        case SDLK_F4:
#ifdef NEW_LOBBY
            if (m_currentMenu == MenuID::LobbyV2)
#else
            if (m_currentMenu == MenuID::Lobby)
#endif
            {
                m_textChat.toggleWindow(false, false, false);
            }
            break;
        case SDLK_F8:
            if ((evt.key.mod & SDL_KMOD_SHIFT)
#ifdef NEW_LOBBY
                && m_currentMenu == MenuID::LobbyV2)
#else
                && m_currentMenu == MenuID::Lobby)
#endif
            {
                m_textChat.toggleWindow(false, false);
            }
            break;
        case SDLK_P:
            showOptions();
            break;
        break;
        /*case SDLK_F11:
            cro::Console::doCommand("al_config");
            break;*/
        }
    }
    else if (evt.type == SDL_EVENT_TEXT_INPUT)
    {
        handleTextEdit(evt);
    }
    else if (evt.type == SDL_EVENT_GAMEPAD_REMOVED)
    {

    }
    else if (evt.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
    {
#ifdef NEW_LOBBY
        if (m_currentMenu == MenuID::LobbyV2)
#else
        if (m_currentMenu == MenuID::Lobby)
#endif
        {
            switch (evt.gbutton.button)
            {
            default:  break;
            case cro::GameController::ButtonRightStick:
                if (cro::GameController::controllerID(evt.gbutton.which) == 0)
                {
                    startCan();
                }
                break;
            }
        }
    }
    else if (evt.type == SDL_EVENT_GAMEPAD_BUTTON_UP)
    {
        setChatHint(true, evt.gbutton.which);
        cro::App::getWindow().setCursorVisible(false);

        if (!m_textChat.isVisible())
        {
            switch (evt.gbutton.button)
            {
            default:
                //cro::Console::show();

                break;
            case cro::GameController::ButtonBack:
                showOptions();
                break;
            case cro::GameController::ButtonStart:
                showPlayerManagement();
                break;
                //leave the current menu when B is pressed.
            case cro::GameController::ButtonB:
                quitMenu();
                break;
            case cro::GameController::ButtonRightShoulder:
                doNext();
                break;
            case cro::GameController::ButtonLeftShoulder:
                doPrev();
                break;
            case cro::GameController::ButtonGuide:
                togglePreviousScoreCard();
                break;
            }
        }

        //we have to do this separately because it should be allowed when chat window is open
#ifdef NEW_LOBBY
        if (m_currentMenu == MenuID::LobbyV2)
#else
        if (m_currentMenu == MenuID::Lobby)
#endif
        {
            switch (evt.gbutton.button)
            {
            default:  break;
            case cro::GameController::ButtonY:
                m_textChat.toggleWindow(true, false);
                break;
            case cro::GameController::ButtonTrackpad:
                //just shows chat history
                //m_textChat.toggleWindow(false, false, false);
                m_textChat.printToScreen(cro::String("Swipe Up To Chat") + std::uint32_t(0x2B06), CD32::Colours[CD32::BlueLight]);
                playMessageSound();
                break;
            case cro::GameController::ButtonRightStick:
                if (cro::GameController::controllerID(evt.gbutton.which) == 0)
                {
                    endCan();
                }
                break;
            }
        }
    }
    else if (evt.type == SDL_EVENT_MOUSE_BUTTON_UP)
    {
        setChatHint(false, 0);
        if (m_currentMenu == MenuID::ProfileFlyout)
        {
            auto bounds = m_menuEntities[m_currentMenu].getComponent<cro::Drawable2D>().getLocalBounds();
            bounds = m_menuEntities[m_currentMenu].getComponent<cro::Transform>().getWorldTransform() * bounds;

            if (!bounds.contains(m_uiScene.getActiveCamera().getComponent<cro::Camera>().pixelToCoords(cro::Mouse::getPosition())))
            {
                m_menuEntities[m_currentMenu].getComponent<cro::Transform>().setScale(glm::vec2(0.f));
                m_uiScene.getSystem<cro::UISystem>()->setActiveGroup(MenuID::Avatar);
                m_currentMenu = MenuID::Avatar;

                //don't forward this to the menu system
                return true;
            }
        }

        if (evt.button.button == SDL_BUTTON_RIGHT)
        {
            quitMenu();
        }
        else if (evt.button.button == SDL_BUTTON_LEFT)
        {
            if (applyTextEdit())
            {
                //we applied a text edit so don't update the
                //UISystem
                return true;
            }

#ifdef USE_GNS
            if (m_betaEntity.isValid())
            {
                const auto bounds = cro::Text::getLocalBounds(m_betaEntity).transform(m_betaEntity.getComponent<cro::Transform>().getWorldTransform());
                const auto mousePos = m_uiScene.getActiveCamera().getComponent<cro::Camera>().pixelToCoords(glm::vec2(evt.button.x, evt.button.y));
                if (bounds.contains(mousePos))
                {
                    SteamBeta::switchBranch();
                }
            }
#endif
        }
    }
    else if (evt.type == SDL_EVENT_MOUSE_MOTION)
    {
        cro::App::getWindow().setCursorVisible(true);
        setChatHint(false, 0);
    }
    else if (evt.type == SDL_EVENT_GAMEPAD_AXIS_MOTION)
    {
        if (evt.gaxis.value > cro::GameController::LeftThumbDeadZone)
        {
            setChatHint(true, evt.gaxis.which);
            cro::App::getWindow().setCursorVisible(false);
        }
    }

    const auto activeUI = m_uiScene.getSystem<cro::UISystem>()->getActiveGroup();
    if (!m_textChat.isVisible())
    {
        switch (activeUI)
        {
        default:
            m_uiScene.getSystem<cro::UISystem>()->handleEvent(evt);
            break;
        case MenuID::LobbyV2:
            m_lobbyMenu.handleEvent(evt);
            break;
        }
    }

    m_uiScene.forwardEvent(evt);
    return true;
}

void MenuState::handleMessage(const cro::Message& msg)
{
    if (msg.id == cro::Message::StateMessage)
    {
        const auto& data = msg.getData<cro::Message::StateEvent>();
        if (data.action == cro::Message::StateEvent::Popped)
        {
            switch (data.id)
            {
            default:break;
            //case StateID::Keyboard:
            //    applyTextEdit();
            //    break;
            case StateID::MessageOverlay:
                if (m_sharedData.errorMessage == "delete_profile")
                {
                    eraseCurrentProfile();
                }
                break;
            case StateID::Profile:
            {
                auto avtIdx = m_rosterMenu.profileIndices[m_rosterMenu.activeIndex];

                m_sharedData.localConnectionData.playerData[m_rosterMenu.activeIndex] =
                    m_profileData.playerProfiles[avtIdx].playerData;
                updateRoster();
            }
                break;
            case StateID::Options:
                if (m_sharedData.logChat)
                {
                    m_textChat.initLog();
                }
                break;
            case StateID::Shop:
                Timeline::setTimelineDesc("Main Menu");
                Social::setStatus(Social::InfoID::Menu, { "Main Menu" });
                break;
            }
        }
    }
    else if (msg.id == MatchMaking::MessageID)
    {
        const auto& data = msg.getData<MatchMaking::Message>();
        switch (data.type)
        {
        default:
        case MatchMaking::Message::Error:
            break;
        case MatchMaking::Message::LobbyListUpdated:
            updateLobbyList();
            break;
        case MatchMaking::Message::LobbyInvite:
#ifndef DEMO
            if (!m_sharedData.clientConnection.connected)
            {
                if (data.gameType == Server::GameMode::Golf)
                {
                    /*m_matchMaking.joinGame(data.hostID);
                    m_sharedData.lobbyID = data.hostID;*/
                    finaliseGameJoin(data.hostID);
                }
                else
                {
                    m_sharedData.inviteID = data.hostID;
                    requestStackClear();
                    requestStackPush(StateID::Clubhouse);
                }
            }
#endif
            break;
        case MatchMaking::Message::GameCreateFailed:
            //TODO set some sort of flag to indicate offline mode?
            //local games will still work but other players can't join
            [[fallthrough]];
        case MatchMaking::Message::GameCreated:
            finaliseGameCreate(data);
        break;
        case MatchMaking::Message::LobbyCreated:
            //broadcast the lobby ID to clients. This will also join ourselves.
            //actually this does nothing - hosts are auto-joined to lobbies
            //and clients bypass Steam lobbies and connect directly to a host
            m_sharedData.clientConnection.netClient.sendPacket(PacketID::NewLobbyReady, data.hostID, net::NetFlag::Reliable);

            if (m_sharedData.hosting)
            {
                //restore the lobby publicity setting
                m_matchMaking.setFriendsOnly(m_matchMaking.getFriendsOnly());
                //m_matchMaking.setGamePlayerCount(m_sharedData.localConnectionData.playerCount); //assume we're the only client at this point
                //m_matchMaking.setGameConnectionCount(1);

                //refeshing the avatar data will have counted connected clients (we may have returned from a previous game)
                m_matchMaking.setGamePlayerCount(m_connectedPlayerCount);
                m_matchMaking.setGameConnectionCount(m_connectedClientCount);


                //and trigger packets to update lobby info
                auto data = serialiseString(m_sharedData.mapDirectory);
                m_sharedData.clientConnection.netClient.sendPacket(PacketID::MapInfo, data.data(), data.size(), net::NetFlag::Reliable, ConstVal::NetChannelStrings);
            }
            break;
        case MatchMaking::Message::LobbyJoined:
            if (!m_sharedData.clientConnection.connected)
            {
                if (data.gameType == Server::GameMode::Golf)
                {
                    finaliseGameJoin(data.hostID);
                }
                else
                {
                    m_sharedData.inviteID = data.hostID;
                    requestStackClear();
                    requestStackPush(StateID::Clubhouse);
                }
            }
            break;
        case MatchMaking::Message::LobbyJoinFailed:
            m_sharedData.lobbyID = 0;
            m_sharedData.inviteID = 0;
            m_sharedData.clientConnection.hostID = 0;
            
            m_matchMaking.leaveLobby();
            m_matchMaking.refreshLobbyList(Server::GameMode::Golf);
            updateLobbyList();
            m_sharedData.errorMessage = "Join Failed:\n\nEither full\nor\nno longer exists.";
            requestStackPush(StateID::MessageOverlay);
            break;
        }
    }
    else if (msg.id == Social::MessageID::LocationMessage)
    {
        const auto& data = msg.getData<Social::LocationEvent>();
        m_tod.setLatLon(data.latlon);

        //TODO we could refresh the background, but is there much point?
    }
    else if (msg.id == MessageID::SystemMessage)
    {
        const auto& data = msg.getData<SystemEvent>();
        if (data.type == SystemEvent::MenuChanged)
        {
            refreshUI();
#ifndef NEW_LOBBY
            if (data.data == MenuID::Lobby)
            {
                m_uiScene.getActiveCamera().getComponent<cro::Camera>().isStatic = true;
#else
            if (data.data == MenuID::LobbyV2)
            {
                m_lobbyMenu.onShown();
#endif
                //item list is populated when this state is
                //loaded so we can cache the unlock state
                //and then cleared by the state when it quits
                if (!m_sharedData.unlockedItems.empty())
                {
                    //create a timed enitity to delay this a bit
                    cro::Entity e = m_uiScene.createEntity();
                    e.addComponent<cro::Callback>().active = true;
                    e.getComponent<cro::Callback>().setUserData<float>(0.2f);
                    e.getComponent<cro::Callback>().function =
                        [&](cro::Entity ent, float dt)
                    {
                        auto& currTime = ent.getComponent<cro::Callback>().getUserData<float>();
                        currTime -= dt;

                        if (currTime < 0)
                        {
                            ent.getComponent<cro::Callback>().active = false;
                            m_uiScene.destroyEntity(ent);

                            requestStackPush(StateID::Unlock);
                        }
                    };
                }
            }
            else if (data.data == MenuID::Avatar)
            {
                if (m_sharedData.showRosterTip)
                {
                    m_sharedData.errorMessage = "Welcome to the Roster";
                    requestStackPush(StateID::MessageOverlay);
                }
            }
            /*else
            {
                m_uiScene.getActiveCamera().getComponent<cro::Camera>().isStatic = false;
                m_uiScene.getActiveCamera().getComponent<cro::Camera>().active = true;
            }*/
        }
        else if (data.type == SystemEvent::MenuRequest
            && m_currentMenu == MenuID::Main)
        {
            if (data.data == StateID::FreePlay)
            {
                //freeplay menu wants to start somewhere (hosting state is set by menu)
                m_sharedData.gameMode = GameMode::FreePlay;
                m_uiScene.getSystem<cro::UISystem>()->setActiveGroup(MenuID::Dummy);
                m_menuEntities[MenuID::Main].getComponent<cro::Callback>().getUserData<MenuData>().targetMenu = MenuID::Avatar;
                m_menuEntities[MenuID::Main].getComponent<cro::Callback>().active = true;

                Club::setClubLevel(m_sharedData.preferredClubSet);

                if (m_clubsetButtons.lobby.isValid())
                {
                    m_clubsetButtons.lobby.getComponent<cro::SpriteAnimation>().play(m_sharedData.preferredClubSet);
                    m_clubsetButtons.roster.getComponent<cro::SpriteAnimation>().play(m_sharedData.preferredClubSet);
                }

                //refreshes the avatar preview when first joining
                setProfileIndex(m_rosterMenu.profileIndices[m_rosterMenu.activeIndex]);
            }
            else if (data.data == StateID::Career)
            {
                //scales up main menu
                auto ent = m_uiScene.createEntity();
                ent.addComponent<cro::Callback>().active = true;
                ent.getComponent<cro::Callback>().setUserData<float>(0.f);
                ent.getComponent<cro::Callback>().function =
                    [&](cro::Entity e, float dt)
                    {
                        auto& currTime = e.getComponent<cro::Callback>().getUserData<float>();
                        currTime = std::min(1.f, currTime + (dt* 2.f));

                        const float scale = cro::Util::Easing::easeInCubic(currTime);
                        m_menuEntities[MenuID::Main].getComponent<cro::Transform>().setScale(glm::vec2(scale, 1.f));

                        if (currTime == 1)
                        {
                            e.getComponent<cro::Callback>().active = false;
                            m_uiScene.destroyEntity(e);
                        }
                    };

                //make sure to update clubset buttons if the set was changed in career menu
                //remember these aren't always added
                if (m_clubsetButtons.lobby.isValid())
                {
                    m_clubsetButtons.lobby.getComponent<cro::SpriteAnimation>().play(m_sharedData.preferredClubSet);
                    m_clubsetButtons.roster.getComponent<cro::SpriteAnimation>().play(m_sharedData.preferredClubSet);
                }
            }
            else if (data.data == RequestID::QuickPlay)
            {
                launchQuickPlay();
            }
            else if (data.data == RequestID::Tournament)
            {
                launchTournament(m_sharedData.activeTournament);
            }
            else if (data.data == RequestID::ProLeague)
            {
                launchProLeague();
            }
        }
        else if (data.type == SystemEvent::ShadowQualityChanged)
        {
            auto& cam = m_backgroundScene.getActiveCamera().getComponent<cro::Camera>();
            cam.resizeCallback(cam);
        }
    }
#ifdef USE_GNS
    else if (msg.id == Social::MessageID::UGCMessage)
    {
        const auto& data = msg.getData<Social::UGCEvent>();
        ugcInstalledHandler(data.itemID, data.type);
    }
#ifndef DEMO
    else if (msg.id == Social::MessageID::SocialMessage)
    {
        const auto& data = msg.getData<Social::SocialEvent>();
        if (data.type == Social::SocialEvent::AvatarDownloaded
            && (m_currentMenu == MenuID::Lobby || m_currentMenu == MenuID::Join))
        {
            //TODO we've only updated a specific avatar
            //so it would be preferable to not update ALL
            //the textures each time.
            updateLobbyAvatars();
        }
    }
    else if (msg.id == Social::MessageID::StatsMessage)
    {
        const auto& data = msg.getData<Social::StatEvent>();
        if (data.type == Social::StatEvent::StatsReceived)
        {
            refreshCourseAchievements();
        }
        else if (data.type == Social::StatEvent::RequestRestart)
        {
            cro::Console::print("Quitting in...");
            auto entity = m_uiScene.createEntity();
            entity.addComponent<cro::Callback>().active = true;
            entity.getComponent<cro::Callback>().setUserData<float>(0.f);
            entity.getComponent<cro::Callback>().function =
                [](cro::Entity e, float dt)
            {
                    static std::int32_t counter = 4;
                    auto& ct = e.getComponent<cro::Callback>().getUserData<float>();
                    ct -= dt;
                    if (ct < 0)
                    {
                        counter--;
                        ct += 1.f;

                        if (counter == 0)
                        {
                            cro::App::quit();
                        }
                        else
                        {
                            cro::Console::print(std::to_string(counter));
                        }
                    }
            };
        }
    }
#endif
#endif

    else if (msg.id == MessageID::WebSocketMessage)
    {
        const auto& data = msg.getData<WebSocketEvent>();
        if (data.type == WebSocketEvent::Connected)
        {
            WebSock::broadcastPlayers(m_sharedData);
        }
    }

    else if (msg.id == cro::Message::TouchpadMessage)
    {
        const auto& data = msg.getData<cro::Message::TouchpadEvent>();
        if (swipeUp(data) || swipeDown(data))
        {
#ifdef NEW_LOBBY
            if (m_currentMenu == MenuID::LobbyV2)
#else
            if (m_currentMenu == MenuID::Lobby)
#endif
            {
                m_textChat.toggleWindow(false, false, false);
            }
        }
    }

    else if (msg.id == cro::Message::WindowMessage)
    {
        const auto& data = msg.getData<cro::Message::WindowEvent>();
        if (data.event == SDL_EVENT_WINDOW_RESIZED)
        {
#ifdef NEW_LOBBY
            m_lobbyMenu.resized(data.data0, data.data1);
#endif
            const glm::vec2 windowSize = glm::vec2(data.data0, data.data1) / cro::UIElementSystem::getViewScale(); 
            
            auto e = m_lobbyWindowEntities[LobbyEntityID::Scorecard];
            if (e.isValid()) //we won't have created this unless we returned from a previous game
            {
                auto& [dir, targetPos, _2] = e.getComponent<cro::Callback>().getUserData<ScorecardCallbackData>();
                targetPos = windowSize.y / 2.f;

                if (dir == 0)
                {
                    //currently hidden
                    e.getComponent<cro::Transform>().setPosition({ windowSize.x / 2.f, ScoresOffscreenPos });
                }
                else
                {
                    //on screen
                    e.getComponent<cro::Transform>().setPosition(windowSize / 2.f);
                }
            }
        }
    }

#ifdef NEW_LOBBY
    else if (msg.id == MessageID::DialogueResult)
    {
        const auto& data = msg.getData<DialogueResultEvent>();
        if (data.id == DialogueResultEvent::StartGame
            && data.result == DialogueResultEvent::Yes)
        {
            m_sharedData.clientConnection.netClient.sendPacket(PacketID::RequestGameStart, std::uint8_t(sv::StateID::Golf),
                                                                net::NetFlag::Reliable, ConstVal::NetChannelReliable);
        }
    }

    if (m_currentMenu == MenuID::LobbyV2)
#else
    if (m_currentMenu == MenuID::Lobby)
#endif
    {
        m_textChat.handleMessage(msg);
    }

    m_backgroundScene.forwardMessage(msg);
    m_avatarScene.forwardMessage(msg);
    m_uiScene.forwardMessage(msg);
}

bool MenuState::simulate(float dt)
{
#ifdef NEW_LOBBY
    if (m_lobbyDirty)
    {
        m_lobbyMenu.clientStatusChanged();
        m_lobbyDirty = false;
    }
#endif

    m_avUpdateCount = 0;

    if (!m_lobbyUpdateBuffer.empty())
    {
        m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(m_lobbyUpdateBuffer.front());
        m_lobbyUpdateBuffer.pop();
    }


    if (!m_printQueue.empty() &&
        m_printTimer.elapsed().asSeconds() > 1.f)
    {
        m_printTimer.restart();
        const auto& [s, c] = m_printQueue.front();
        m_textChat.printToScreen(s, c);
        playMessageSound();
        m_printQueue.pop();
    }

    m_textChat.update(dt);

    /*if (cro::Keyboard::isKeyPressed(SDLK_J))
    {
        m_voiceChat.captureVoice();
    }*/

    if (m_sharedData.clientConnection.connected)
    {
        for (const auto& evt : m_sharedData.clientConnection.eventBuffer)
        {
            handleNetEvent(evt);
        }
        m_sharedData.clientConnection.eventBuffer.clear();

        net::NetEvent evt;
        while (m_sharedData.clientConnection.netClient.pollEvent(evt))
        {
            //handle events
            handleNetEvent(evt);
        }

        //m_voiceChat.process();
    }

    //update the scroll speed of lobby text
    m_scrollSpeed = 1.f;
    if (auto amt = cro::GameController::getAxisPosition(0, cro::GameController::AxisRightX);
        amt > cro::GameController::LeftThumbDeadZone)
    {
        m_scrollSpeed += 4.f * (static_cast<float>(amt) / cro::GameController::AxisMax);
    }
    else if (amt < -cro::GameController::LeftThumbDeadZone)
    {
        m_scrollSpeed -= 0.5f * (static_cast<float>(amt) / cro::GameController::AxisMin);
    }


    static float accumTime = 0.f;
    accumTime += dt;

    WindData wind;
    wind.direction[0] = 0.5f;
    wind.direction[1] = 0.5f;
    wind.direction[2] = 0.5f;
    wind.elapsedTime = accumTime;
    m_windBuffer.setData(wind);

#ifdef NEW_LOBBY
    if (m_currentMenu == MenuID::LobbyV2)
    {
        m_lobbyMenu.simulate(dt);
    }
#endif
    m_backgroundScene.simulate(dt);
    //processing these with options open only slows things down.
#ifdef CRO_DEBUG_
    if (getStateCount() == 1)
#endif
    {
        m_avatarScene.simulate(dt);
        m_uiScene.simulate(dt);
    }

    m_sharedCourseData.videoPlayer.update(dt);

#ifdef USE_GNS
    m_groupID.update(m_sharedData.clientConnection.hostID, m_connectedPlayerCount);
#endif

    return true;
}

void MenuState::preRender()
{
    m_scaleBuffer.bind();
    m_resolutionBuffer.bind();
    m_windBuffer.bind();

    m_backgroundScene.preRender();

    //render ball preview first
    if (m_currentMenu == MenuID::Avatar)
    {
        auto oldCam = m_backgroundScene.setActiveCamera(m_ballCam);
        m_ballTexture.clear(cro::Colour::Magenta);
        m_backgroundScene.render();
        m_ballTexture.display();

        //and avatar preview
        m_avatarTexture.clear(cro::Colour::Transparent);
        //m_avatarTexture.clear(cro::Colour::Magenta);
        m_avatarScene.render();
        m_avatarTexture.display();

        //then background scene
        m_backgroundScene.setActiveCamera(oldCam);
    }

    m_backgroundTexture.clear();
    m_backgroundScene.render();
    m_backgroundTexture.display();
}

void MenuState::render()
{
    glLineWidth(m_viewScale.y * 2.f);
    m_uiScene.render();
    glLineWidth(1.f);
}

//private
void MenuState::playMessageSound()
{
    float pitch = static_cast<float>(cro::Util::Random::value(7, 13)) / 10.f;
    auto& e = m_audioEnts[AudioID::Message].getComponent<cro::AudioEmitter>();
    e.setPitch(pitch);
    if (e.getState() == cro::AudioEmitter::State::Playing)
    {
        e.setPlayingOffset(cro::seconds(0.f));
    }
    else
    {
        e.play();
    }
}

void MenuState::addSystems()
{
    //const auto basePath = std::string("assets/golf/sound/avatars/");
    //const auto files = cro::FileSystem::listFiles(basePath);
    //for (const auto f : files)
    //{
    //    if (cro::FileSystem::getFileExtension(f) == ".xas")
    //    {
    //        const auto fullPath = basePath + f;
    //        cro::ConfigFile cfg;
    //        if (cfg.loadFromFile(fullPath))
    //        {
    //            const auto uid = SpookyHash::Hash32(fullPath.data(), fullPath.size(), 0);
    //            cfg.addProperty("uid").setValue(uid);
    //            cfg.save(fullPath);
    //        }
    //    }
    //}

    auto& mb = getContext().appInstance.getMessageBus();

    //TODO this isn't strictly necessary to add if we're not adding any ropes
    m_backgroundScene.addSystem<RopeSystem>(mb)->setNoiseTexture("assets/golf/images/wind.png", 10.f);
    m_backgroundScene.getSystem<RopeSystem>()->setWind(glm::vec3(0.15f, 0.02f, -0.15f));

    m_backgroundScene.addSystem<GolfCartSystem>(mb);
    m_backgroundScene.addSystem<CloudSystem>(mb)->setWindVector(glm::vec3(0.25f));
    m_backgroundScene.addSystem<cro::CallbackSystem>(mb);
    m_backgroundScene.addSystem<cro::SkeletalAnimator>(mb);
    m_backgroundScene.addSystem<cro::SpriteSystem3D>(mb); //clouds
    m_backgroundScene.addSystem<LightmapProjectionSystem>(mb, &m_lightProjectionMap);
    m_backgroundScene.addSystem<cro::CameraSystem>(mb);
    m_backgroundScene.addSystem<cro::BillboardSystem>(mb);
    m_backgroundScene.addSystem<cro::ShadowMapRenderer>(mb);
    m_backgroundScene.addSystem<cro::ModelRenderer>(mb);
    m_backgroundScene.addSystem<cro::ParticleSystem>(mb);
    m_backgroundScene.addSystem<cro::AudioSystem>(mb);

    m_backgroundScene.addDirector<MenuSoundDirector>(m_resources.audio, m_currentMenu);

    m_avatarScene.addSystem<cro::CallbackSystem>(mb);
    m_avatarScene.addSystem<cro::SkeletalAnimator>(mb);
    m_avatarScene.addSystem<cro::CameraSystem>(mb);
    m_avatarScene.addSystem<cro::ModelRenderer>(mb);

    m_uiScene.addSystem<cro::CommandSystem>(mb);
    m_uiScene.addSystem<cro::CallbackSystem>(mb);
    m_uiScene.addSystem<InterpolationSystem<INTERP_TYPE>>(mb);
    m_uiScene.addSystem<NameScrollSystem>(mb);
    m_uiScene.addSystem<cro::UIElementSystem>(mb);
    m_uiScene.addSystem<cro::UISystem>(mb);
    m_uiScene.addSystem<cro::CameraSystem>(mb);
    m_uiScene.addSystem<cro::SpriteAnimator>(mb);
    m_uiScene.addSystem<cro::SpriteSystem2D>(mb);
    m_uiScene.addSystem<cro::TextSystem>(mb);
    m_uiScene.addSystem<cro::RenderSystem2D>(mb);
    m_uiScene.addSystem<cro::AudioPlayerSystem>(mb);

    //check course completion count and award
    //grand tour if applicable - this is here for non-gns version
    //gns version may be delayed so is handled via callback
    refreshCourseAchievements();
}

void MenuState::loadAssets()
{
    if (m_reflectionMap.loadFromFile("assets/golf/images/skybox/billiards/trophy.ccm"))
    {
        m_reflectionMap.generateMipMaps();
    }

    std::string wobble;
    if (m_sharedData.vertexSnap)
    {
        wobble = "#define WOBBLE\n";
    }

    for (const auto& [name, str] : IncludeMappings)
    {
        m_resources.shaders.addInclude(name, str);
    }
    static const std::string MapSizeString = "const vec2 MapSize = vec2(" + std::to_string(MapSize.x) + ".0, " + std::to_string(MapSize.y) + ".0); ";
    m_resources.shaders.addInclude("MAP_SIZE", MapSizeString.c_str());

    //hmmmm a whole bunch of these could be conditionally compiled based on time of day (eg the ball)
    //but we don't know that until *after* the assets are loaded...
    m_resources.shaders.loadFromString(ShaderID::Cel, CelVertexShader, CelFragmentShader, "#define VERTEX_COLOURED\n" + wobble);
    m_resources.shaders.loadFromString(ShaderID::Ball, CelVertexShader, CelFragmentShader, "#define NO_SUN_COLOUR\n#define VERTEX_COLOURED\n#define BALL_COLOUR\n"/* + wobble*/); //this breaks rendering thumbs
    m_resources.shaders.loadFromString(ShaderID::BallBumped, cro::ModelRenderer::getDefaultVertexShader(cro::ModelRenderer::VertexShaderID::VertexLit), ShopFragment, "#define NO_SUN_COLOUR\n#define VERTEX_COLOUR\n#define BALL_COLOUR\n#define BUMP\n#define TEXTURED\n");
    m_resources.shaders.loadFromString(ShaderID::BallSkinned, CelVertexShader, CelFragmentShader, "#define SKINNED\n#define NO_SUN_COLOUR\n#define VERTEX_COLOURED\n#define BALL_COLOUR\n"/* + wobble*/); //this breaks rendering thumbs
    m_resources.shaders.loadFromString(ShaderID::CelTextured, CelVertexShader, CelFragmentShader, "#define WIND_WARP\n#define MENU_PROJ\n#define RX_SHADOWS\n#define TEXTURED\n" + wobble);
    m_resources.shaders.loadFromString(ShaderID::CelTexturedMasked, CelVertexShader, CelFragmentShader, "#define RX_SHADOWS\n#define TEXTURED\n#define MASK_MAP\n" + wobble);
    m_resources.shaders.loadFromString(ShaderID::CelTexturedMaskedLightMap, CelVertexShader, CelFragmentShader, "#define MENU_PROJ\n#define RX_SHADOWS\n#define TEXTURED\n#define MASK_MAP\n" + wobble);
    m_resources.shaders.loadFromString(ShaderID::Course, CelVertexShader, CelFragmentShader, "#define MENU_PROJ\n#define TEXTURED\n#define RX_SHADOWS\n" + wobble);
    m_resources.shaders.loadFromString(ShaderID::CelTexturedSkinned, CelVertexShader, CelFragmentShader, "#define SUBRECT\n#define TEXTURED\n#define SKINNED\n#define MASK_MAP\n");
    //m_resources.shaders.loadFromString(ShaderID::CelTexturedSkinnedMasked, CelVertexShader, CelFragmentShader, "#define SUBRECT\n#define TEXTURED\n#define SKINNED\n#define MASK_MAP\n");
    m_resources.shaders.loadFromString(ShaderID::Hair, CelVertexShader, CelFragmentShader, "#define USER_COLOUR\n");
    m_resources.shaders.loadFromString(ShaderID::HairReflect, CelVertexShader, CelFragmentShader, "#define USER_COLOUR\n#define REFLECTIONS\n");
    m_resources.shaders.loadFromString(ShaderID::Billboard, BillboardVertexShader, BillboardFragmentShader);
    m_resources.shaders.loadFromString(ShaderID::BillboardShadow, BillboardVertexShader, ShadowFragment, "#define SHADOW_MAPPING\n#define ALPHA_CLIP\n");
    m_resources.shaders.loadFromString(ShaderID::Trophy, CelVertexShader, CelFragmentShader, "#define NO_SUN_COLOUR\n#define VERTEX_COLOURED\n#define REFLECTIONS\n" /*+ wobble*/);
    //m_resources.shaders.loadFromString(ShaderID::Fog, FogVert, FogFrag, "#define ZFAR 600.0\n");
    
    m_resources.shaders.loadFromString(ShaderID::Glass, cro::ModelRenderer::getDefaultVertexShader(cro::ModelRenderer::VertexShaderID::VertexLit), GlassFragment, "#define USER_COLOUR\n");

    //view proj matrix to project lightmap
    //this is currently a shader constant - left this here in case I need to recalculate it
    /*auto proj = glm::ortho(LightMapWorldCoords.left, LightMapWorldCoords.left + LightMapWorldCoords.width,
                            LightMapWorldCoords.bottom, LightMapWorldCoords.bottom + LightMapWorldCoords.height,
                            0.1f, 10.f);
    auto view = glm::translate(glm::mat4(1.f), glm::vec3(0.f, 2.f, 0.f));
    view *= glm::toMat4(glm::rotate(cro::Transform::QUAT_IDENTITY, -cro::Util::Const::PI / 2.f, cro::Transform::X_AXIS));
    proj *= glm::inverse(view);

    LogI << proj[0] << std::endl;
    LogI << proj[1] << std::endl;
    LogI << proj[2] << std::endl;
    LogI << proj[3] << std::endl;*/

    m_lightProjectionMap.create(LightMapSize.x, LightMapSize.y, false);
    m_lightProjectionMap.setBorderColour(cro::Colour::Black);


    /*{
        m_resources.shaders.loadFromString(ShaderID::Cloth, ClothVertex, ClothFragment);
        auto& shader = m_resources.shaders.get(ShaderID::Cloth);
        m_windBuffer.addShader(shader);
        m_resolutionBuffer.addShader(shader);
        m_materialIDs[MaterialID::Cloth] = m_resources.materials.add(shader);
    }*/


    auto* shader = &m_resources.shaders.get(ShaderID::Cel);
    m_scaleBuffer.addShader(*shader);
    m_resolutionBuffer.addShader(*shader);
    m_materialIDs[MaterialID::Cel] = m_resources.materials.add(*shader);

    shader = &m_resources.shaders.get(ShaderID::Ball);
    m_scaleBuffer.addShader(*shader);
    m_resolutionBuffer.addShader(*shader);
    m_materialIDs[MaterialID::Ball] = m_resources.materials.add(*shader);
    m_profileData.profileMaterials.ball = m_resources.materials.get(m_materialIDs[MaterialID::Ball]);

    shader = &m_resources.shaders.get(ShaderID::BallBumped);
    //m_scaleBuffer.addShader(*shader);
    //m_resolutionBuffer.addShader(*shader);
    m_materialIDs[MaterialID::BallBumped] = m_resources.materials.add(*shader);
    m_profileData.profileMaterials.ballBumped = m_resources.materials.get(m_materialIDs[MaterialID::BallBumped]);

    shader = &m_resources.shaders.get(ShaderID::BallSkinned);
    m_scaleBuffer.addShader(*shader);
    m_resolutionBuffer.addShader(*shader);
    m_materialIDs[MaterialID::BallSkinned] = m_resources.materials.add(*shader);
    m_profileData.profileMaterials.ballSkinned = m_resources.materials.get(m_materialIDs[MaterialID::BallSkinned]);
    m_profileData.profileMaterials.ballSkinned.doubleSided = true;

    
    //hmm we could be sharing this with the rope system - though that's not always
    //added, so it probably doesn't matter.
    auto& noiseTex = m_resources.textures.get("assets/golf/images/wind.png");
    noiseTex.setRepeated(true);
    noiseTex.setSmooth(true);
    
    shader = &m_resources.shaders.get(ShaderID::CelTextured);
    m_scaleBuffer.addShader(*shader);
    m_resolutionBuffer.addShader(*shader);
    m_windBuffer.addShader(*shader);
    m_materialIDs[MaterialID::CelTextured] = m_resources.materials.add(*shader);
    m_resources.materials.get(m_materialIDs[MaterialID::CelTextured]).setProperty("u_menuTexture", m_lightProjectionMap.getTexture());
    m_resources.materials.get(m_materialIDs[MaterialID::CelTextured]).setProperty("u_noiseTexture", noiseTex);
    
    //m_resources.materials.get(m_materialIDs[MaterialID::Cloth]).setProperty("u_noiseTexture", noiseTex);

    shader = &m_resources.shaders.get(ShaderID::CelTexturedMasked);
    m_scaleBuffer.addShader(*shader);
    m_resolutionBuffer.addShader(*shader);
    m_materialIDs[MaterialID::CelTexturedMasked] = m_resources.materials.add(*shader);
    m_resources.materials.get(m_materialIDs[MaterialID::CelTexturedMasked]).setProperty("u_reflectMap", cro::CubemapID(m_reflectionMap));

    //TODO we only want to create this at night otherwise we're
    //just wasting resources
    shader = &m_resources.shaders.get(ShaderID::CelTexturedMaskedLightMap);
    m_scaleBuffer.addShader(*shader);
    m_resolutionBuffer.addShader(*shader);
    m_materialIDs[MaterialID::CelTexturedMaskedLightMap] = m_resources.materials.add(*shader);
    m_resources.materials.get(m_materialIDs[MaterialID::CelTexturedMaskedLightMap]).setProperty("u_reflectMap", cro::CubemapID(m_reflectionMap));
    m_resources.materials.get(m_materialIDs[MaterialID::CelTexturedMaskedLightMap]).setProperty("u_menuTexture", m_lightProjectionMap.getTexture());


    shader = &m_resources.shaders.get(ShaderID::Course);
    m_scaleBuffer.addShader(*shader);
    m_resolutionBuffer.addShader(*shader);
    m_materialIDs[MaterialID::Ground] = m_resources.materials.add(*shader);
    m_resources.materials.get(m_materialIDs[MaterialID::Ground]).setProperty("u_menuTexture", m_lightProjectionMap.getTexture());
    
    cro::Image defaultMask;
    defaultMask.create(2, 2, cro::Colour::Black);
    m_defaultMaskMap.loadFromImage(defaultMask);
    
    shader = &m_resources.shaders.get(ShaderID::CelTexturedSkinned);
    m_resolutionBuffer.addShader(*shader);
    m_materialIDs[MaterialID::CelTexturedSkinned] = m_resources.materials.add(*shader);
    m_resources.materials.get(m_materialIDs[MaterialID::CelTexturedSkinned]).setProperty("u_reflectMap", cro::CubemapID(m_reflectionMap.getGLHandle()));
    m_resources.materials.get(m_materialIDs[MaterialID::CelTexturedSkinned]).setProperty("u_maskMap", m_defaultMaskMap);
    m_profileData.profileMaterials.avatar = m_resources.materials.get(m_materialIDs[MaterialID::CelTexturedSkinned]);

    shader = &m_resources.shaders.get(ShaderID::Hair);
    m_materialIDs[MaterialID::Hair] = m_resources.materials.add(*shader);
    m_resolutionBuffer.addShader(*shader);
    //fudge this for the previews
    m_resources.materials.get(m_materialIDs[MaterialID::Hair]).doubleSided = true;
    m_profileData.profileMaterials.hair = m_resources.materials.get(m_materialIDs[MaterialID::Hair]);

    shader = &m_resources.shaders.get(ShaderID::HairReflect);
    m_resolutionBuffer.addShader(*shader);
    m_materialIDs[MaterialID::HairReflect] = m_resources.materials.add(*shader);
    m_resources.materials.get(m_materialIDs[MaterialID::HairReflect]).setProperty("u_reflectMap", cro::CubemapID(m_reflectionMap.getGLHandle()));
    m_profileData.profileMaterials.hairReflection = m_resources.materials.get(m_materialIDs[MaterialID::HairReflect]);



    shader = &m_resources.shaders.get(ShaderID::Billboard);
    m_materialIDs[MaterialID::Billboard] = m_resources.materials.add(*shader);
    m_scaleBuffer.addShader(*shader);
    m_resolutionBuffer.addShader(*shader);
    m_windBuffer.addShader(*shader);

    shader = &m_resources.shaders.get(ShaderID::BillboardShadow);
    m_materialIDs[MaterialID::BillboardShadow] = m_resources.materials.add(*shader);
    m_windBuffer.addShader(*shader);
    m_resolutionBuffer.addShader(*shader);

    shader = &m_resources.shaders.get(ShaderID::Trophy);
    m_scaleBuffer.addShader(*shader);
    m_resolutionBuffer.addShader(*shader);
    m_materialIDs[MaterialID::Trophy] = m_resources.materials.add(*shader);
    m_resources.materials.get(m_materialIDs[MaterialID::Trophy]).setProperty("u_reflectMap", cro::CubemapID(m_reflectionMap.getGLHandle()));
    m_profileData.profileMaterials.ballReflection = m_resources.materials.get(m_materialIDs[MaterialID::Trophy]);


    shader = &m_resources.shaders.get(ShaderID::Glass);
    m_materialIDs[MaterialID::Glass] = m_resources.materials.add(*shader);
    auto& glassMat = m_resources.materials.get(m_materialIDs[MaterialID::Glass]);
    glassMat.setProperty("u_reflectMap", cro::CubemapID(m_reflectionMap));
    glassMat.doubleSided = true;
    glassMat.blendMode = cro::Material::BlendMode::Alpha;
    m_profileData.profileMaterials.hairGlass = glassMat;

    //load the billboard rects from a sprite sheet and convert to templates
    cro::SpriteSheet spriteSheet;
    if (m_sharedData.treeQuality == SharedStateData::TreeQuality::Classic)
    {
        spriteSheet.loadFromFile("assets/golf/sprites/shrubbery_low.spt", m_resources.textures);
    }
    else
    {
        spriteSheet.loadFromFile("assets/golf/sprites/shrubbery.spt", m_resources.textures);
    }
    m_billboardTemplates[BillboardID::Grass01] = spriteToBillboard(spriteSheet.getSprite("grass01"));
    m_billboardTemplates[BillboardID::Grass02] = spriteToBillboard(spriteSheet.getSprite("grass02"));
    m_billboardTemplates[BillboardID::Flowers01] = spriteToBillboard(spriteSheet.getSprite("flowers01"));
    m_billboardTemplates[BillboardID::Flowers02] = spriteToBillboard(spriteSheet.getSprite("flowers02"));
    m_billboardTemplates[BillboardID::Flowers03] = spriteToBillboard(spriteSheet.getSprite("flowers03"));
    m_billboardTemplates[BillboardID::Tree01] = spriteToBillboard(spriteSheet.getSprite("tree01"));
    m_billboardTemplates[BillboardID::Tree02] = spriteToBillboard(spriteSheet.getSprite("tree02"));
    m_billboardTemplates[BillboardID::Tree03] = spriteToBillboard(spriteSheet.getSprite("tree03"));
    m_billboardTemplates[BillboardID::Tree04] = spriteToBillboard(spriteSheet.getSprite("tree04"));

    spriteSheet.loadFromFile("assets/golf/sprites/lobby_menu.spt", m_resources.textures);
    m_sprites[SpriteID::PrevCourse] = spriteSheet.getSprite("arrow_left");
    m_sprites[SpriteID::NextCourse] = spriteSheet.getSprite("arrow_right");
    m_sprites[SpriteID::LobbyCheckbox] = spriteSheet.getSprite("checkbox");
    m_sprites[SpriteID::LobbyCheckboxHighlight] = spriteSheet.getSprite("checkbox_highlight");
    m_sprites[SpriteID::LobbyRuleButton] = spriteSheet.getSprite("button");
    m_sprites[SpriteID::LobbyRuleButtonHighlight] = spriteSheet.getSprite("button_highlight");
    //m_sprites[SpriteID::Envelope] = spriteSheet.getSprite("envelope");
    m_sprites[SpriteID::LevelBadge] = spriteSheet.getSprite("rank_badge");

    spriteSheet.loadFromFile("assets/golf/sprites/lobby_menu_v2.spt", m_resources.textures);
    m_sprites[SpriteID::Envelope] = spriteSheet.getSprite("invite_friend");
    m_sprites[SpriteID::InviteHighlight] = spriteSheet.getSprite("invite_highlight");

    //network icon
    spriteSheet.loadFromFile("assets/golf/sprites/scoreboard.spt", m_resources.textures);
    m_sprites[SpriteID::NetStrength] = spriteSheet.getSprite("strength_meter");

    //minigame
    spriteSheet.loadFromFile("assets/golf/sprites/lobby_can.spt", m_resources.textures);
    m_sprites[SpriteID::Can] = spriteSheet.getSprite("can");
    m_sprites[SpriteID::CanButton] = spriteSheet.getSprite("button");
    m_sprites[SpriteID::Coin] = spriteSheet.getSprite("coin");


    m_menuSounds.loadFromFile("assets/golf/sound/menu.xas", m_sharedData.sharedResources->audio);
    m_audioEnts[AudioID::Accept] = m_uiScene.createEntity();
    m_audioEnts[AudioID::Accept].addComponent<cro::AudioEmitter>() = m_menuSounds.getEmitter("accept");
    m_audioEnts[AudioID::Back] = m_uiScene.createEntity();
    m_audioEnts[AudioID::Back].addComponent<cro::AudioEmitter>() = m_menuSounds.getEmitter("back");
    m_audioEnts[AudioID::Start] = m_uiScene.createEntity();
    m_audioEnts[AudioID::Start].addComponent<cro::AudioEmitter>() = m_menuSounds.getEmitter("start_game");
    m_audioEnts[AudioID::Message] = m_uiScene.createEntity();
    m_audioEnts[AudioID::Message].addComponent<cro::AudioEmitter>() = m_menuSounds.getEmitter("message");
    m_audioEnts[AudioID::Nope] = m_uiScene.createEntity();
    m_audioEnts[AudioID::Nope].addComponent<cro::AudioEmitter>() = m_menuSounds.getEmitter("nope");
    m_audioEnts[AudioID::Poke] = m_uiScene.createEntity();
    m_audioEnts[AudioID::Poke].addComponent<cro::AudioEmitter>() = m_menuSounds.getEmitter("poke");
    m_audioEnts[AudioID::Title] = m_uiScene.createEntity();
    m_audioEnts[AudioID::Title].addComponent<cro::AudioEmitter>() = m_menuSounds.getEmitter("title");
}

cro::Entity MenuState::createScene()
{
    //registerWindow([&]()
    //    {
    //        ImGui::Begin("Sun");

    //        static float multiplier = 1.f;
    //        if (ImGui::SliderFloat("Multiplier", &multiplier, 1.f, 50.f))
    //        {
    //            m_backgroundScene.getSystem<cro::ModelRenderer>()->setLightMultiplier(multiplier);
    //        }

    //        ImGui::End();
    //    });

    m_backgroundScene.enableSkybox();

    cro::AudioMixer::setPrefadeVolume(0.f, MixerChannel::Music);
    cro::AudioMixer::setPrefadeVolume(0.f, MixerChannel::Effects);
    cro::AudioMixer::setPrefadeVolume(0.f, MixerChannel::Environment);

    //fade in entity
    auto audioEnt = m_backgroundScene.createEntity();
    audioEnt.addComponent<cro::Callback>().active = true;
    audioEnt.getComponent<cro::Callback>().setUserData<float>(0.f);
    audioEnt.getComponent<cro::Callback>().function =
        [&](cro::Entity e, float dt)
    {
        static constexpr float MaxTime = 2.f;

        auto& currTime = e.getComponent<cro::Callback>().getUserData<float>();
        currTime = std::min(MaxTime, currTime + dt);
        
        float progress = currTime / MaxTime;
        cro::AudioMixer::setPrefadeVolume(progress, MixerChannel::Music);
        cro::AudioMixer::setPrefadeVolume(progress, MixerChannel::Effects);
        cro::AudioMixer::setPrefadeVolume(progress, MixerChannel::Environment);
        
        if(currTime == MaxTime)
        {
            e.getComponent<cro::Callback>().active = false;
            m_backgroundScene.destroyEntity(e);
        }
    };

   
    cro::ModelDefinition md(m_resources);


    //load random / seasonal props
    auto [propFilePath, spooky, fireworks, timeOfDay] = getPropPath();

    std::vector<glm::vec3> polePositions;
    cro::ConfigFile propFile;
    if (propFile.loadFromFile("assets/golf/menu/" + propFilePath))
    {
        const auto& objs = propFile.getObjects();
        for (const auto& obj : objs)
        {
            const auto& objName = obj.getName();
            if (objName == "prop")
            {
                glm::vec3 position(0.f);
                float rotation = 0.f;
                glm::vec3 scale(1.f);
                std::string propModelPath;
                std::size_t animation = 0;

                struct Light final
                {
                    cro::Colour colour;
                    std::string animation;
                    float size = 1.f;
                    float brightness = 0.3f;
                    bool active = false;
                }light;

                const auto& modelObjs = obj.getObjects();
                for (const auto& modelObj : modelObjs)
                {
                    if (modelObj.getName() == "light")
                    {
                        const auto& lightProps = modelObj.getProperties();
                        for (const auto& p : lightProps)
                        {
                            const auto& pName = p.getName();
                            if (pName == "radius")
                            {
                                light.size = p.getValue<float>() * 2.f;
                                light.active = true;
                            }
                            else if (pName == "colour")
                            {
                                light.colour = p.getValue<cro::Colour>();
                                light.active = true;
                            }
                            else if (pName == "animation")
                            {
                                light.animation = p.getValue<std::string>();
                                light.active = true;
                            }
                            else if (pName == "brightness")
                            {
                                light.brightness = std::clamp(p.getValue<float>(), 0.f, 1.f);
                                light.active = true;
                            }
                        }
                    }
                }

                const auto& modelProps = obj.getProperties();
                for (const auto& prop : modelProps)
                {
                    const auto& propName = prop.getName();
                    if (propName == "model")
                    {
                        propModelPath = prop.getValue<std::string>();
                    }
                    else if (propName == "position")
                    {
                        position = prop.getValue<glm::vec3>();
                    }
                    else if (propName == "rotation")
                    {
                        rotation = prop.getValue<float>() * cro::Util::Const::degToRad;
                    }
                    else if (propName == "scale")
                    {
                        scale = prop.getValue<glm::vec3>();
                    }
                    else if (propName == "animation")
                    {
                        animation = prop.getValue<std::uint32_t>();
                    }
                }

                if (!propModelPath.empty()
                    && md.loadFromFile(propModelPath))
                {
                    auto entity = m_backgroundScene.createEntity();
                    entity.addComponent<cro::Transform>().setPosition(position);
                    entity.getComponent<cro::Transform>().setRotation(cro::Transform::Y_AXIS, rotation);
                    entity.getComponent<cro::Transform>().setScale(scale);
                    md.createModel(entity);

                    if (md.hasSkeleton())
                    {
                        auto mat = m_resources.materials.get(m_materialIDs[MaterialID::CelTexturedSkinned]);
                        applyMaterialData(md, mat);
                        entity.getComponent<cro::Model>().setMaterial(0, mat);
                        entity.getComponent<cro::Skeleton>().play(animation);
                    }
                    else
                    {
                        auto mat = m_resources.materials.get(m_materialIDs[MaterialID::CelTextured]);
                        for (auto j = 0u; j < md.getMaterialCount(); ++j)
                        {
                            applyMaterialData(md, mat, j);
                            entity.getComponent<cro::Model>().setMaterial(j, mat);
                        }
                    }

                    if (light.active
                        && timeOfDay == TimeOfDay::Night)
                    {
                        entity.addComponent<LightmapProjector>().size = light.size;
                        entity.getComponent<LightmapProjector>().colour = light.colour;
                        entity.getComponent<LightmapProjector>().brightness = light.brightness;

                        if (!light.animation.empty())
                        {
                            entity.getComponent<LightmapProjector>().setPattern(light.animation);
                        }
                    }
                }
            }
            else if (objName == "flags")
            {
                for (const auto& p : obj.getProperties())
                {
                    if (p.getName() == "position")
                    {
                        polePositions.push_back(p.getValue<glm::vec3>());
                    }
                }
            }
        }
    }

    m_backgroundScene.setStarsAmount(m_sharedData.menuSky.stars);
    m_backgroundScene.setSkyboxColours(SkyBottom, m_sharedData.menuSky.skyBottom, m_sharedData.menuSky.skyTop);

    auto sunEnt = m_backgroundScene.getSunlight();
    sunEnt.getComponent<cro::Transform>().setLocalTransform(glm::inverse(glm::lookAt(m_sharedData.menuSky.sunPos, glm::vec3(0.f), cro::Transform::Y_AXIS)));
    sunEnt.getComponent<cro::Sunlight>().setColour(m_sharedData.menuSky.sunColour);


//#define BUNS
#ifdef BUNS
    registerWindow([&]() 
        {
            ImGui::Begin("Sky");

            auto cols = m_backgroundScene.getSkyboxColours();
            ImVec4 top = cols.top;
            ImVec4 bottom = cols.middle;

            if (ImGui::ColorEdit3("Sky Top", &top.x))
            {
                cols.top = top;
                m_backgroundScene.setSkyboxColours(cols);
            }
            if (ImGui::ColorEdit3("Sky Bottom", &bottom.x))
            {
                cols.middle = bottom;
                m_backgroundScene.setSkyboxColours(cols);
            }

            ImVec4 sun = m_backgroundScene.getSunlight().getComponent<cro::Sunlight>().getColour();
            if (ImGui::ColorEdit3("Sun", &sun.x))
            {
                m_backgroundScene.getSunlight().getComponent<cro::Sunlight>().setColour(cro::Colour(sun));
            }

            glm::vec3 sunP = m_backgroundScene.getSunlight().getComponent<cro::Transform>().getPosition();
            if (ImGui::SliderFloat("Sun Height", &sunP.y, 0.1f, 50.f))
            {
                m_backgroundScene.getSunlight().getComponent<cro::Transform>().setLocalTransform(glm::inverse(glm::lookAt(sunP, glm::vec3(0.f), cro::Transform::Y_AXIS)));
            }

            float starsAmount = m_backgroundScene.getStarsAmount();
            if (ImGui::SliderFloat("Stars", &starsAmount, 0.f, 1.f))
            {
                m_backgroundScene.setStarsAmount(starsAmount);
            }

            if (ImGui::Button("Save"))
            {
                if (auto path = cro::FileSystem::saveFileDialogue("", "cfg"); !path.empty())
                {
                    cro::ConfigFile cfg;
                    auto* skyObj = cfg.addObject("sky");
                    skyObj->addProperty("top").setValue(top);
                    skyObj->addProperty("bottom").setValue(bottom);
                    skyObj->addProperty("stars").setValue(starsAmount);
                    skyObj->addProperty("sun_position").setValue(sunP);
                    skyObj->addProperty("sun_colour").setValue(sun);
                    cfg.save(path);
                }
            }
            ImGui::End();        
        });
#endif

    auto texID = MaterialID::CelTextured;
    auto bollardTexID = MaterialID::CelTextured;

    std::string pavilionPath = "assets/golf/models/menu_pavilion.cmt";
    std::string bollardPath = "assets/golf/models/bollard_day.cmt";
    std::string phoneBoxPath = "assets/golf/models/phone_box.cmt";
    std::string cartPath = "assets/golf/models/menu/cart.cmt";

    if (timeOfDay == TimeOfDay::Night)
    {
        texID = MaterialID::CelTexturedMasked;
        pavilionPath = "assets/golf/models/menu_pavilion_night.cmt";
        phoneBoxPath = "assets/golf/models/phone_box_night.cmt";
        cartPath = "assets/golf/models/menu/cart_night.cmt";
    }
    if (timeOfDay != TimeOfDay::Day)
    {
        bollardTexID = MaterialID::CelTexturedMasked;
        bollardPath = "assets/golf/models/bollard_day_night.cmt";
    }

    if (md.loadFromFile(pavilionPath))
    {
        auto mat = m_resources.materials.get(m_materialIDs[texID]);

        applyMaterialData(md, mat);

        auto entity = m_backgroundScene.createEntity();
        entity.addComponent<cro::Transform>();
        md.createModel(entity);
        entity.getComponent<cro::Model>().setMaterial(0, mat);
    }

    if (md.loadFromFile(bollardPath))
    {
        constexpr std::array positions =
        {
            glm::vec3(7.2f, 0.f, 12.f),
            glm::vec3(7.2f, 0.f, 3.5f),
            //glm::vec3(-10.5f, 0.f, 12.5f),
            glm::vec3(-8.2f, 0.f, 3.5f)
        };
        int buns = 0;
        for (auto pos : positions)
        {
            auto entity = m_backgroundScene.createEntity();
            entity.addComponent<cro::Transform>().setPosition(pos);
            md.createModel(entity);

            auto mat = m_resources.materials.get(m_materialIDs[bollardTexID]);
            applyMaterialData(md, mat);
            entity.getComponent<cro::Model>().setMaterial(0, mat);

            if (timeOfDay == TimeOfDay::Night
                || timeOfDay == TimeOfDay::Evening)
            {
                buns++;

                entity.addComponent<LightmapProjector>().size = 6.f;
                entity.getComponent<LightmapProjector>().colour = TextNormalColour;
                entity.getComponent<LightmapProjector>().brightness = 0.3f;

                if (buns == 2)
                {
                    entity.getComponent<LightmapProjector>().setPattern("lllllllllllllllllllmlmlmllkllklllkllllk");
                }
            }
        }
    }

    if (md.loadFromFile("assets/golf/models/menu_ground.cmt"))
    {
        auto entity = m_backgroundScene.createEntity();
        entity.addComponent<cro::Transform>();
        md.createModel(entity);
        auto texturedMat = m_resources.materials.get(m_materialIDs[MaterialID::Ground]);
        applyMaterialData(md, texturedMat);
        entity.getComponent<cro::Model>().setMaterial(0, texturedMat);
        entity.getComponent<cro::Model>().setRenderFlags(~BallRenderFlags);
    }

    if (md.loadFromFile(phoneBoxPath))
    {
        auto entity = m_backgroundScene.createEntity();
        entity.addComponent<cro::Transform>().setPosition({ 8.2f, 0.f, 13.2f });
        entity.getComponent<cro::Transform>().setScale(glm::vec3(0.7f));
        md.createModel(entity);

        auto texturedMat = m_resources.materials.get(m_materialIDs[texID]);
        applyMaterialData(md, texturedMat);
        entity.getComponent<cro::Model>().setMaterial(0, texturedMat);
    }

    if (md.loadFromFile("assets/golf/models/woof.cmt"))
    {
        auto entity = m_backgroundScene.createEntity();
        entity.addComponent<cro::Transform>().setPosition({ 9.2f, 0.f, 14.2f });
        entity.getComponent<cro::Transform>().setRotation(cro::Transform::Y_AXIS, -0.7f);
        entity.getComponent<cro::Transform>().setScale(glm::vec3(0.65f));
        md.createModel(entity);
        auto texturedMat = m_resources.materials.get(m_materialIDs[MaterialID::CelTexturedSkinned]);
        applyMaterialData(md, texturedMat);
        entity.getComponent<cro::Model>().setMaterial(0, texturedMat);
        entity.getComponent<cro::Skeleton>().play(0, 2.f);
        struct WoofData final
        {
            std::int32_t anim = 0;
            float currentTime = 6.f;
        };
        entity.addComponent<cro::Callback>().active = true;
        entity.getComponent<cro::Callback>().setUserData<WoofData>();
        entity.getComponent<cro::Callback>().function =
            [](cro::Entity e, float dt)
            {
                auto& [anim, currTime] = e.getComponent<cro::Callback>().getUserData<WoofData>();
                currTime -= dt;
                switch (anim)
                {
                default:
                    if (e.getComponent<cro::Skeleton>().getState() == cro::Skeleton::Stopped)
                    {
                        anim = 0;
                        e.getComponent<cro::Skeleton>().play(anim, 2.f, 0.1f);
                        currTime = static_cast<float>(cro::Util::Random::value(10, 16));
                    }
                    break;
                case 0:
                    if (currTime < 0.f)
                    {
                        anim = cro::Util::Random::value(0, 4) == 0 ? 2 : 1;
                        e.getComponent<cro::Skeleton>().play(anim, 1.f, 0.1f);
                    }
                    break;
                }
            };
    }

    if (md.loadFromFile("assets/golf/models/garden_bench.cmt"))
    {
        auto entity = m_backgroundScene.createEntity();
        entity.addComponent<cro::Transform>().setPosition({ 12.2f, 0.f, 13.6f });
        entity.getComponent<cro::Transform>().rotate(cro::Transform::Y_AXIS, -90.f * cro::Util::Const::degToRad);
        md.createModel(entity);

        auto texturedMat = m_resources.materials.get(m_materialIDs[MaterialID::CelTextured]);
        applyMaterialData(md, texturedMat);
        entity.getComponent<cro::Model>().setMaterial(0, texturedMat);
    }

    if (md.loadFromFile("assets/golf/models/sign_post.cmt"))
    //if (md.loadFromFile("assets/golf/models/rowboat.cmt"))
    {
        auto entity = m_backgroundScene.createEntity();
        entity.addComponent<cro::Transform>().setPosition({ -10.f, 0.f, 12.f });
        entity.getComponent<cro::Transform>().rotate(cro::Transform::Y_AXIS, -150.f * cro::Util::Const::degToRad);
        md.createModel(entity);

        auto texturedMat = m_resources.materials.get(m_materialIDs[MaterialID::CelTextured]);
        applyMaterialData(md, texturedMat);
        entity.getComponent<cro::Model>().setMaterial(0, texturedMat);

        /*auto clothMat = m_resources.materials.get(m_materialIDs[MaterialID::Cloth]);
        applyMaterialData(md, clothMat, 1);
        entity.getComponent<cro::Model>().setMaterial(1, clothMat);*/
    }

    if (md.loadFromFile("assets/golf/models/skybox/horizon01.cmt"))
    {
        auto entity = m_backgroundScene.createEntity();
        entity.addComponent<cro::Transform>().setScale(glm::vec3(15.5f));
        md.createModel(entity);
        entity.getComponent<cro::Model>().setMaterialProperty(0, "u_colour", m_sharedData.menuSky.sunColour);
    }


    //billboards
    auto shrubPath = m_sharedData.treeQuality == SharedStateData::TreeQuality::Classic ?
        "assets/golf/models/shrubbery_low.cmt" :
        "assets/golf/models/shrubbery.cmt";
    if (md.loadFromFile(shrubPath))
    {
        auto entity = m_backgroundScene.createEntity();
        entity.addComponent<cro::Transform>();
        md.createModel(entity);

        auto billboardMat = m_resources.materials.get(m_materialIDs[MaterialID::Billboard]);
        applyMaterialData(md, billboardMat);

        auto& noiseTex = m_resources.textures.get("assets/golf/images/wind.png");
        noiseTex.setRepeated(true);
        noiseTex.setSmooth(true);
        billboardMat.setProperty("u_noiseTexture", noiseTex);

        billboardMat.name = "billboard";
        entity.getComponent<cro::Model>().setMaterial(0, billboardMat);

        billboardMat = m_resources.materials.get(m_materialIDs[MaterialID::BillboardShadow]);
        applyMaterialData(md, billboardMat);
        billboardMat.setProperty("u_noiseTexture", noiseTex);
        entity.getComponent<cro::Model>().setShadowMaterial(0, billboardMat);

        if (entity.hasComponent<cro::BillboardCollection>())
        {
            std::vector<std::array<float, 2u>> bounds =
            {
                { 30.f, 0.f },
                { 80.f, 10.f },

                { 14.f, -23.f },
                { 62.f, -13.f },

                { -40.f, 0.f },
                { -30.f, 40.f },
            };

            auto& collection = entity.getComponent<cro::BillboardCollection>();

            for (auto i = 0u; i < bounds.size(); i += 2)
            {
                const auto& minBounds = bounds[i];
                const auto& maxBounds = bounds[i + 1];
                auto trees = pd::PoissonDiskSampling(2.8f, minBounds, maxBounds);
                for (auto [x, y] : trees)
                {
                    float scale = static_cast<float>(cro::Util::Random::value(12, 22)) / 10.f;

                    auto bb = m_billboardTemplates[cro::Util::Random::value(BillboardID::Tree01, BillboardID::Tree04)];
                    bb.position = { x, 0.f, -y };
                    bb.size *= scale;
                    collection.addBillboard(bb);
                }
            }

            //repeat for grass
            const std::array minBounds = { 10.5f, 12.f };
            const std::array maxBounds = { 26.f, 30.f };

            auto grass = pd::PoissonDiskSampling(1.f, minBounds, maxBounds);
            for (auto [x, y] : grass)
            {
                float scale = static_cast<float>(cro::Util::Random::value(8, 11)) / 10.f;

                auto bb = m_billboardTemplates[cro::Util::Random::value(BillboardID::Grass01, BillboardID::Flowers03)];
                bb.position = { -x, 0.1f, y };
                bb.size *= scale;
                collection.addBillboard(bb);
            }
        }
    }


    cro::ModelDefinition lightsDef(m_resources);
    if (timeOfDay == TimeOfDay::Night)
    {
        lightsDef.loadFromFile("assets/golf/models/menu/headlights.cmt");
        texID = MaterialID::CelTexturedMaskedLightMap;
    }

    //golf carts
    if (md.loadFromFile(cartPath))
    {
        std::array<std::string, 6u> passengerStrings =
        {
            "assets/golf/models/menu/driver01.cmt",
            "assets/golf/models/menu/passenger01.cmt",
            "assets/golf/models/menu/passenger02.cmt",
            "assets/golf/models/menu/driver02.cmt",
            "assets/golf/models/menu/passenger03.cmt",
            "assets/golf/models/menu/passenger04.cmt"
        };

        if (spooky)
        {
            passengerStrings[1] = "assets/golf/models/menu/spooky.cmt";
            passengerStrings[4] = "assets/golf/models/menu/spooky.cmt";
        }

        std::array<cro::Entity, 6u> passengers = {};

        cro::ModelDefinition passengerDef(m_resources);
        for (auto i = 0u; i < passengerStrings.size(); ++i)
        {
            if (passengerDef.loadFromFile(passengerStrings[i]))
            {
                passengers[i] = m_backgroundScene.createEntity();
                passengers[i].addComponent<cro::Transform>();
                passengerDef.createModel(passengers[i]);

                if (spooky && (i == 1 || i == 4))
                {
                    passengers[i].getComponent<cro::Transform>().setPosition({ -0.754f, 0.275f, -0.2f });
                    passengers[i].getComponent<cro::Transform>().setRotation(cro::Transform::Y_AXIS, -90.f * cro::Util::Const::degToRad);
                }

                cro::Material::Data material;
                if (passengers[i].hasComponent<cro::Skeleton>())
                {
                    material = m_resources.materials.get(m_materialIDs[MaterialID::CelTexturedSkinned]);
#ifndef CRO_DEBUG_
                    passengers[i].getComponent<cro::Skeleton>().play(0);
#endif
                }
                else
                {
                    material = m_resources.materials.get(m_materialIDs[MaterialID::CelTextured]);
                }
                applyMaterialData(passengerDef, material);
                passengers[i].getComponent<cro::Model>().setMaterial(0, material);
            }
        }



        auto entity = m_backgroundScene.createEntity();
        entity.addComponent<cro::Transform>().setPosition({ 5.f, 0.01f, 1.8f });
        entity.getComponent<cro::Transform>().rotate(cro::Transform::Y_AXIS, 87.f * cro::Util::Const::degToRad);
        md.createModel(entity);

        auto texturedMat = m_resources.materials.get(m_materialIDs[texID]);
        applyMaterialData(md, texturedMat);
        entity.getComponent<cro::Model>().setMaterial(0, texturedMat);

        //these ones move :)
        for (auto i = 0u; i < 2u; ++i)
        {
            entity = m_backgroundScene.createEntity();
            entity.addComponent<cro::Transform>().setPosition(glm::vec3(-10000.f));
            entity.addComponent<GolfCart>();
            md.createModel(entity);
            entity.getComponent<cro::Model>().setMaterial(0, texturedMat);

            entity.addComponent<cro::AudioEmitter>() = m_menuSounds.getEmitter("cart");
            entity.getComponent<cro::AudioEmitter>().play();

            for (auto j = 0; j < 3; ++j)
            {
                auto index = (i * 3) + j;
                if (passengers[index].isValid())
                {
                    entity.getComponent<cro::Transform>().addChild(passengers[index].getComponent<cro::Transform>());
                }
            }

            if (lightsDef.isLoaded())
            {
                auto lightsEnt = m_backgroundScene.createEntity();
                lightsEnt.addComponent<cro::Transform>();
                lightsDef.createModel(lightsEnt);

                entity.getComponent<cro::Transform>().addChild(lightsEnt.getComponent<cro::Transform>());

                glm::vec3 spotPos(2.3f, 0.01f, 0.6f);
                for (auto j = 0; j < 2; ++j)
                {
                    auto spotEnt = m_backgroundScene.createEntity();
                    spotEnt.addComponent<cro::Transform>().setPosition(spotPos);
                    spotEnt.addComponent<LightmapProjector>().size = 4.f;
                    spotEnt.getComponent<LightmapProjector>().colour = TextNormalColour;
                    spotEnt.getComponent<LightmapProjector>().brightness = 0.3f;
                    entity.getComponent<cro::Transform>().addChild(spotEnt.getComponent<cro::Transform>());
                    spotPos.z *= -1.f;
                }
            }
        }
    }

    static constexpr std::size_t MaxPoles = 6;
    if (polePositions.size() > MaxPoles)
    {
        polePositions.resize(MaxPoles);
    }
    createRopes(timeOfDay, polePositions);
    createClouds();

    if (fireworks)
    {
        createFireworks();
    }

    if (m_tod.doSnow())
    {
        createSnow();
    }

    //music
    auto entity = m_backgroundScene.createEntity();
    if (spooky)
    {
        entity.addComponent<cro::AudioEmitter>() = m_menuSounds.getEmitter("spooky_music");
    }
    else
    {
        entity.addComponent<cro::AudioEmitter>() = m_menuSounds.getEmitter("music");
    }
    entity.getComponent<cro::AudioEmitter>().play();
    entity.getComponent<cro::AudioEmitter>().setLooped(true);

    //update the 3D view
    auto updateView = [&](cro::Camera& cam)
    {
        auto winSize = glm::vec2(cro::App::getWindow().getSize());
        float maxScale = getViewScale();
        float scale = m_sharedData.pixelScale ? maxScale : 1.f;
        auto texSize = winSize / scale;

        auto invScale = (maxScale + 1) - scale;
        m_scaleBuffer.setData(invScale);

        ResolutionData d;
        d.resolution = texSize / invScale;
        m_resolutionBuffer.setData(d);

        //oh boy am I butchering this...
        std::uint32_t samples = m_sharedData.pixelScale ? 0 :
            m_sharedData.antialias ? m_sharedData.multisamples : 0;

        cro::RenderTarget::Context ctx(static_cast<std::uint32_t>(texSize.x), static_cast<std::uint32_t>(texSize.y), true, false, false, false, samples);

        m_sharedData.antialias = 
            m_backgroundTexture.create(ctx) 
            && m_sharedData.multisamples != 0
            && !m_sharedData.pixelScale;

        const auto res = m_sharedData.shadowQuality ? ShadowMapHigh : ShadowMapLow;
        cam.shadowMapBuffer.create(res, res);
        cam.setBlurPassCount(getBlurPassCount(m_sharedData.shadowQuality));

        cam.setPerspective(m_sharedData.fov * cro::Util::Const::degToRad, texSize.x / texSize.y, 0.1f, 600.f);
        cam.viewport = { 0.f, 0.f, 1.f, 1.f };
    };

    auto camEnt = m_backgroundScene.getActiveCamera();
    auto& cam = camEnt.getComponent<cro::Camera>();
    cam.resizeCallback = updateView;
    cam.shadowMapBuffer.create(ShadowMapLow, ShadowMapLow);
    cam.setMaxShadowDistance(38.f);
    cam.setShadowExpansion(140.f);
    //cam.setBlurPassCount(1);
    updateView(cam);

    /*camEnt.getComponent<cro::Transform>().setPosition({ 12.2f, 1.8f, 15.6f });
    registerWindow([camEnt]() mutable
        {
            ImGui::Begin("SFSD");
            auto p = camEnt.getComponent<cro::Transform>().getPosition();
            ImGui::Text("%3.2f, %3.2f, %3.2f", p.x, p.y, p.z);
            if (ImGui::Button("L"))
            {
                camEnt.getComponent<cro::Transform>().move(glm::vec3(-0.1f, 0.f, 0.f));
            }
            ImGui::SameLine();
            if (ImGui::Button("R"))
            {
                camEnt.getComponent<cro::Transform>().move(glm::vec3(0.1f, 0.f, 0.f));
            }
            if (ImGui::Button("F"))
            {
                camEnt.getComponent<cro::Transform>().move(glm::vec3(0.f, 0.f, -0.1f));
            }
            ImGui::SameLine();
            if (ImGui::Button("B"))
            {
                camEnt.getComponent<cro::Transform>().move(glm::vec3(0.f, 0.f, 0.1f));
            }

            ImGui::End();
        });*/

    camEnt.getComponent<cro::Transform>().setPosition({ -18.3f, 5.2f, 23.3144f });
    camEnt.getComponent<cro::Transform>().rotate(cro::Transform::Y_AXIS, -31.f * cro::Util::Const::degToRad);
    camEnt.getComponent<cro::Transform>().rotate(cro::Transform::X_AXIS, -8.f * cro::Util::Const::degToRad);

    //add the ambience to the cam cos why not
    camEnt.addComponent<cro::AudioEmitter>() = m_menuSounds.getEmitter(timeOfDay == TimeOfDay::Night ? "02" : "01");
    camEnt.getComponent<cro::AudioEmitter>().play();

    createExtras();

    //set up cam / models for ball preview
    createBallScene();    

    return createUI();

#ifndef USE_GNS
    //creates an ent which triggers pre-loading of score values
    //whilst hopefully not hammering the connection
    //struct FetchData final
    //{
    //    const float StepTime = 3.f;
    //    float currTime = StepTime;

    //    std::int32_t mapIndex = 0;
    //    std::uint8_t holeIndex = 0;
    //};

    //entity = m_uiScene.createEntity();
    //entity.addComponent<cro::Callback>().active = true;
    //entity.getComponent<cro::Callback>().setUserData<FetchData>();
    //entity.getComponent<cro::Callback>().function =
    //    [&](cro::Entity e, float dt)
    //    {
    //        auto& [StepTime, currTime, mapIndex, holeIndex] = e.getComponent<cro::Callback>().getUserData<FetchData>();
    //        currTime -= dt;

    //        if (currTime < 0)
    //        {
    //            if (auto s = Social::getTopFive(CourseNames[mapIndex], holeIndex);
    //                s.empty())
    //            {
    //                //only reset the time if there was no string cached (and therefore a download was triggered)
    //                currTime += StepTime;
    //            }
    //            holeIndex++;

    //            if (holeIndex == 3)
    //            {
    //                holeIndex = 0;
    //                mapIndex++;

    //                if (mapIndex == CourseNames.size())
    //                {
    //                    e.getComponent<cro::Callback>().active = false;
    //                    m_uiScene.destroyEntity(e);
    //                }
    //            }
    //        }
    //    };
#endif
}

MenuState::PropFileData MenuState::getPropPath() const
{
    PropFileData ret;
    //ret.timeOfDay = TimeOfDay::Night;
    //ret.propFilePath = "geranium.bgd";
    //ret.fireworks = true;
    //m_sharedData.menuSky = Skies[ret.timeOfDay];
    //return ret;

    const auto mon = cro::SysTime::now().months();
    const auto day = cro::SysTime::now().days();

    ret.spooky = mon == 10 && day > 22;
    if (ret.spooky)
    {
        ret.propFilePath = "spooky.bgd";
        ret.timeOfDay = TimeOfDay::Night;
        ret.fireworks = day == 24;
        m_sharedData.menuSky = Skies[TimeOfDay::Night];
        return ret;
    }
    else if (mon == 2 && day == 2)
    {
        ret.propFilePath = "geranium.bgd";
    }
    else if (mon == 5 && day == 4)
    {
        ret.propFilePath = "midori.bgd";
    }
    else if (mon == 6 && day == 21)
    {
        ret.propFilePath = "somer.bgd";
        //ret.fireworks = true;
    }
    else
    {
        const std::array paths =
        {
            std::string("00.bgd"),
            std::string("01.bgd"),
            std::string("02.bgd"),
            std::string("03.bgd")
        };
        ret.propFilePath = paths[cro::Util::Random::value(0u, paths.size() - 1)];
    }

    
    ret.timeOfDay = m_tod.getTimeOfDay();
    m_sharedData.menuSky = Skies[ret.timeOfDay];

    //see if we want fireworks
    if (ret.timeOfDay == TimeOfDay::Night)
    {
        switch (mon)
        {
        default: break;
        case 11:
            ret.fireworks = day == 25;
            break;
        case 12:
            ret.fireworks = (day == 12 || day == 31);
            break;
        case 1:
            ret.fireworks = day == 1;
            break;
        case 2:
            ret.fireworks = day == 2;
            break;
        case 6:
            ret.fireworks =( day == 16 || day == 21);
            break;
        }
    }

    return ret;
}

void MenuState::createClouds()
{
    const std::array Paths =
    {
        std::string("assets/golf/models/skybox/clouds/cloud01.cmt"),
        std::string("assets/golf/models/skybox/clouds/cloud02.cmt"),
        std::string("assets/golf/models/skybox/clouds/cloud03.cmt"),
        std::string("assets/golf/models/skybox/clouds/cloud04.cmt")
    };

    cro::ModelDefinition md(m_resources);
    std::vector<cro::ModelDefinition> definitions;

    for (const auto& path : Paths)
    {
        if (md.loadFromFile(path))
        {
            definitions.push_back(md);
        }
    }

    if (!definitions.empty())
    {
        std::string wobble;
        if (m_sharedData.vertexSnap)
        {
            wobble = "#define WOBBLE\n";
        }

        m_resources.shaders.loadFromString(ShaderID::Cloud, CloudOverheadVertex, CloudOverheadFragment, "#define MAX_RADIUS 106\n#define FEATHER_EDGE\n" + wobble);
        auto& shader = m_resources.shaders.get(ShaderID::Cloud);
        if (m_sharedData.vertexSnap)
        {
            m_resolutionBuffer.addShader(shader);
        }

        auto matID = m_resources.materials.add(shader);
        auto material = m_resources.materials.get(matID);

        material.setProperty("u_skyColourTop", m_backgroundScene.getSkyboxColours().top);
        material.setProperty("u_skyColourBottom", m_backgroundScene.getSkyboxColours().middle);

        auto seed = static_cast<std::uint32_t>(std::time(nullptr));
        static constexpr std::array MinBounds = { 0.f, 0.f };
        static constexpr std::array MaxBounds = { 280.f, 280.f };
        auto positions = pd::PoissonDiskSampling(40.f, MinBounds, MaxBounds, 30u, seed);

        auto Offset = 140.f;
        std::size_t modelIndex = 0;

        for (const auto& position : positions)
        {
            float height = static_cast<float>(cro::Util::Random::value(20, 40));
            glm::vec3 cloudPos(position[0] - Offset, height, -position[1] + Offset);


            auto entity = m_backgroundScene.createEntity();
            entity.addComponent<cro::Transform>().setPosition(cloudPos);
            entity.addComponent<Cloud>().speedMultiplier = static_cast<float>(cro::Util::Random::value(10, 22)) / 100.f;
            definitions[modelIndex].createModel(entity);
            entity.getComponent<cro::Model>().setMaterial(0, material);

            float scale = static_cast<float>(cro::Util::Random::value(5, 10));
            entity.getComponent<cro::Transform>().setScale(glm::vec3(scale));

            modelIndex = (modelIndex + 1) % definitions.size();
        }
    }
}

void MenuState::createRopes(std::int32_t timeOfDay, const std::vector<glm::vec3>& polePos)
{
    if (polePos.size() > 1)
    {
        cro::ModelDefinition md(m_resources);
        if (md.loadFromFile("assets/golf/models/menu/flagpole.cmt", true))
        {
            std::vector<glm::mat4> tx;
            for (auto p : polePos)
            {
                tx.push_back(glm::translate(glm::mat4(1.f), p));
            }

            //instance flag poles from positions
            cro::Entity flags = m_backgroundScene.createEntity();
            flags.addComponent<cro::Transform>();
            md.createModel(flags);
            flags.getComponent<cro::Model>().setInstanceTransforms(tx);
            //TODO - do we want to create an instanced material *just* for flag poles?
            //trouble is the unlit default shader doesn't include sunlight

            m_resources.shaders.loadFromString(ShaderID::Rope, cro::ModelRenderer::getDefaultVertexShader(cro::ModelRenderer::VertexShaderID::Unlit), RopeFrag);
            auto matID = m_resources.materials.add(m_resources.shaders.get(ShaderID::Rope));
            auto material = m_resources.materials.get(matID);
            material.setProperty("u_colour", CD32::Colours[CD32::GreyLight] * m_sharedData.menuSky.sunColour);

            const auto shaderID = m_resources.shaders.loadBuiltIn(cro::ShaderResource::ShadowMap, cro::ShaderResource::DepthMap);
            const auto shadowMatID = m_resources.materials.add(m_resources.shaders.get(shaderID));
            static constexpr std::int32_t NodeCount = 6;

            const auto createRopeMesh = [&](glm::vec3 pos, std::size_t ropeID)
                {
                    //position only, line strip
                    auto entity = m_backgroundScene.createEntity();
                    entity.addComponent<cro::Transform>().setPosition(pos);
                    auto meshID = m_resources.meshes.loadMesh(cro::DynamicMeshBuilder(cro::VertexProperty::Position, 1, GL_LINE_STRIP, GL_UNSIGNED_BYTE));
                    entity.addComponent<cro::Model>(m_resources.meshes.getMesh(meshID), material);

                    if (timeOfDay != TimeOfDay::Night)
                    {
                        entity.addComponent<cro::ShadowCaster>();
                        entity.getComponent<cro::Model>().setShadowMaterial(0, m_resources.materials.get(shadowMatID));
                    }

                    //indices are fixed at nodecount + 2 for anchors
                    std::vector<std::uint8_t> indices;
                    for (auto i = 0; i < NodeCount + 2; ++i)
                    {
                        indices.push_back(i);
                    }
                    auto* meshData = &entity.getComponent<cro::Model>().getMeshData();
                    auto* submesh = &meshData->indexData[0];
                    submesh->indexCount = static_cast<std::uint32_t>(indices.size());
                    cro::DynamicMeshBuilder::setIndexData(*meshData, { {indices.data(), indices.size()} });
                    
                    //just has to pass culling - TODO use start and end points
                    meshData->boundingBox = { glm::vec3(-15.f), glm::vec3(15.f) };
                    meshData->boundingSphere = meshData->boundingBox;


                    //verts are updated via callback - we could have a static mesh and set positions
                    //via a uniform BUT we're still sending the same amount of data every time and
                    //that would actually require a more expensive shader...
                    entity.addComponent<cro::Callback>().active = true;
                    entity.getComponent<cro::Callback>().function =
                        [&, ropeID, meshData](cro::Entity e, float)
                        {
                            const auto& verts = m_backgroundScene.getSystem<RopeSystem>()->getNodePositions(ropeID);

                            meshData->vertexCount = verts.size();
                            cro::DynamicMeshBuilder::setVertexData(*meshData, cro::DataArray(verts.data(), verts.size()));
                        };
                };


            if (timeOfDay == TimeOfDay::Night)
            {
                m_resources.shaders.loadFromString(ShaderID::Lantern, LanternVert, LanternFrag);
            }
            else
            {
                m_resources.shaders.loadFromString(ShaderID::Lantern, CelVertexShader, CelFragmentShader, "#define VERTEX_COLOURED\n#define BALL_COLOUR\n");
            }
            matID = m_resources.materials.add(m_resources.shaders.get(ShaderID::Lantern));
            
            auto lightMaterial = m_resources.materials.get(matID);
            if (md.loadFromFile("assets/golf/models/menu/lantern.cmt"))
            {
                applyMaterialData(md, lightMaterial);
            }
            const std::array LightColours = 
            { 
                CD32::Colours[CD32::BeigeMid],
                CD32::Colours[CD32::Yellow], 
                CD32::Colours[CD32::Orange],
                CD32::Colours[CD32::BlueLight],
                CD32::Colours[CD32::GreyLight],
                CD32::Colours[CD32::PinkLight],
                CD32::Colours[CD32::GreenLight],
            };

            for (auto i = 0u; i < polePos.size() - 1; ++i)
            {
                const auto rope = m_backgroundScene.getSystem<RopeSystem>()->addRope(polePos[i], polePos[i+1], 0.001f);
                for (auto j = 0; j < NodeCount; ++j)
                {
                    const auto scale = 1.f + cro::Util::Random::value(-0.2f, 0.5f);

                    auto entity = m_backgroundScene.createEntity();
                    entity.addComponent<cro::Transform>().setScale(glm::vec3(scale));
                    entity.addComponent<RopeNode>(rope);

                    //load models for lights
                    //TODO could have a version with flags on instead of lanterns?
                    
                    if (md.isLoaded())
                    {
                        const auto& colour = LightColours[cro::Util::Random::value(0u, LightColours.size() - 1)];

                        md.createModel(entity);
                        entity.getComponent<cro::Model>().setMaterial(0, lightMaterial);
                        entity.getComponent<cro::Model>().setMaterialProperty(0, "u_ballColour", colour);

                        if (timeOfDay != TimeOfDay::Night)
                        {
                            entity.addComponent<cro::ShadowCaster>();
                            entity.getComponent<cro::Model>().setShadowMaterial(0, m_resources.materials.get(shadowMatID));
                        }
                        else
                        {
                            entity.addComponent<LightmapProjector>().colour = colour;
                            entity.getComponent<LightmapProjector>().size = 6.f * scale; //TODO how do we determine this
                            entity.getComponent<LightmapProjector>().brightness = 0.3f; //and this based on model size / distance?
                        }
                    }
                }
                createRopeMesh(polePos[i], rope);
            }
        }
    }
}

void MenuState::createFireworks()
{
    cro::SphereBuilder builder(5.f);
    const auto meshID = m_resources.meshes.loadMesh(builder);
    auto& meshData = m_resources.meshes.getMesh(meshID);
    meshData.primitiveType = GL_POINTS;
    meshData.indexData[0].primitiveType = GL_POINTS;


    m_resources.shaders.loadFromString(ShaderID::Firework, FireworkVert, FireworkFragment, "#define GRAVITY 0.6\n#define POINT_SIZE 50.0\n");
    auto& shader = m_resources.shaders.get(ShaderID::Firework);
    m_scaleBuffer.addShader(shader);
    auto materialID = m_resources.materials.add(shader);

    auto material = m_resources.materials.get(materialID);
    material.blendMode = cro::Material::BlendMode::Additive;

    auto* fireworkSystem = m_backgroundScene.addSystem<FireworksSystem>(cro::App::getInstance().getMessageBus(), meshData, material);

    static constexpr float MinRadius = 15.f;
    static constexpr float MaxRadius = 35.f;

    static constexpr std::array<float, 3U> MinBounds = { -MaxRadius / 2.f, MinRadius, -MaxRadius * 2.f };
    static constexpr std::array<float, 3U> MaxBounds = { MaxRadius, MaxRadius, MinRadius };

    auto positions = pd::PoissonDiskSampling(10.75f, MinBounds, MaxBounds);
    std::shuffle(positions.begin(), positions.end(), cro::Util::Random::rndEngine);
    for (const auto& p : positions)
    {
        glm::vec3 worldPos(p[0], p[1], p[2]);
        const auto l = glm::length(worldPos);
        if (l < MaxRadius && l > MinRadius)
        {
            fireworkSystem->addPosition(worldPos);
        }
    }
}

void MenuState::createSnow()
{
    const std::array<float, 3u> AreaStart = { -30.f, 0.f, -10.f };
    const std::array<float, 3u> AreaEnd = { 30.f, 50.f, 30.f }; //NOTE the height has to be set as a shader define, below

    const auto points = pd::PoissonDiskSampling(2.3f, AreaStart, AreaEnd, 30u, static_cast<std::uint32_t>(std::time(nullptr)));

    const auto meshID = m_resources.meshes.loadMesh(cro::DynamicMeshBuilder(cro::VertexProperty::Position | cro::VertexProperty::Colour, 1, GL_POINTS, GL_UNSIGNED_SHORT));

    //TODO this is just repeated from Weather.cpp so we can do some code reuse here instead.
    struct Vertex final
    {
        glm::vec3 position = glm::vec3(0.f);
        cro::Detail::ColourLowP colour = cro::Colour::White;

        Vertex() = default;
        Vertex(float x, float y, float z)
            : position(x, y, z) {
        }
    };

    auto* meshData = &m_resources.meshes.getMesh(meshID);
    meshData->attributes[cro::Mesh::Attribute::Colour].glType = GL_UNSIGNED_BYTE;
    meshData->attributes[cro::Mesh::Attribute::Colour].glNormalised = GL_TRUE;
    meshData->vertexSize = cro::MeshBuilder::getVertexSize(meshData->attributes);

    std::vector<Vertex> verts;
    std::vector<std::uint16_t> indices;
    const std::uint32_t stride = 1;
    for (auto i = 0u; i < points.size(); i += stride)
    {
        verts.emplace_back(points[i][0], points[i][1], points[i][2]);
        indices.push_back(i);
    }

    meshData->vertexCount = points.size() / stride;
    cro::DynamicMeshBuilder::setVertexData(*meshData, cro::DataArray(verts.data(), verts.size()));

    auto* submesh = &meshData->indexData[0];
    submesh->indexCount = static_cast<std::uint32_t>(indices.size());
    cro::DynamicMeshBuilder::setIndexData(*meshData, { {indices.data(), indices.size()} });

    meshData->boundingBox[0] = { AreaStart[0], AreaStart[1], AreaStart[2] };
    meshData->boundingBox[1] = { AreaEnd[0], AreaEnd[1], AreaEnd[2] };
    meshData->boundingSphere.centre = meshData->boundingBox[0] + ((meshData->boundingBox[1] - meshData->boundingBox[0]) / 2.f);
    meshData->boundingSphere.radius = glm::length((meshData->boundingBox[1] - meshData->boundingBox[0]) / 2.f);

    m_resources.shaders.loadFromString(ShaderID::Weather, WeatherVertex, WireframeFragment, "#define EASE_SNOW\n#define SYSTEM_HEIGHT 50.0\n");

    const auto& shader = m_resources.shaders.get(ShaderID::Weather);
    const auto materialID = m_resources.materials.add(shader);
    auto material = m_resources.materials.get(materialID);
    material.blendMode = cro::Material::BlendMode::Alpha;
    material.setProperty("u_colour", LeaderboardTextLight);

    auto entity = m_backgroundScene.createEntity();
    entity.addComponent<cro::Transform>();
    entity.addComponent<cro::Model>(m_resources.meshes.getMesh(meshID), material);

    m_windBuffer.addShader(shader);
    m_scaleBuffer.addShader(shader);
}

void MenuState::createExtras()
{
    if (cro::FileSystem::fileExists("dlc/craewall/models/props/rabbit.cmt"))
    {
        cro::ModelDefinition md(m_resources);
        if (md.loadFromFile("dlc/craewall/models/props/rabbit.cmt"))
        {
            auto material = m_resources.materials.get(m_materialIDs[MaterialID::CelTexturedSkinned]);
            applyMaterialData(md, material);

            for (auto i = 0u; i < 3u; ++i)
            {
                auto entity = m_backgroundScene.createEntity();
                entity.addComponent<cro::Transform>().setPosition({ -13.f, 0.f, 16.f });
                md.createModel(entity);

                entity.getComponent<cro::Model>().setMaterial(0, material);
                entity.addComponent<cro::Callback>().active = true;
                entity.getComponent<cro::Callback>().function = BehaviourRabbit(nullptr, entity.getComponent<cro::Transform>().getPosition(), i);
            }
        }
    }
}

void MenuState::setVoiceCallbacks()
{
    //const auto voiceCreate =
    //    [&](const VoiceChat& vc, std::size_t idx)
    //    {
    //        if (!m_voiceEntities[idx].isValid())
    //        {
    //            m_voiceEntities[idx] = m_backgroundScene.createEntity();
    //            m_voiceEntities[idx].addComponent<cro::Transform>();
    //            m_voiceEntities[idx].addComponent<cro::AudioEmitter>().setSource(*vc.getStream(idx));
    //            m_voiceEntities[idx].getComponent<cro::AudioEmitter>().play();
    //            m_voiceEntities[idx].getComponent<cro::AudioEmitter>().setLooped(true);
    //            m_voiceEntities[idx].getComponent<cro::AudioEmitter>().setRolloff(0.f);
    //            m_voiceEntities[idx].getComponent<cro::AudioEmitter>().setMixerChannel(MixerChannel::Voice);

    //            LogI << "Created voice entity" << std::endl;
    //        }
    //    };
    //m_voiceChat.setCreationCallback(voiceCreate);

    //const auto voiceDelete =
    //    [&](std::size_t idx)
    //    {
    //        if (m_voiceEntities[idx].isValid())
    //        {
    //            m_voiceEntities[idx].getComponent<cro::AudioEmitter>().stop();
    //            m_backgroundScene.destroyEntity(m_voiceEntities[idx]);
    //            m_backgroundScene.simulate(0.f);

    //            m_voiceEntities[idx] = {};

    //            LogI << "Remove voice entity" << std::endl;
    //        }
    //    };
    //m_voiceChat.setDeletionCallback(voiceDelete);
}

#if defined USE_GNS && !defined DEMO
void MenuState::checkBeta()
{
    if (SteamBeta::isBetaAvailable())
    {
        auto messageStrings = cro::Util::String::tokenize(SteamBeta::getBetaDescription(), '\n');
        if (!messageStrings.empty())
        {
            const auto& font = m_sharedData.sharedResources->fonts.get(FontID::Info);
            
            cro::Entity entity = m_uiScene.createEntity();
            entity.addComponent<cro::Transform>();
            entity.addComponent<cro::Drawable2D>();
            entity.addComponent<cro::Text>(font).setString(messageStrings[0]);
            entity.getComponent<cro::Text>().setFillColour(TextNormalColour);
            entity.getComponent<cro::Text>().setCharacterSize(InfoTextSize);
            entity.getComponent<cro::Text>().setAlignment(cro::Text::Alignment::Right);
            entity.addComponent<cro::CommandTarget>().ID = CommandID::Menu::UIElement;
            entity.addComponent<UIElement>().relativePosition = { 1.f, 0.f };
            entity.getComponent<UIElement>().absolutePosition = { -2.f, 10.f };
            entity.getComponent<UIElement>().depth = 0.05f;
            entity.getComponent<UIElement>().resizeCallback =
                [&](cro::Entity e)
                {
                    glm::vec2 p(e.getComponent<cro::Transform>().getPosition());
                    e.getComponent<cro::Transform>().setPosition(p * m_viewScale);
                    e.getComponent<cro::Transform>().setScale(m_viewScale);
                };

            static constexpr float TextTime = 6.f;
            entity.addComponent<cro::Callback>().active = true;
            entity.getComponent<cro::Callback>().setUserData<std::pair<float, std::int32_t>>(TextTime, 0);
            entity.getComponent<cro::Callback>().function =
                [messageStrings](cro::Entity e, float dt)
                {
                    auto& [ct, idx] = e.getComponent<cro::Callback>().getUserData<std::pair<float, std::int32_t>>();
                    ct -= dt;
                    if (ct < 0)
                    {
                        ct += TextTime;
                        idx = (idx + 1) % messageStrings.size();

                        e.getComponent<cro::Text>().setString(messageStrings[idx]);
                    }
                };
            m_betaEntity = entity;
        }
    }
}
#endif

void MenuState::launchQuickPlay()
{
    m_sharedData.quickplayOpponents = 3;

    //make sure to always play with default profile
    m_rosterMenu.activeIndex = 0;
    setProfileIndex(0, false);
    m_profileData.activeProfileIndex = 0;
    m_profileData.playerProfiles[0].playerData.isCPU = false;
    m_profileData.playerProfiles[0].playerData.saveProfile();

    m_sharedData.hosting = true;
    m_sharedData.gameMode = GameMode::FreePlay;
    m_sharedData.localConnectionData.playerCount = 1;
    m_sharedData.localConnectionData.playerData[0].isCPU = false;

    m_sharedData.leagueRoundID = LeagueRoundID::Club;
    m_sharedData.clubLimit = 0;

    //start a local server and connect
    if (quickConnect(m_sharedData))
    {
        //we want this to last the entire run of the game, so statics
        //are probably amost (probably) acceptable here (this stops the
        //randomiser picking the same course twice in a row and actually
        //feels more random...)
        static std::vector<std::size_t> indices;
        if (indices.empty())
        {
            for (auto i = m_courseIndices[Range::Official].start; i < m_courseIndices[Range::Official].count; ++i)
            {
                indices.push_back(i);
            }
            std::shuffle(indices.begin(), indices.end(), cro::Util::Random::rndEngine);
        }
        static std::size_t indexIndex = 0;
        indexIndex = (indexIndex + 1) % indices.size();

        m_sharedData.courseIndex = indices[indexIndex];
        m_sharedData.mapDirectory = m_sharedCourseData.courseData[m_sharedData.courseIndex].directory;

        //set the course
        auto data = serialiseString(m_sharedData.mapDirectory);
        m_sharedData.clientConnection.netClient.sendPacket(PacketID::MapInfo, data.data(), data.size(), net::NetFlag::Reliable, ConstVal::NetChannelStrings);

        //now we wait for the server to send us the map name so we know the
        //course has been set. Then the network event handler PacketID::ConnectionAccepted
        //applies the random options
    }
    else
    {
        //error message is set by quickConnect()
        requestStackPush(StateID::Error); //error makes sure to reset any connection
    }
}

void MenuState::launchTournament(std::int32_t tournamentID)
{
    CRO_ASSERT(tournamentID == 0 || tournamentID == 1 || tournamentID == 2, "");

    if (m_sharedData.tournaments[tournamentID].winner != -2)
    {
        //reset the tournament. Do we want to store the previous
        //winner in a stat somewhere? EG the stat database?
        //m_sharedData.tournaments[tournamentID] = {}; //don't do this, it erases the id
        //m_sharedData.tournaments[tournamentID].id = tournamentID;
        resetTournament(m_sharedData.tournaments[tournamentID]);
        //load the path if we have a custom tourny
        const std::string dataPath = (m_sharedData.tournamentPath + U8PATH_CAST(TournamentDataFile));
        const char* path = tournamentID == TournamentIndex::Custom ?
            dataPath.c_str() : nullptr;
        writeTournamentData(m_sharedData.tournaments[tournamentID], path);
    }


    //if this is a brand new tournament set the initial clubset
    //else check if we need to invalidate it
    if (m_sharedData.tournaments[tournamentID].round == 0
        && getTournamentHoleIndex(m_sharedData.tournaments[tournamentID]) == 0)
    {
        m_sharedData.tournaments[tournamentID].initialClubSet = m_sharedData.preferredClubSet;
    }
    else
    {
        if (m_sharedData.tournaments[tournamentID].initialClubSet != m_sharedData.preferredClubSet)
        {
            m_sharedData.tournaments[tournamentID].initialClubSet = -1;
        }
    }

    m_sharedData.quickplayOpponents = 1; //golf state loads the player info from the active tournament

    m_sharedData.hosting = true;
    m_sharedData.gameMode = GameMode::Tournament; //ensures leaderboards are disabled and we return to correct menu
    m_sharedData.activeTournament = tournamentID;

    const auto& course = m_sharedData.customTournament.getCourse(m_sharedData.tournaments[m_sharedData.activeTournament].round);
    auto c = std::find_if(m_sharedCourseData.courseData.cbegin(), m_sharedCourseData.courseData.cend(),
        [&course](const SharedCourseData::CourseData& cd) 
        {
            return cd.directory == course;
        });
    if (c != m_sharedCourseData.courseData.cend())
    {
        for (auto i = 0u; i < m_sharedData.tournamentPars.size() && i < c->parVals.size(); ++i)
        {
            m_sharedData.tournamentPars[i] = c->parVals[i];
        }

        /*m_sharedData.tournamentPars = tournamentID == TournamentIndex::Custom
            ? m_sharedData.customTournament.getParValues()[m_sharedData.tournaments[m_sharedData.activeTournament].round]
            : TierPars[m_sharedData.activeTournament][m_sharedData.tournaments[m_sharedData.activeTournament].round];*/
    }
    m_sharedData.localConnectionData.playerCount = 1;
    m_sharedData.localConnectionData.playerData[0].isCPU = false;

    //this gets passed to the server instance on creation so we know which
    //save file it should be loading. MUST be reset to LeagueRoundID::Club, below
    m_sharedData.leagueRoundID = std::numeric_limits<std::int32_t>::max() - tournamentID;
    m_sharedData.clubLimit = 0;

    m_sharedData.holeCount = getTournamentHoleCount(m_sharedData.tournaments[tournamentID]);
    
    //start a local server and connect
    if (quickConnect(m_sharedData))
    {
        m_sharedData.mapDirectory = tournamentID == TournamentIndex::Custom
            ? m_sharedData.customTournament.getCourse(m_sharedData.tournaments[tournamentID].round)
             : TournamentCourses[m_sharedData.tournaments[tournamentID].id][m_sharedData.tournaments[tournamentID].round];
        auto res = std::find_if(m_sharedCourseData.courseData.begin(), m_sharedCourseData.courseData.end(),
            [&](const SharedCourseData::CourseData& d)
            {
                return d.directory == m_sharedData.mapDirectory;
            });
        //res should never be out of range because the menu won't load if course data is missing
        m_sharedData.courseIndex = std::distance(m_sharedCourseData.courseData.begin(), res);

        //set the course
        auto data = serialiseString(m_sharedData.mapDirectory);
        m_sharedData.clientConnection.netClient.sendPacket(PacketID::MapInfo, data.data(), data.size(), net::NetFlag::Reliable, ConstVal::NetChannelStrings);

        //now we wait for the server to send us the map name so we know the
        //course has been set. Then the network event handler PacketID::ConnectionAccepted
        //applies the server options
    }
    else
    {
        //error message is set by quickConnect()
        requestStackPush(StateID::Error); //error makes sure to reset any connection
    }

    //MUST restore this
    m_sharedData.leagueRoundID = LeagueRoundID::Club;
}

void MenuState::launchProLeague()
{
    m_sharedData.quickplayOpponents = 0;

    m_sharedData.hosting = true;
    m_sharedData.gameMode = GameMode::FreePlay;
    m_sharedData.competitionLeague = true;
    m_sharedData.localConnectionData.playerCount = 1;
    m_sharedData.localConnectionData.playerData[0].isCPU = false;

    m_sharedData.leagueRoundID = LeagueRoundID::Club;
    m_sharedData.clubLimit = 0;

    //start a local server and connect
    if (quickConnect(m_sharedData))
    {
        //set the course
        m_sharedData.courseIndex = CompetitionLeague::getCourseIndex();
        m_sharedData.mapDirectory = m_sharedCourseData.courseData[m_sharedData.courseIndex].directory;
        m_sharedData.holeCount = 0;

        auto data = serialiseString(m_sharedData.mapDirectory);
        m_sharedData.clientConnection.netClient.sendPacket(PacketID::MapInfo, data.data(), data.size(), net::NetFlag::Reliable, ConstVal::NetChannelStrings);

        //now we wait for the server to send us the map name so we know the
        //know the course has been set. Then the network event handler 
        //sends the game rules and launches the game.
    }
    else
    {
        requestStackPush(StateID::Error); //error makes sure to reset any connection (message set by quickConnect())
    }
}

void MenuState::handleNetEvent(const net::NetEvent& evt)
{
    if (evt.type == net::NetEvent::PacketReceived)
    {
        switch (evt.packet.getID())
        {
        default: break;
        case PacketID::RuleMod:
        {
            const std::uint16_t data = evt.packet.as<std::uint16_t>();
            const auto ruleType = (data & 0xff00) >> 8;
            const auto value = (data & 0x00ff);
#ifdef NEW_LOBBY
            m_sharedData.ruleMods[ruleType] = value;
            m_lobbyDirty = true;
#else
            switch (ruleType)
            {
            default: break;
            case RuleMod::Snek:
                if (value)
                {
                    m_textChat.printToScreen("Host has enabled Snek", CD32::Colours[CD32::BlueLight]);
                }
                else
                {
                    m_textChat.printToScreen("Host has disabled Snek", CD32::Colours[CD32::BlueLight]);
                }
                break;
            case RuleMod::BigBalls:
                if (value)
                {
                    m_textChat.printToScreen("Host has enabled Big Balls", CD32::Colours[CD32::BlueLight]);
                }
                else
                {
                    m_textChat.printToScreen("Host has disabled Big Balls", CD32::Colours[CD32::BlueLight]);
                }
                break;
            case RuleMod::NoAssist:
                if (value)
                {
                    m_textChat.printToScreen("Host has disabled Assists", CD32::Colours[CD32::BlueLight]);
                }
                else
                {
                    m_textChat.printToScreen("Host has allowed Assists", CD32::Colours[CD32::BlueLight]);
                }
                break;
            }
            playMessageSound();
#endif

            WebSock::broadcastPacket(evt.packet.getDataRaw());
        }
            break;
        case PacketID::DisplayList:
        {
            auto list = evt.packet.as<DisplayList>();
            list.count = std::max(0, std::min(list.count, std::int32_t(list.list.size())));
            
            m_displayOrder.clear();
            if (list.count)
            {
                for (auto i = 0; i < list.count; ++i)
                {
                    m_displayOrder.push_back(list.list[i]);
                }
            }
            //refreshes the display, if hosting also updates the teams
            //hmmm this will get called twice consecutively by guests
            //as this will trigger a team index update too
            if (m_sharedData.hosting)
            {
                updateLobbyAvatars();
            }

            WebSock::broadcastPacket(evt.packet.getDataRaw());
#ifdef NEW_LOBBY
            m_lobbyMenu.clientStatusChanged();
#endif
        }
            break;
        case PacketID::TeamData:
        {
            const auto data = evt.packet.as<TeamData>();
            m_sharedData.connectionData[data.client].playerData[data.player].teamIndex = data.index;
            //LogI << "Set team index " << data.index << " for " << data.client << ", " << data.player << std::endl;

            if (!m_sharedData.hosting)
            {
                //this updates the text display - but if we're
                //hosting also re-transmits the indices, so only
                //do this here if we're a guest!!
                updateLobbyAvatars();
            }
            WebSock::broadcastPacket(evt.packet.getDataRaw());
        }
            break;
        case PacketID::CoinScored:
            canScore(evt.packet.as<std::uint32_t>());
            break;
        case PacketID::CoinRemove:
        {
            //assume interp has a buffer of 5 points 1/20 second apart (roughly)
            static constexpr float Timeout = 5.f / 20.f;
            const auto id = evt.packet.as<std::uint32_t>();

            auto ent = m_uiScene.createEntity();
            ent.addComponent<cro::Callback>().active = true;
            ent.getComponent<cro::Callback>().setUserData<float>(Timeout);
            ent.getComponent<cro::Callback>().function =
                [&, id](cro::Entity f, float dt)
                {
                    auto& currTime = f.getComponent<cro::Callback>().getUserData<float>();
                    currTime -= dt;

                    if (currTime < 0)
                    {
                        cro::Command cmd;
                        cmd.targetFlags = CommandID::Menu::Actor;
                        cmd.action = [&, id](cro::Entity e, float)
                            {
                                if (e.getComponent<InterpolationComponent<INTERP_TYPE>>().id == id)
                                {
                                    m_uiScene.destroyEntity(e);
                                }
                            };
                        m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);

                        f.getComponent<cro::Callback>().active = false;
                        m_uiScene.destroyEntity(f);
                    }
                };
        }
            break;
        case PacketID::ActorSpawn:
        {
            spawnActor(evt.packet.as<ActorInfo>());
        }
            break;
        case PacketID::CanUpdate:
        {
            updateActor(evt.packet.as<CanInfo>());
        }
            break;
        case PacketID::Poke:
            m_audioEnts[AudioID::Poke].getComponent<cro::AudioEmitter>().play();
            m_textChat.printToScreen("You were poked!", CD32::Colours[CD32::BlueLight]);
            break;
        case PacketID::ChatMessage:
            if (m_textChat.handlePacket(evt.packet))
            {
                playMessageSound();
            }
            break;
        case PacketID::ClientPlayerCount:
            m_sharedData.clientConnection.netClient.sendPacket(PacketID::ClientPlayerCount, m_sharedData.localConnectionData.playerCount, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
            break;
        case PacketID::PlayerXP:
        {
            const auto value = evt.packet.as<std::uint16_t>();
            std::uint8_t client = value & 0xff;
            std::uint8_t level = value >> 8;

            if (client < ConstVal::MaxClients)
            {
                m_sharedData.connectionData[client].level = level;
            }
            else
            {
                LogW << "Recieved XP value of " << (int)level << " for client " << (int)client << ": client out of range...";
            }
        }
            break;
        case PacketID::NewLobbyReady:
            //we don't actually need this now as we pull the server ID
            //from the lobby and connect directly without joining the lobby
            /*if (m_sharedData.hosting)
            {
                m_matchMaking.joinLobby(evt.packet.as<std::uint64_t>());
                LogI << "New lobby ready, joining lobby" << std::endl;
            }*/
            break;
        case PacketID::PingTime:
        {
            auto data = evt.packet.as<std::uint32_t>();
            auto pingTime = data & 0xffff;
            auto client = (data & 0xffff0000) >> 16;

            m_sharedData.connectionData[client].pingTime = pingTime;
        }
        break;
        case PacketID::StateChange:
            if (evt.packet.as<std::uint8_t>() == sv::StateID::Golf)
            {
#ifndef USE_GNS
                //invalidate the score cache for the new game so the
                //updated results are downloaded once the game ends
                Social::invalidateTopFive(m_sharedData.mapDirectory, m_sharedData.holeCount);
#endif
                m_sharedData.lobbyID = 0;
                m_sharedData.inviteID = 0;

                m_matchMaking.leaveLobby(); //doesn't really leave the game, it quits the lobby
                requestStackClear();
                requestStackPush(StateID::Golf);

                Timeline::setTimelineDesc("");
            }
            break;
        case PacketID::ConnectionAccepted:
            {
                m_lobbyDirty = true;

                //update local player data
                const auto connID = evt.packet.as<std::uint8_t>();
                m_sharedData.clientConnection.connectionID = connID;
                m_sharedData.localConnectionData.connectionID = connID;
                m_sharedData.localConnectionData.peerID = m_sharedData.clientConnection.netClient.getPeer().getID();
                m_sharedData.connectionData[m_sharedData.clientConnection.connectionID] = m_sharedData.localConnectionData;

                for (auto i = 0u; i < m_sharedData.connectionData[connID].playerCount; ++i)
                {
                    m_displayOrder.emplace_back(connID, std::uint8_t(i));
                }

                //send player details to server (name, skin)
                auto buffer = m_sharedData.localConnectionData.serialise();
                m_sharedData.clientConnection.netClient.sendPacket(PacketID::PlayerInfo, buffer.data(), buffer.size(), net::NetFlag::Reliable, ConstVal::NetChannelStrings);

                //and share our XP info
                std::uint16_t xp = (Social::getLevel() << 8) | m_sharedData.clientConnection.connectionID;
                m_sharedData.clientConnection.netClient.sendPacket(PacketID::PlayerXP, xp, net::NetFlag::Reliable, ConstVal::NetChannelReliable);

                if (m_sharedData.gameMode == GameMode::Tutorial)
                {
                    applyTutorialConnection();
                }
                else if (m_sharedData.gameMode == GameMode::Career)
                {
                    applyCareerConnection();
                }
                else if (m_sharedData.gameMode == GameMode::Tournament)
                {
                    applyTournamentConnection();
                }
                else if (m_sharedData.competitionLeague)
                {
                    applyProLeagueConnection();
                }
                else if (m_sharedData.quickplayOpponents != 0)
                {
                    //this will also be true if we're in a tournament,
                    //however the above case should catch that instance
                    //so here we assume the game modeis FreePlay
                    applyQuickPlayConnection();
                }
                else
                {
                    //switch to lobby view
                    cro::Command cmd;
                    cmd.targetFlags = CommandID::Menu::RootNode;
                    cmd.action = [&](cro::Entity e, float)
                    {
                        m_uiScene.getSystem<cro::UISystem>()->setActiveGroup(MenuID::Dummy);
#ifdef NEW_LOBBY
                        m_menuEntities[m_currentMenu].getComponent<cro::Callback>().getUserData<MenuData>().targetMenu = MenuID::LobbyV2;
#else
                        m_menuEntities[m_currentMenu].getComponent<cro::Callback>().getUserData<MenuData>().targetMenu = MenuID::Lobby;
#endif
                        m_menuEntities[m_currentMenu].getComponent<cro::Callback>().active = true;
                    };
                    m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);
                }

                if (m_sharedData.serverInstance.running())
                {
                    //auto ready up if hosting
                    m_sharedData.clientConnection.netClient.sendPacket(
                        PacketID::LobbyReady, std::uint16_t(m_sharedData.clientConnection.connectionID << 8 | std::uint8_t(1)),
                        net::NetFlag::Reliable, ConstVal::NetChannelReliable);
                }

                LOG("Successfully connected to server", cro::Logger::Type::Info);
            }
            break;
        case PacketID::ConnectionRefused:
        {
            std::string err = "Connection refused: ";
            switch (evt.packet.as<std::uint8_t>())
            {
            default:
                err += "Unknown Error";
                break;
            case MessageType::ServerFull:
                err += "Server full";
                break;
            case MessageType::NotInLobby:
                err += "Game in progress";
                break;
            case MessageType::BadData:
                err += "Bad Data Received";
                break;
            case MessageType::VersionMismatch:
#ifdef DEMO
                err += "\nMultiplayer is not available in the Demo";
#else
                err += "Client/Server Mismatch";
#ifdef USE_GNS
                err += "\nEnsure all players are on the\nsame branch in Steam";
#endif
#endif
                break;
            }
            LogE << err << std::endl;
            m_sharedData.errorMessage = err;
            requestStackPush(StateID::Error);

            m_sharedData.clientConnection.netClient.disconnect();
            m_sharedData.clientConnection.connected = false;

            //m_voiceChat.disconnect();
        }
            break;
        case PacketID::LobbyUpdate:
            m_lobbyDirty = true;
            updateLobbyData(evt);
            postMessage<Social::SocialEvent>(Social::MessageID::SocialMessage)->type = Social::SocialEvent::LobbyUpdated;
            break;
        case PacketID::ClientDisconnected:
        {
            auto client = evt.packet.as<std::uint8_t>();
            for (auto i = 0u; i < m_sharedData.connectionData[client].playerCount; ++i)
            {
                //m_textChat.printToScreen(m_sharedData.connectionData[client].playerData[i].name + " has left the game.", CD32::Colours[CD32::BlueLight]);
                m_printQueue.push(std::make_pair(m_sharedData.connectionData[client].playerData[i].name + " has left the game.", CD32::Colours[CD32::BlueLight]));
            }
            
            m_displayOrder.erase(std::remove_if(m_displayOrder.begin(), m_displayOrder.end(), 
                [client](const Team::Player& tp) {return tp.client == client; }), m_displayOrder.end());

            m_sharedData.connectionData[client].playerCount = 0;
            m_readyState[client] = false;
            if (m_sharedData.hosting)
            {
                //this calls updateLobbyAvatars() and forwards team assignments to guests
                refreshDisplayMembers();
            }
            //updateLobbyAvatars();


            postMessage<SystemEvent>(cl::MessageID::SystemMessage)->type = SystemEvent::LobbyExit;
            postMessage<Social::SocialEvent>(Social::MessageID::SocialMessage)->type = Social::SocialEvent::LobbyUpdated;

            WebSock::broadcastPacket(evt.packet.getDataRaw());
#ifdef NEW_LOBBY
            m_lobbyMenu.clientStatusChanged();
#endif
        }
            break;
        case PacketID::LobbyReady:
        {
            std::uint16_t data = evt.packet.as<std::uint16_t>();
            auto idx = std::clamp(((data & 0xff00) >> 8), 0, static_cast<std::int32_t>(m_readyState.size() - 1));
            m_readyState[idx] = (data & 0x00ff) ? true : false;
        }
            break;
        case PacketID::MapInfo:
        {
            //check we have the local data (or at least something with the same name)
            const auto course = deserialiseString(evt.packet);

            //jump straight into the tutorial
            //if that's what's set
            if (course == "tutorial")
            {
                //moved to PacketID::ConnectionAcccepted - must happen after sending player info
                //m_sharedData.clientConnection.netClient.sendPacket(PacketID::RequestGameStart, std::uint8_t(0), cro::NetFlag::Reliable, ConstVal::NetChannelReliable);
            }
            else if (m_sharedData.quickplayOpponents != 0)
            {
                //see above (this clause just consumes the case so below doesn't happen)
            }
            else
            {
                const auto setUnavailable = [&]()
                {
                    m_sharedData.mapDirectory = "";

                    //print to UI course is missing
#ifdef NEW_LOBBY
                    if (MissingCourses.count(course) != 0)
                    {
                        m_lobbyMenu.m_courseDetails.title = MissingCourses.at(course);
                    }
                    else
                    {
                        m_lobbyMenu.m_courseDetails.title = course;
                    }
                    m_lobbyMenu.m_courseDetails.desc = "Course Data Not Installed";
                    m_lobbyMenu.m_courseDetails.holeCount = " ";
                    m_lobbyDirty = true;
#endif
                    //TODO these are for the old lobby and can eventually be removed
                    cro::Command cmd;
                    cmd.targetFlags = CommandID::Menu::CourseTitle;
                    cmd.action = [course](cro::Entity e, float)
                    {
                        if (MissingCourses.count(course) != 0)
                        {
                            e.getComponent<cro::Text>().setString(MissingCourses.at(course));
                        }
                        else
                        {
                            e.getComponent<cro::Text>().setString(course);
                        }
                        centreText(e);
                    };
                    m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);

                    cmd.targetFlags = CommandID::Menu::CourseDesc;
                    cmd.action = [](cro::Entity e, float)
                    {
                        e.getComponent<cro::Text>().setFillColour(TextHighlightColour);
                        e.getComponent<cro::Text>().setString("Course Data Not Installed");
                        centreText(e);
                    };
                    m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);

                    cmd.targetFlags = CommandID::Menu::CourseHoles;
                    cmd.action = [](cro::Entity e, float)
                    {
                        e.getComponent<cro::Text>().setString(" ");
                    };
                    m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);

                    if (m_lobbyWindowEntities[LobbyEntityID::CourseTicker].isValid())
                    {
                        m_lobbyWindowEntities[LobbyEntityID::CourseTicker].getComponent<cro::Text>().setString(" ");
                    }

#ifdef USE_GNS
                    //hide the completion count
                    m_lobbyWindowEntities[LobbyEntityID::MonthlyCourse].getComponent<cro::Transform>().setScale(glm::vec2(0.f));
#endif

                    //un-ready the client to prevent the host launching
                    //if we don't have this course
                    if (!m_sharedData.hosting) //this should be implicit, but hey
                    {
                        m_serverMapAvailable = false;

                        //m_readyState is updated when we get this back from the server
                        std::uint8_t ready = 0;
                        m_sharedData.clientConnection.netClient.sendPacket(PacketID::LobbyReady,
                            std::uint16_t(m_sharedData.clientConnection.connectionID << 8 | ready),
                            net::NetFlag::Reliable, ConstVal::NetChannelReliable);
                    }
                };

                //assume the map is  available until told otherwise
                m_serverMapAvailable = true;

                if (auto data = std::find_if(m_sharedCourseData.courseData.cbegin(), m_sharedCourseData.courseData.cend(),
                    [&course](const SharedCourseData::CourseData& cd)
                    {
                        return cd.directory == course;
                    }); data != m_sharedCourseData.courseData.cend())
                {
                    if (!data->isUser
                        || (data->isUser && m_sharedData.hosting))
                    {
                        m_sharedData.mapDirectory = course;
                        m_sharedData.courseIndex = std::distance(m_sharedCourseData.courseData.cbegin(), data);
                        updateCompletionString();

                        //update UI
#ifdef NEW_LOBBY
                        m_lobbyMenu.m_courseDetails.title = data->title;
                        m_lobbyMenu.m_courseDetails.desc = data->description;
                        m_lobbyMenu.m_courseDetails.courseNumber = data->courseNumber;
                        m_lobbyMenu.m_courseDetails.holeCount = data->holeCount[m_sharedData.holeCount];
                        m_lobbyDirty = true;
#endif
                        //TODO these are for the old lobby and can be disabled in the future
#ifndef NEW_LOBBY
                        cro::Command cmd;
                        cmd.targetFlags = CommandID::Menu::CourseTitle;
                        cmd.action = [data](cro::Entity e, float)
                        {
                            e.getComponent<cro::Text>().setString(data->title);
                            centreText(e);
                        };
                        m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);

                        cmd.targetFlags = CommandID::Menu::CourseDesc;
                        cmd.action = [data](cro::Entity e, float)
                        {
                            e.getComponent<cro::Text>().setString(data->description);
                            e.getComponent<cro::Text>().setFillColour(TextNormalColour);
                            if (const auto p = data->description.find("(DLC)"); p != cro::String::InvalidPos)
                            {
                                e.getComponent<cro::Text>().setFillColour(TextGoldColour, p);
                            }
                            centreText(e);
                        };
                        m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);

                        cmd.targetFlags = CommandID::Menu::CourseHoles;
                        cmd.action = [&, data](cro::Entity e, float)
                        {
                            e.getComponent<cro::Text>().setString(data->holeCount[m_sharedData.holeCount]);
                            centreText(e);
                        };
                        m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);
#endif
                        if (m_sharedData.hosting)
                        {
                            m_matchMaking.setGameTitle(data->title);
                        }

                        /*if (m_sharedData.courseIndex == courseOfTheMonth())
                        {
                            m_lobbyWindowEntities[LobbyEntityID::MonthlyCourse].getComponent<cro::Transform>().setScale({ 1.f, 1.f });
                        }
                        else
                        {
                            m_lobbyWindowEntities[LobbyEntityID::MonthlyCourse].getComponent<cro::Transform>().setScale({ 0.f, 0.f });
                        }*/
                    }
                    else
                    {
                        setUnavailable();
                    }
                }
                else
                {
                    setUnavailable();
                }
                updateCourseRuleString(true);

                const auto delayRefresh = [&]()
                {
                    auto e = m_uiScene.createEntity();
                    e.addComponent<cro::Callback>().active = true;
                    e.getComponent<cro::Callback>().setUserData<float>(0.5f);
                    e.getComponent<cro::Callback>().function =
                        [&](cro::Entity f, float dt) 
                    {
                        auto& t = f.getComponent<cro::Callback>().getUserData<float>();
                        t -= dt;
                        if (t < 0)
                        {
                            m_uiScene.getActiveCamera().getComponent<cro::Camera>().active = true;
                            f.getComponent<cro::Callback>().active = false;
                            m_uiScene.destroyEntity(f);
                        }
                    };
                };

#ifndef NEW_LOBBY
                if (m_sharedCourseData.videoPaths.count(course) != 0
                    && m_sharedCourseData.videoPlayer.loadFromFile(m_sharedCourseData.videoPaths.at(course)))
                {
                    m_sharedCourseData.videoPlayer.setLooped(true);
                    m_sharedCourseData.videoPlayer.play();
                    m_sharedCourseData.videoPlayer.update(1.f/30.f);

                    m_lobbyWindowEntities[LobbyEntityID::HoleThumb].getComponent<cro::Sprite>().setTexture(m_sharedCourseData.videoPlayer.getTexture());
                    auto scale = CourseThumbnailSize / glm::vec2(m_sharedCourseData.videoPlayer.getTexture().getSize());
                    m_lobbyWindowEntities[LobbyEntityID::HoleThumb].getComponent<cro::Transform>().setScale(scale);

                    m_uiScene.getActiveCamera().getComponent<cro::Camera>().active = true;
                    delayRefresh();
                }
                else if (m_sharedCourseData.courseThumbs.count(course) != 0)
                {
                    m_lobbyWindowEntities[LobbyEntityID::HoleThumb].getComponent<cro::Sprite>().setTexture(*m_sharedCourseData.courseThumbs.at(course));
                    auto scale = CourseThumbnailSize / glm::vec2(m_sharedCourseData.courseThumbs.at(course)->getSize());
                    m_lobbyWindowEntities[LobbyEntityID::HoleThumb].getComponent<cro::Transform>().setScale(scale);
                    
                    m_uiScene.getActiveCamera().getComponent<cro::Camera>().active = true;
                    delayRefresh();
                }
                else
                {
                    m_lobbyWindowEntities[LobbyEntityID::HoleThumb].getComponent<cro::Transform>().setScale({0.f, 0.f});
                }
#endif
            }
        }
            break;
        case PacketID::ScoreType:
            m_lobbyDirty = true;
            m_sharedData.scoreType = evt.packet.as<std::uint8_t>() % ScoreType::Count;
            {
                cro::Command cmd;
                cmd.targetFlags = CommandID::Menu::ScoreType;
                cmd.action = [&](cro::Entity e, float)
                {
                    e.getComponent<cro::Text>().setString(ScoreTypes[m_sharedData.scoreType]);
                    centreText(e);
                };
                m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);

                cmd.targetFlags = CommandID::Menu::ScoreDesc;
                cmd.action = [&](cro::Entity e, float)
                {
                    e.getComponent<cro::Text>().setString(RuleDescriptions[m_sharedData.scoreType]);
                };
                m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);

                if (m_connectedPlayerCount < ScoreType::MinPlayerCount[m_sharedData.scoreType]
                    || m_connectedPlayerCount > ScoreType::MaxPlayerCount[m_sharedData.scoreType])
                {
                    m_lobbyWindowEntities[LobbyEntityID::MinPlayerCount].getComponent<cro::Transform>().setScale(glm::vec2(1.f));
                    if (m_connectedPlayerCount < ScoreType::MinPlayerCount[m_sharedData.scoreType])
                    {
                        m_lobbyWindowEntities[LobbyEntityID::MinPlayerCount].getComponent<cro::Text>().setString(MinPlayerWarning);
                    }
                    else
                    {
                        m_lobbyWindowEntities[LobbyEntityID::MinPlayerCount].getComponent<cro::Text>().setString(MaxPlayerWarning);
                    }
                }
                else if (m_sharedData.teamMode && !ScoreType::CanTeamPlay[m_sharedData.scoreType])
                {
                    m_lobbyWindowEntities[LobbyEntityID::MinPlayerCount].getComponent<cro::Transform>().setScale(glm::vec2(1.f));
                    m_lobbyWindowEntities[LobbyEntityID::MinPlayerCount].getComponent<cro::Text>().setString(NoTeamplayWarning);
                }
                else
                {
                    m_lobbyWindowEntities[LobbyEntityID::MinPlayerCount].getComponent<cro::Transform>().setScale(glm::vec2(0.f));
                }
                m_uiScene.getActiveCamera().getComponent<cro::Camera>().active = true;

                updateCourseRuleString(false);

                auto strClientCount = std::to_string(m_connectedClientCount);
                auto strGameType = std::to_string(ConstVal::MaxClients) + " - " + ScoreTypes[m_sharedData.scoreType];

                switch (m_sharedData.quickplayOpponents)
                {
                default: break;
                case 3:
                    Social::setStatus(Social::InfoID::Menu, { "Launching a Quick Play Round" });
                    break;
                case 0:
                    Social::setStatus(Social::InfoID::Lobby, { "Golf", strClientCount.c_str(), strGameType.c_str() });
                    Social::setGroup(m_sharedData.clientConnection.hostID, m_connectedPlayerCount);
                    break;
                }
                //hide the ticker if not stroke play
                if (m_lobbyWindowEntities[LobbyEntityID::CourseTicker].isValid())
                {
                    const float scale = m_sharedData.scoreType == ScoreType::Stroke ? 1.f : 0.f;
                    m_lobbyWindowEntities[LobbyEntityID::CourseTicker].getComponent<cro::Transform>().setScale(glm::vec2(scale));
                }
            }
            break;
        case PacketID::NightTime:
            m_lobbyDirty = true;
            m_sharedData.nightTime = evt.packet.as<std::uint8_t>();
            break;
        case PacketID::WeatherType:
            m_lobbyDirty = true;
            m_sharedData.weatherType = std::clamp(evt.packet.as<std::uint8_t>(), std::uint8_t(0), std::uint8_t(WeatherType::Count - 1));
            break;
        case PacketID::RandomWind:
            m_lobbyDirty = true;
            m_sharedData.randomWind = evt.packet.as<std::uint8_t>() % 2;
            break;
        case PacketID::MaxWind:
            m_lobbyDirty = true;
            m_sharedData.windStrength = (evt.packet.as<std::uint8_t>() - 1) % 3;
            break;
        case PacketID::FastCPU:
            m_lobbyDirty = true;
            m_sharedData.fastCPU = evt.packet.as<std::uint8_t>() != 0;
            break;
        case PacketID::GimmeRadius:
        {
            m_lobbyDirty = true;
            m_sharedData.gimmeRadius = evt.packet.as<std::uint8_t>();

#ifndef NEW_LOBBY
            cro::Command cmd;
            cmd.targetFlags = CommandID::Menu::GimmeDesc;
            cmd.action = [&](cro::Entity e, float)
            {
                e.getComponent<cro::Text>().setString(GimmeString[m_sharedData.gimmeRadius]);
                centreText(e);
            };
            m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);
#endif
            updateCourseRuleString(false);
        }
            break;
        case PacketID::HoleCount:
        {
            m_lobbyDirty = true;
            m_sharedData.holeCount = evt.packet.as<std::uint8_t>();
            updateCompletionString();
#ifndef NEW_LOBBY
            cro::Command cmd;
            cmd.targetFlags = CommandID::Menu::CourseHoles;
            if (auto data = std::find_if(m_sharedCourseData.courseData.cbegin(), m_sharedCourseData.courseData.cend(),
                [&](const SharedCourseData::CourseData& cd)
                {
                    return cd.directory == m_sharedData.mapDirectory;
                }); data != m_sharedCourseData.courseData.cend())
            {
                cmd.action = [&, data](cro::Entity e, float)
                {
                    e.getComponent<cro::Text>().setString(data->holeCount[m_sharedData.holeCount]);
                    centreText(e);
                };
            }
            else
            {
                cmd.action = [](cro::Entity e, float)
                {
                    e.getComponent<cro::Text>().setString(" ");
                    centreText(e);
                };
            }
            m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);
#else
            if (auto data = std::find_if(m_sharedCourseData.courseData.cbegin(), m_sharedCourseData.courseData.cend(),
                [this](const SharedCourseData::CourseData& cd)
                {
                    return cd.directory == m_sharedData.mapDirectory;
                }); data != m_sharedCourseData.courseData.cend())
            {
                m_lobbyMenu.m_courseDetails.holeCount = data->holeCount[m_sharedData.holeCount];
            }
#endif
            updateCourseRuleString(true);
        }
            break;
        case PacketID::ReverseCourse:
            m_lobbyDirty = true;
            m_sharedData.reverseCourse = evt.packet.as<std::uint8_t>();
            break;
        case PacketID::ClubLimit:
            m_lobbyDirty = true;
            m_sharedData.clubLimit = evt.packet.as<std::uint8_t>();

            //reply with our level so server knows which limit to set
            {
                std::uint16_t data = (m_sharedData.clientConnection.connectionID << 8) | std::uint8_t(Social::getClubLevel());//std::uint8_t(m_sharedData.preferredClubSet);
                m_sharedData.clientConnection.netClient.sendPacket(PacketID::ClubLevel, data, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
            }

            if (!m_sharedData.clubLimit)
            {
                m_sharedData.clubSet = m_sharedData.preferredClubSet;
            }
            break;
        case PacketID::MaxClubs:
        {
            m_lobbyDirty = true;
            std::uint8_t clubSet = evt.packet.as<std::uint8_t>();
            if (clubSet < m_sharedData.preferredClubSet)
            {
                m_sharedData.clubSet = clubSet;
                Club::setClubLevel(clubSet);
            }
            else
            {
                m_sharedData.clubSet = m_sharedData.preferredClubSet;
            }
        }
            break;
        case PacketID::GroupMode:
        {
            const auto old = m_sharedData.groupMode;
            m_sharedData.groupMode = std::min(std::int32_t(ClientGrouping::Four), evt.packet.as<std::int32_t>());

            if (old != m_sharedData.groupMode)
            {
                switch (m_sharedData.groupMode)
                {
                default: break;
                case ClientGrouping::One:
                    m_textChat.printToScreen("Host set group mode to One", CD32::Colours[CD32::BlueLight]);
                    break;
                case ClientGrouping::Two:
                    m_textChat.printToScreen("Host set group mode to Two", CD32::Colours[CD32::BlueLight]);
                    break;
                case ClientGrouping::Three:
                    m_textChat.printToScreen("Host set group mode to Three", CD32::Colours[CD32::BlueLight]);
                    break;
                case ClientGrouping::Four:
                    m_textChat.printToScreen("Host set group mode to Four", CD32::Colours[CD32::BlueLight]);
                    break;
                case ClientGrouping::Even:
                    m_textChat.printToScreen("Host set group mode to Even", CD32::Colours[CD32::BlueLight]);
                    break;
                case ClientGrouping::None:
                    m_textChat.printToScreen("Host set group mode to None", CD32::Colours[CD32::BlueLight]);
                    break;
                }
                playMessageSound();
            }
        }
            break;
        case PacketID::TeamMode:
            m_sharedData.teamMode = evt.packet.as<std::int32_t>();
            if (m_sharedData.teamMode && !ScoreType::CanTeamPlay[m_sharedData.scoreType])
            {
                m_lobbyWindowEntities[LobbyEntityID::MinPlayerCount].getComponent<cro::Transform>().setScale(glm::vec2(1.f));
                m_lobbyWindowEntities[LobbyEntityID::MinPlayerCount].getComponent<cro::Text>().setString(NoTeamplayWarning);
            }
            else if (m_connectedPlayerCount < ScoreType::MinPlayerCount[m_sharedData.scoreType]
                || m_connectedPlayerCount > ScoreType::MaxPlayerCount[m_sharedData.scoreType])
            {
                m_lobbyWindowEntities[LobbyEntityID::MinPlayerCount].getComponent<cro::Transform>().setScale(glm::vec2(1.f));
                if (m_connectedPlayerCount < ScoreType::MinPlayerCount[m_sharedData.scoreType])
                {
                    m_lobbyWindowEntities[LobbyEntityID::MinPlayerCount].getComponent<cro::Text>().setString(MinPlayerWarning);
                }
                else
                {
                    m_lobbyWindowEntities[LobbyEntityID::MinPlayerCount].getComponent<cro::Text>().setString(MaxPlayerWarning);
                }
            }
            else
            {
                m_lobbyWindowEntities[LobbyEntityID::MinPlayerCount].getComponent<cro::Transform>().setScale(glm::vec2(0.f));
            }
            updateLobbyAvatars(); //updates the team mode display
            WebSock::broadcastPacket(evt.packet.getDataRaw());
            break;
        case PacketID::ServerError:
            switch (evt.packet.as<std::uint8_t>())
            {
            default:
                m_sharedData.errorMessage = "Server Error (Unknown)";
                break;
            case MessageType::Kicked:
                m_sharedData.errorMessage = "You Were Kicked By The Host.";
                break;
            case MessageType::MapNotFound:
                m_sharedData.errorMessage = "Server Failed To Load Map";
                break;
            }
            requestStackPush(StateID::Error);
            break;
        case PacketID::ClientVersion:
            //server is requesting our client version, and stating current game mode
            if (evt.packet.as<std::uint16_t>() == static_cast<std::uint16_t>(Server::GameMode::Golf))
            {
                //reply if we're the right mode
                m_sharedData.clientConnection.netClient.sendPacket(PacketID::ClientVersion, CURRENT_VER, net::NetFlag::Reliable);
            }
            else
            {
                //else bail
                m_sharedData.errorMessage = "This is not a Golf lobby";
                requestStackPush(StateID::Error);
            }
            break;
        }
    }
    else if (evt.type == net::NetEvent::ClientDisconnect)
    {
        m_sharedData.errorMessage = "Lost Connection To Host";
        m_sharedData.lobbyID = 0;
        m_sharedData.inviteID = 0;

        m_matchMaking.leaveLobby();
        requestStackPush(StateID::Error);
    }
}

void MenuState::finaliseGameCreate(const MatchMaking::Message& msgData)
{
#ifdef USE_GNS
    //this also fills in out peer host ID else it remains at 0
    m_sharedData.clientConnection.connected = m_sharedData.serverInstance.addLocalConnection(m_sharedData.clientConnection.netClient);
    m_sharedData.clientConnection.hostID = m_sharedData.clientConnection.netClient.getPeer().getID();
#ifdef CRO_DEBUG_
    cro::App::getWindow().setTitle(std::to_string(msgData.hostID));
#endif
#else
    //m_sharedData.clientConnection.connected = m_sharedData.serverInstance.addLocalConnection(m_sharedData.clientConnection.netClient);
    m_sharedData.clientConnection.connected = m_sharedData.clientConnection.netClient.connect("255.255.255.255", ConstVal::GamePort);
    if (!m_sharedData.clientConnection.connected)
    {
        m_sharedData.clientConnection.connected = m_sharedData.clientConnection.netClient.connect("127.0.0.1", ConstVal::GamePort);
    }
#endif
    if (!m_sharedData.clientConnection.connected)
    {
        //m_voiceChat.disconnect();

        m_sharedData.serverInstance.stop();
        m_sharedData.errorMessage = "Failed to connect to local server.\nPlease make sure port "
            + std::to_string(ConstVal::GamePort)
            + " is allowed through\nany firewalls or NAT";
        requestStackPush(StateID::Error);

        m_sharedData.clientConnection.hostID = 0;
        m_sharedData.lobbyID = 0;
    }
    else
    {
        m_sharedData.lobbyID = msgData.hostID;

        //make sure the server knows we're the host
        m_sharedData.clientConnection.hostID = m_sharedData.clientConnection.netClient.getPeer().getID();
        m_sharedData.serverInstance.setHostID(m_sharedData.clientConnection.hostID);
        m_sharedData.serverInstance.setLeagueID(m_sharedData.leagueRoundID);

        cro::Command cmd;
        cmd.targetFlags = CommandID::Menu::ReadyButton;
        cmd.action = [&](cro::Entity e, float)
        {
            e.getComponent<cro::Sprite>() = m_sprites[SpriteID::StartGame];
            e.getComponent<cro::UIInput>().area = m_sprites[SpriteID::StartGame].getTextureBounds();
        };
        m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);

        cmd.targetFlags = CommandID::Menu::ServerInfo;
        cmd.action = [&](cro::Entity e, float)
        {
            e.getComponent<cro::Text>().setString(
                "Hosting on: " + m_sharedData.clientConnection.netClient.getPeer().getAddress() + ":"
                + std::to_string(ConstVal::GamePort));
        };
        m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);

        //enable the course selection in the lobby
        addCourseSelectButtons();
        refreshLobbyButtons();

        //send a UI refresh to correctly place buttons
        glm::vec2 size(GolfGame::getActiveTarget()->getSize());
        cmd.targetFlags = CommandID::Menu::UIElement;
        cmd.action =
            [&, size](cro::Entity e, float)
        {
            const auto& element = e.getComponent<UIElement>();
            auto pos = element.absolutePosition;
            pos += element.relativePosition * size / m_viewScale;

            pos.x = std::floor(pos.x);
            pos.y = std::floor(pos.y);

            e.getComponent<cro::Transform>().setPosition(glm::vec3(pos, element.depth));
        };
        m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);


        //send the initially selected map/course
        m_sharedData.mapDirectory = m_sharedCourseData.courseData[m_sharedData.courseIndex].directory;
        auto data = serialiseString(m_sharedData.mapDirectory);
        m_sharedData.clientConnection.netClient.sendPacket(PacketID::MapInfo, data.data(), data.size(), net::NetFlag::Reliable, ConstVal::NetChannelStrings);

        //and game rules
        m_sharedData.clientConnection.netClient.sendPacket(PacketID::ScoreType, m_sharedData.scoreType, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
        m_sharedData.clientConnection.netClient.sendPacket(PacketID::NightTime, m_sharedData.nightTime, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
        m_sharedData.clientConnection.netClient.sendPacket(PacketID::WeatherType, m_sharedData.weatherType, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
        //hmmm there must be a reason I omitted this in the first place but it escapes me now
        //m_sharedData.clientConnection.netClient.sendPacket(PacketID::FastCPU, m_sharedData.fastCPU ? std::uint8_t(0) : std::uint8_t(1), net::NetFlag::Reliable, ConstVal::NetChannelReliable);
        m_sharedData.clientConnection.netClient.sendPacket(PacketID::GimmeRadius, m_sharedData.gimmeRadius, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
        m_sharedData.clientConnection.netClient.sendPacket(PacketID::HoleCount, m_sharedData.holeCount, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
        m_sharedData.clientConnection.netClient.sendPacket(PacketID::ReverseCourse, m_sharedData.reverseCourse, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
        m_sharedData.clientConnection.netClient.sendPacket(PacketID::ClubLimit, m_sharedData.clubLimit, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
        m_sharedData.clientConnection.netClient.sendPacket(PacketID::GroupMode, m_sharedData.groupMode, net::NetFlag::Reliable, ConstVal::NetChannelReliable);

        if (m_sharedData.leagueRoundID == LeagueRoundID::Club)
        {
            Timeline::setGameMode(Timeline::GameMode::Lobby);
            Timeline::setTimelineDesc("Hosting Game");

            if (m_sharedData.quickplayOpponents == 0)
            {
                m_sharedData.clientConnection.netClient.sendPacket(PacketID::RandomWind, m_sharedData.randomWind, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
                m_sharedData.clientConnection.netClient.sendPacket(PacketID::MaxWind, std::uint8_t(m_sharedData.windStrength + 1), net::NetFlag::Reliable, ConstVal::NetChannelReliable);
            }
        }
    }
}

void MenuState::finaliseGameJoin(std::uint64_t hostID)
{
#ifdef USE_GNS
    m_sharedData.clientConnection.connected = m_sharedData.clientConnection.netClient.connect(CSteamID(uint64(hostID)), ConstVal::GamePort);
    m_sharedData.clientConnection.hostID = hostID;
#else
    m_sharedData.clientConnection.connected = m_sharedData.clientConnection.netClient.connect(m_sharedData.targetIP.toAnsiString(), ConstVal::GamePort);
#endif
    if (!m_sharedData.clientConnection.connected)
    {
        m_sharedData.clientConnection.hostID = 0;
        m_sharedData.lobbyID = 0;
        m_sharedData.inviteID = 0;
        m_sharedData.errorMessage = "Could not connect to server";
        requestStackPush(StateID::Error);
        m_matchMaking.leaveLobby();
        return;
    }

    cro::Command cmd;
    cmd.targetFlags = CommandID::Menu::ReadyButton;
    cmd.action = [&](cro::Entity e, float)
    {
        e.getComponent<cro::Sprite>() = m_sprites[SpriteID::ReadyUp];
        e.getComponent<cro::UIInput>().area = m_sprites[SpriteID::ReadyUp].getTextureBounds();
    };
    m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);

    cmd.targetFlags = CommandID::Menu::ServerInfo;
    cmd.action = [&](cro::Entity e, float)
    {
        e.getComponent<cro::Text>().setString("Connected to: " + m_sharedData.targetIP + ":" + std::to_string(ConstVal::GamePort));
    };
    m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);

    //disable the course selection in the lobby
    cmd.targetFlags = CommandID::Menu::CourseSelect;
    cmd.action = [&](cro::Entity e, float)
    {
        m_uiScene.destroyEntity(e);
    };
    m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);

    refreshLobbyButtons(); //makes sure buttons point to correct target when navigating

    Timeline::setGameMode(Timeline::GameMode::Lobby);
    Timeline::setTimelineDesc("Joined Game");
}

void MenuState::beginTextEdit(cro::Entity stringEnt, cro::String* dst, std::size_t maxChars)
{
    *dst = dst->substr(0, maxChars);

    stringEnt.getComponent<cro::Text>().setFillColour(TextEditColour);
    m_textEdit.string = dst;
    m_textEdit.entity = stringEnt;
    m_textEdit.maxLen = maxChars;

    //block input to menu
    m_prevMenu = m_currentMenu;
    m_currentMenu = MenuID::Dummy;
    m_uiScene.getSystem<cro::UISystem>()->setActiveGroup(m_currentMenu);

    SDL_StartTextInput(cro::App::getWindow());
}

void MenuState::handleTextEdit(const cro::Event& evt)
{
    if (!m_textEdit.string)
    {
        return;
    }

    if (evt.type == SDL_EVENT_KEY_DOWN)
    {
        switch (evt.key.key)
        {
        default: break;
        case SDLK_BACKSPACE:
            if (!m_textEdit.string->empty())
            {
                m_textEdit.string->erase(m_textEdit.string->size() - 1);
            }
            break;
        //case SDLK_RETURN:
        //case SDLK_RETURN2:
            //applyTextEdit();
            //return;
        }
        
    }
    else if (evt.type == SDL_EVENT_TEXT_INPUT)
    {
        if (m_textEdit.string->size() < ConstVal::MaxStringChars
            && m_textEdit.string->size() < m_textEdit.maxLen)
        {
            auto codePoints = cro::Util::String::getCodepoints(evt.text.text);
            *m_textEdit.string += cro::String::fromUtf32(codePoints.begin(), codePoints.end());
        }
    }

    //update string origin
    //if (!m_textEdit.string->empty())
    //{
    //    //auto bounds = cro::Text::getLocalBounds(m_textEdit.entity);
    //    //m_textEdit.entity.getComponent<cro::Transform>().setOrigin({ bounds.width / 2.f, -bounds.height / 2.f });
    //    //TODO make this scroll when we hit the edge of the input
    //}
}

bool MenuState::applyTextEdit()
{
    if (m_textEdit.string && m_textEdit.entity.isValid())
    {
        if (m_textEdit.string->empty())
        {
            *m_textEdit.string = "INVALID";
        }

        m_textEdit.entity.getComponent<cro::Text>().setFillColour(TextNormalColour);
        m_textEdit.entity.getComponent<cro::Text>().setString(*m_textEdit.string);
        m_textEdit.entity.getComponent<cro::Callback>().active = false;

        //send this as a command to delay it by a frame - doesn't matter who receives it :)
        cro::Command cmd;
        cmd.targetFlags = CommandID::Menu::RootNode;
        cmd.action = [&](cro::Entity, float)
        {
            //commandception
            cro::Command cmd2;
            cmd2.targetFlags = CommandID::Menu::RootNode;
            cmd2.action = [&](cro::Entity, float)
            {
                m_currentMenu = m_prevMenu;
                m_uiScene.getSystem<cro::UISystem>()->setActiveGroup(m_currentMenu);
            };
            m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd2);
        };
        m_uiScene.getSystem<cro::CommandSystem>()->sendCommand(cmd);
        //SDL_StopTextInput();
        m_textEdit = {};
        return true;
    }
    m_textEdit = {};
    return false;
}

void MenuState::createDebugWindows()
{
    //registerWindow([&]() 
    //    {
    //        if (ImGui::Begin("Tournament"))
    //        {
    //            const auto& n = m_sharedData.leagueNames;
    //            const char PlayerName[] = "Player";
    //            const char EmptyName[] = "Empty";
    //            const auto getName = [&](std::int32_t idx)
    //                {
    //                    if (idx > -1)
    //                    {
    //                        return n[idx].toUtf8();
    //                    }
    //                    return idx == -1 ?
    //                        std::basic_string<std::uint8_t>(std::begin(PlayerName), std::end(PlayerName)) 
    //                        : std::basic_string<std::uint8_t>(std::begin(EmptyName), std::end(EmptyName));
    //                };

    //            const std::array<std::string, 2u> TabNames = { std::string("Dagle-Bunnage Cup"), "Sammonfield Championship" };
    //            std::int32_t a = 0;

    //            ImGui::BeginTabBar("##0002");
    //            for (auto& t : m_sharedData.tournaments)
    //            {
    //                if (ImGui::BeginTabItem(TabNames[a].c_str()))
    //                {
    //                    const ImVec2 ChildSize(160.f, 300.f);
    //                    ImGui::Text("Current Round: %d", t.round);
    //                    ImGui::Text("Mulligans: %d", t.mulliganCount);
    //                    ImGui::Separator();
    //                    ImGui::BeginChild("##0", ChildSize);
    //                    ImGui::Text("Course: %s", TournamentCourses[t.id][0].c_str());
    //                    for (auto i = 0; i < 8; ++i)
    //                    {
    //                        ImGui::Text("%d %s", t.tier0[i], getName(t.tier0[i]).c_str());
    //                    }
    //                    ImGui::Separator();
    //                    for (auto i = 8; i < 16; ++i)
    //                    {
    //                        ImGui::Text("%d %s", t.tier0[i], getName(t.tier0[i]).c_str());
    //                    }
    //                    ImGui::EndChild();
    //                    ImGui::SameLine();

    //                    ImGui::BeginChild("##1", ChildSize);
    //                    ImGui::Text("Course: %s", TournamentCourses[t.id][1].c_str());
    //                    for (auto i = 0; i < 4; ++i)
    //                    {
    //                        ImGui::Text("%d %s", t.tier1[i], getName(t.tier1[i]).c_str());
    //                    }
    //                    ImGui::Separator();
    //                    for (auto i = 4; i < 8; ++i)
    //                    {
    //                        ImGui::Text("%d %s", t.tier1[i], getName(t.tier1[i]).c_str());
    //                    }
    //                    ImGui::EndChild();
    //                    ImGui::SameLine();

    //                    ImGui::BeginChild("##2", ChildSize);
    //                    ImGui::Text("Course: %s", TournamentCourses[t.id][2].c_str());
    //                    for (auto i = 0; i < 2; ++i)
    //                    {
    //                        ImGui::Text("%d %s", t.tier2[i], getName(t.tier2[i]).c_str());
    //                    }
    //                    ImGui::Separator();
    //                    for (auto i = 2; i < 4; ++i)
    //                    {
    //                        ImGui::Text("%d %s", t.tier2[i], getName(t.tier2[i]).c_str());
    //                    }
    //                    ImGui::EndChild();
    //                    ImGui::SameLine();

    //                    ImGui::BeginChild("##3", ChildSize);
    //                    ImGui::Text("Course: %s", TournamentCourses[t.id][3].c_str());
    //                    ImGui::Text("%d %s", t.tier3[0], getName(t.tier3[0]).c_str());
    //                    ImGui::Text("%d %s", t.tier3[1], getName(t.tier3[1]).c_str());
    //                    ImGui::EndChild();

    //                    ImGui::Text("Winner: %d %s", t.winner, getName(t.winner).c_str());
    //                    
    //                    if (ImGui::Button("Launch"))
    //                    {
    //                        readTournamentData(t);
    //                        launchTournament(a);
    //                    }
    //                    
    //                    ImGui::SameLine();
    //                    if (ImGui::ArrowButton("Reset", ImGuiDir_Up))
    //                    {
    //                        t = {};
    //                        t.id = a;
    //                        resetTournament(t);
    //                        writeTournamentData(t);
    //                    }
    //                    
    //                    ImGui::EndTabItem();
    //                }
    //                a++;
    //            }
    //            ImGui::EndTabBar();
    //        }
    //        ImGui::End();
    //    
    //    });

//registerWindow([this]()
//    {
//        ImGui::Begin("Player Textures");
//
//        for (auto i = 0u; i < 8u; ++i)
//        {
//            //ImGui::Image(m_sharedData.avatarTextures[0][i], { 128.f, 128.f }, { 0.f, 1.f }, { 1.f, 0.f });
//            
//            if (m_sharedData.nameTextures[i].available())
//            {
//                ImGui::Image(m_sharedData.nameTextures[i].getTexture(), { 128.f, 128.f }, { 0.f, 1.f }, { 1.f, 0.f });
//                if ((i % 2) == 0)
//                {
//                    ImGui::SameLine();
//                }
//            }
//        }
//
//        ImGui::End();
//    });
}

void MenuState::applyTutorialConnection()
{
    //hmmm is this going to get in soon enough?
    m_sharedData.gimmeRadius = GimmeSize::None;
    m_sharedData.scoreType = ScoreType::Stroke;
    m_sharedData.teamMode = 0;

    m_sharedData.clientConnection.netClient.sendPacket(PacketID::GimmeRadius, m_sharedData.gimmeRadius, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::ScoreType, m_sharedData.scoreType, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::RandomWind, std::uint8_t(0), net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::MaxWind, std::uint8_t(1), net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::TeamMode, m_sharedData.teamMode, net::NetFlag::Reliable, ConstVal::NetChannelReliable);

    m_sharedData.clientConnection.netClient.sendPacket(PacketID::RequestGameStart, std::uint8_t(sv::StateID::Golf), net::NetFlag::Reliable, ConstVal::NetChannelReliable);
}

void MenuState::applyCareerConnection()
{
    //apply the current league settings
    m_sharedData.clubLimit = 0;
    m_sharedData.reverseCourse = 0;
    m_sharedData.scoreType = ScoreType::Stroke;
    m_sharedData.teamMode = 0;

    m_sharedData.clientConnection.netClient.sendPacket(PacketID::ClubLimit, m_sharedData.clubLimit, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::ReverseCourse, m_sharedData.reverseCourse, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::ScoreType, m_sharedData.scoreType, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::TeamMode, m_sharedData.teamMode, net::NetFlag::Reliable, ConstVal::NetChannelReliable);

    //set by career menu
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::WeatherType, m_sharedData.weatherType, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::HoleCount, m_sharedData.holeCount, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::NightTime, m_sharedData.nightTime, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::GimmeRadius, m_sharedData.gimmeRadius, net::NetFlag::Reliable, ConstVal::NetChannelReliable);

    m_sharedData.clientConnection.netClient.sendPacket(PacketID::RandomWind, std::uint8_t(0), net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::MaxWind, std::uint8_t(1), net::NetFlag::Reliable, ConstVal::NetChannelReliable);

    //TODO we may need to delay this a frame?
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::RequestGameStart, std::uint8_t(sv::StateID::Golf), net::NetFlag::Reliable, ConstVal::NetChannelReliable);
}

void MenuState::applyQuickPlayConnection()
{
    Achievements::awardAchievement(AchievementStrings[AchievementID::DiveIn]);

    //club set should have been set by the player
    m_sharedData.reverseCourse = cro::Util::Random::value(0, 1);
    m_sharedData.scoreType = ScoreType::Stroke;
    m_sharedData.weatherType = m_sharedData.randomQuickplayWeather ? cro::Util::Random::value(WeatherType::Clear, WeatherType::Mist) : WeatherType::Clear;
    m_sharedData.holeCount = cro::Util::Random::value(1, 2);
    m_sharedData.gimmeRadius = GimmeSize::Leather; //hmmm should we let the player choose this?
    m_sharedData.teamMode = 0;

    m_sharedData.clientConnection.netClient.sendPacket(PacketID::ClubLimit, m_sharedData.clubLimit, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::ReverseCourse, m_sharedData.reverseCourse, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::ScoreType, m_sharedData.scoreType, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::WeatherType, m_sharedData.weatherType, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::HoleCount, m_sharedData.holeCount, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::NightTime, m_sharedData.nightTime, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::GimmeRadius, m_sharedData.gimmeRadius, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::TeamMode, m_sharedData.teamMode, net::NetFlag::Reliable, ConstVal::NetChannelReliable);

    m_sharedData.clientConnection.netClient.sendPacket(PacketID::RandomWind, std::uint8_t(0), net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::MaxWind, std::uint8_t(1), net::NetFlag::Reliable, ConstVal::NetChannelReliable);

    //TODO we may need to delay this a frame?
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::RequestGameStart, std::uint8_t(sv::StateID::Golf), net::NetFlag::Reliable, ConstVal::NetChannelReliable);
}

void MenuState::applyTournamentConnection()
{
    //assuming we have a similar menu in the tournament screen,
    //this will probably do for applying settings
    applyCareerConnection();
}

void MenuState::applyProLeagueConnection()
{
    m_sharedData.reverseCourse = 0;
    m_sharedData.scoreType = ScoreType::Stroke;
    m_sharedData.weatherType = WeatherType::Clear;// cro::Util::Random::value(WeatherType::Clear, WeatherType::Mist);
    m_sharedData.holeCount = 0;
    m_sharedData.gimmeRadius = GimmeSize::None;
    m_sharedData.teamMode = 0;
    m_sharedData.clubSet = m_sharedData.preferredClubSet = 2;

    m_sharedData.clientConnection.netClient.sendPacket(PacketID::ClubLimit, m_sharedData.clubLimit, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::ReverseCourse, m_sharedData.reverseCourse, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::ScoreType, m_sharedData.scoreType, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::WeatherType, m_sharedData.weatherType, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::HoleCount, m_sharedData.holeCount, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::NightTime, m_sharedData.nightTime, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::GimmeRadius, m_sharedData.gimmeRadius, net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::TeamMode, m_sharedData.teamMode, net::NetFlag::Reliable, ConstVal::NetChannelReliable);

    m_sharedData.clientConnection.netClient.sendPacket(PacketID::RandomWind, std::uint8_t(0), net::NetFlag::Reliable, ConstVal::NetChannelReliable);
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::MaxWind, std::uint8_t(1), net::NetFlag::Reliable, ConstVal::NetChannelReliable);

    //TODO we may need to delay this a frame?
    m_sharedData.clientConnection.netClient.sendPacket(PacketID::RequestGameStart, std::uint8_t(sv::StateID::Golf), net::NetFlag::Reliable, ConstVal::NetChannelReliable);
}

//from MenuConsts.hpp - used for quick launching
//career, tutorial, quick play and tournament
bool quickConnect(SharedStateData& sharedData)
{
    if (!sharedData.clientConnection.connected)
    {
        sharedData.serverInstance.launch(1, Server::GameMode::Golf, sharedData.fastCPU);

        //small delay for server to get ready
        cro::Clock clock;
        while (clock.elapsed().asMilliseconds() < 500) {}

#ifdef USE_GNS
        sharedData.clientConnection.connected = sharedData.serverInstance.addLocalConnection(sharedData.clientConnection.netClient);
        sharedData.clientConnection.hostID = sharedData.clientConnection.netClient.getPeer().getID();
#else
        sharedData.clientConnection.connected = sharedData.clientConnection.netClient.connect("255.255.255.255", ConstVal::GamePort);
#endif

        if (!sharedData.clientConnection.connected)
        {
            sharedData.serverInstance.stop();
            sharedData.errorMessage = "Failed to connect to local server.\nPlease make sure port "
                + std::to_string(ConstVal::GamePort)
                + " is allowed through\nany firewalls or NAT";

            return false;
        }

        sharedData.serverInstance.setHostID(sharedData.clientConnection.netClient.getPeer().getID());
        sharedData.serverInstance.setLeagueID(sharedData.leagueRoundID);
        sharedData.serverInstance.setCustomTournament(sharedData.tournamentPath + U8PATH_CAST(TournamentDataFile));
    }
    return true;
}