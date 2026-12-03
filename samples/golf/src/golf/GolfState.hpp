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

#pragma once

#include "../StateIDs.hpp"
#include "../sqlite/ProfileDB.hpp"
#include "ClubModels.hpp"
#include "HoleData.hpp"
#include "GameConsts.hpp"
#include "InputParser.hpp"
#include "TerrainBuilder.hpp"
#include "CameraFollowSystem.hpp"
#include "CollisionMesh.hpp"
#include "LeaderboardTexture.hpp"
#include "CPUGolfer.hpp"
#include "MinimapZoom.hpp"
#include "BallTrail.hpp"
#include "TextChat.hpp"
#include "League.hpp"
#include "AvatarAnimation.hpp"
#include "GroupID.hpp"
#include "server/ServerPacketData.hpp"

#include <crogine/audio/AudioScape.hpp>
#include <crogine/audio/DynamicAudioStream.hpp>

#include <crogine/core/State.hpp>
#include <crogine/core/Clock.hpp>
#include <crogine/core/ConsoleClient.hpp>
#include <crogine/core/HiResTimer.hpp>
#include <crogine/gui/GuiClient.hpp>

#include <crogine/ecs/Scene.hpp>
#include <crogine/ecs/components/Sprite.hpp>
#include <crogine/graphics/ModelDefinition.hpp>
#include <crogine/graphics/RenderTexture.hpp>
#include <crogine/graphics/MultiRenderTexture.hpp>
#include <crogine/graphics/Image.hpp>
#include <crogine/graphics/SimpleQuad.hpp>
#include <crogine/graphics/UniformBuffer.hpp>
#include <crogine/graphics/CubemapTexture.hpp>
#include <crogine/graphics/VideoPlayer.hpp>

#include <array>
#include <future>
#include <unordered_map>
#include <cstdint>

#ifdef CRO_DEBUG_
//#define PATH_TRACING
#endif
#define VIEW_SPACE_LIGHTING

//#define STENCIL_SKYBOX
#define AUTO_UI

static constexpr float Upscale = 1.f;

struct BullsEye;
struct BullHit;
namespace cro
{
    struct NetEvent;
}

//minimap callack data
struct MinimapData final
{
    std::int32_t state = 0;
    float scale = 0.001f;
    float rotation = -1.f;

    //pixels per metre in the minimap texture * 2
    float textureRatio = 1.f; 
};

//sprite which carries green overhead view
struct GreenCallbackData final
{
    float currTime = 0.f;
    float state = 0;
    float targetScale = 1.f;
};

//callback data for green overhead view
struct MiniCamData final
{
    static constexpr float MaxSize = 2.25f;
    static constexpr float MinSize = 0.75f;
    float targetSize = MaxSize;
    float currentSize = MinSize;
};

//used in player sprite animation
struct PlayerCallbackData final
{
    std::int32_t direction = 0; //grow or shrink
    float scale = 0.f;
};

//animation for strok indicator
struct StrokeData final
{
    float scale = 1.f;
    float targetScale = 1.f;
};

class GolfState final : public cro::State, public cro::GuiClient, public cro::ConsoleClient
{
public:
    GolfState(cro::StateStack&, cro::State::Context, struct SharedStateData&, struct SharedProfileData&);
    ~GolfState();

    bool handleEvent(const cro::Event&) override;
    void handleMessage(const cro::Message&) override;
    bool simulate(float) override;

    void preRender() override;
    void render() override;

    cro::StateID getStateID() const override { return StateID::Golf; }

private:
    //std::vector<float> m_debugCurve;
    GroupID m_groupID; //this isn't anything to do with playing in groups, it groups the rich presence on Steam

    struct ConnectRetry final
    {
        std::int32_t retryCount = 0;
        float retryTime = 0.f;
        static constexpr float Timeout = 3.f;
    }m_connectionRetry;

    cro::ResourceCollection m_resources;
    cro::DynamicAudioStream m_musicStream;
    cro::VideoPlayer m_billboardVideo;
    cro::RenderTexture m_billboardLeagueTexture;

    bool m_hasSnow; //we hardly ever use this, but have to track it anyway...
    bool m_ntpPro; //hack to display different score in same game mode as NTP
    bool m_hotSeat; //we're playing local hotseat
    std::int32_t m_baseClubSet; //used when playing with snek
    SharedStateData& m_sharedData;
    SharedProfileData& m_sharedProfiles;
    cro::Scene m_gameScene;
    cro::Scene m_skyScene;
    cro::Scene m_uiScene;
    cro::Scene m_trophyScene;
    cro::Scene m_mapScene;
    cro::Texture m_defaultMaskMap;

    TextChat m_textChat;
    Team::Player m_snekPlayer;
    std::array<std::array<float, ConstVal::MaxPlayers>, ConstVal::MaxClients> m_ballScales = {};

    //fudge to track real time state of buttons
    struct ButtonState final
    {
        bool buttonA = false;
        bool buttonB = false;
        bool buttonX = false;
        bool buttonY = false;
    }m_buttonStates;

    InputParser m_inputParser;
    CPUGolfer m_cpuGolfer;
    std::int32_t m_humanCount;
    cro::Clock m_turnTimer;

    cro::Clock m_idleTimer;

    bool m_wantsGameState;
    bool m_groupIdle; //in group play we're waiting for other clients to finish
    bool m_fastPlayerSwitch; //in solo play we skip the player name message between turns
    std::uint8_t m_serverGroup;
    bool m_allowAchievements;
    cro::Clock m_readyClock; //pings ready state until ack'd
    std::int32_t m_deferredGameState; //a tutorial state is waiting to be pushed

    struct RenderTargetContext final
    {
        std::function<void(cro::Colour)> clear;
        std::function<void()> display;
        std::function<glm::uvec2()> getSize;
    }m_renderTarget;

    cro::RenderTexture m_gameSceneTexture;
    cro::MultiRenderTexture m_gameSceneMRTexture;
    cro::RenderTexture m_trophySceneTexture;
    cro::CubemapTexture m_reflectionMap;

    cro::ArrayTexture<std::uint8_t, 18> m_rainWaterTexture;
    cro::ArrayTexture<std::uint8_t, 18> m_rainGroundTexture;

    //renders 'out of focus'
    cro::RenderTexture m_focusTexture;
    cro::SimpleQuad m_focusQuad;

    struct LightMapID final
    {
        enum
        {
            Scene, Overhead,

            Count
        };
    };
    std::array<cro::RenderTexture, LightMapID::Count> m_lightMaps = {};
    cro::ModelDefinition m_lightVolumeDefinition;

    std::array<cro::RenderTexture, LightMapID::Count> m_lightBlurTextures = {};
    std::array<cro::SimpleQuad, LightMapID::Count> m_lightBlurQuads = {};

    struct TargetShader final
    {
        static constexpr float Epsilon = 0.0001f;

        struct ShaderUniform final
        {
            std::uint32_t shaderID = 0;
            std::int32_t vpUniform = -1;

            enum
            {
                Course, Map, Count
            };
        };
        //one for game view, one for minimap - TODO consolidate these
        std::array<ShaderUniform, ShaderUniform::Count> shaders = {};

        glm::vec3 position = glm::vec3(0.f);
        float size = Epsilon;

        glm::mat4 viewMat = glm::mat4(1.f);
        glm::mat4 projMat = glm::mat4(1.f);

        void update(); //GolfStateAssets.cpp

    }m_targetShader;

    //TODO there's something odd here, neither the
    //fog nor rain buffers seem to send their data
    //the uniforms in the shaders always have a value
    //of 1...
    //cro::UniformBuffer<float> m_fogBuffer;
    //cro::UniformBuffer<float> m_rainBuffer;
    cro::UniformBuffer<float> m_scaleBuffer;
    cro::UniformBuffer<ResolutionData> m_resolutionBuffer;
    cro::UniformBuffer<WindData> m_windBuffer;

    struct RainUniform final
    {
        std::uint32_t shaderID = 0;
        std::int32_t uniformID = -1;
    };
    std::vector<RainUniform> m_rainUniforms;

    struct WindUpdate final
    {
        float currentWindSpeed = 0.f;
        glm::vec3 currentWindVector = glm::vec3(0.f);
        glm::vec3 windVector = glm::vec3(0.f);
    }m_windUpdate;

    struct ResolutionUpdate final
    {
        ResolutionData resolutionData;
        float targetFade = 2.f;
    }m_resolutionUpdate;

    struct PostID final
    {
        enum
        {
            Noise, Composite,
            CompositeDOF,
            Count
        };
    };
    std::array<PostProcess, PostID::Count> m_postProcesses = {};


    float m_holeToModelRatio;
    std::vector<HoleData> m_holeData;
    std::uint32_t m_currentHole;
    float m_distanceToHole;
    float m_NTPDistance; //in NTP mode how far away from the pin the shot landed
    float m_strokeTimer; //reset at the beginning of the stroke to time the potential timeline clip
    std::int32_t m_survivorXP;
    ActivePlayer m_currentPlayer;
    CollisionMesh m_collisionMesh;
    bool m_resumedFromSave;
    std::int32_t m_mulliganCount;

    TerrainBuilder m_terrainBuilder;

    struct MaterialID final
    {
        enum
        {
            WireFrame,
            WireFrameCulled,
            WireFrameCulledPoint,
            Water,
            Horizon,
            HorizonSun,
            Cel,
            CelSkinned,
            CelTextured,
            CelTexturedNoWind,
            CelTexturedMasked,
            CelTexturedMaskedNoWind,
            CelTexturedSkinned,
            CelTexturedSkinnedMasked,
            ShadowMap,
            ShadowMapInstanced,
            ShadowMapSkinned,
            Leaderboard,
            Player,
            Hair,
            HairReflect,
            HairGlass,
            Course,
            Minimap,
            Ball,
            BallBumped,
            BallSkinned,
            BallNight,
            BallNightSkinned,
            BallWasher,
            TeeNight,
            Billboard,
            Trophy,
            Beacon,
            Target,
            BallTrail,
            Flag,
            PointLight,
            Glass,
            Wake,
            LensFlare,
            PointFlare,
            Emissive, //self-illum for clubs
            Hole,
            Seagull,
            Bunting,

            Count
        };
    };
    std::array<std::int32_t, MaterialID::Count> m_materialIDs = {};

    struct ModelID final
    {
        enum
        {
            BallShadow,
            BullsEye,
            PlayerFallBack,
            MeasureWidget,
            Rabbit,
            Seagull,

            Count
        };
    };
    std::array<std::unique_ptr<cro::ModelDefinition>, ModelID::Count> m_modelDefs = {};
    std::unordered_map<std::int32_t, std::unique_ptr<cro::ModelDefinition>> m_ballModels;
    cro::AudioScape m_gullAudio;
    std::vector<std::array<float, 2u>> m_gullPoints;

    struct ShaderPair final
    {
        std::uint32_t shader = 0;
        std::int32_t uniform = -1;
    };
    struct BallShadow final
    {
        std::vector<cro::Entity> balls;
        std::array<ShaderPair, 2u> shaders = {};
    }m_ballShadows;

    struct TextureID final
    {
        enum
        {
            Flag,

            Count
        };
    };
    cro::SimpleQuad m_flagQuad;
    cro::SimpleText m_flagText;
    cro::RenderTexture m_flagTexture;

    struct BallResource final
    {
        std::int32_t materialID = -1;
        std::size_t ballMeshID = 0;
        std::size_t shadowMeshID = 0;
    }m_ballResources;
    //one trail for each player group - so usually only one.
    std::vector<std::unique_ptr<BallTrail>> m_ballTrails;

    std::string m_audioPath;
    cro::String m_courseTitle;

    std::vector<cro::Entity> m_spectatorModels;
    std::vector<std::uint64_t> m_modelStats;

    cro::RenderTexture m_planeTexture;

    /*GolfStateAssets.cpp*/
    void loadAssets();
    void loadMaterials();
    void loadSprites();
    void loadModels();
    void loadSpectators();
    void loadMap();
    void initAudio(bool loadTrees, bool loadPlane);
    void updateFlagTexture(bool reloadTexture);
#ifdef USE_GNS
    void initBillboardLeagueTexture();
#endif

    void addSystems();
    void buildScene();

    //weather.cpp
    struct Swarm final
    {
        enum
        {
            Insect, Bird,

            Count
        };
        std::uint32_t type = Insect;
        std::string texture;
        std::string mask;
        std::int32_t frameCount = 1;
        std::int32_t frameRate = 18;
        glm::vec3 position;
    };
    std::size_t m_swarmMesh;
    cro::Entity createSwarm(const Swarm&); //butterflies etc
    void createWeather(std::int32_t);
    void setFog(float density);
    void createClouds();
    void createRoids();
    void createFireworks();
    void buildBow();
    void handleWeatherChange(std::uint8_t);

    //GolfState.cpp
    void createDrone();
    void spawnBall(const struct ActorInfo&);
    void spawnBullsEye(const BullsEye&);

    void handleNetEvent(const net::NetEvent&);
    void handleBullHit(const BullHit&);
    void handleMaxStrokes(std::uint8_t reason);
    void removeClient(std::uint8_t);

    void setCurrentHole(std::uint16_t, bool forceTransition = false); //(number << 8) | par
    std::uint32_t holeNumberFromIndex() const;
    void updateMinimapString();
    void requestNextPlayer(const ActivePlayer&);
    void setCurrentPlayer(const ActivePlayer&);
    void predictBall(float);
    void hitBall();
    void updateActor(const ActorInfo&);
    void remoteRotation(std::uint32_t); //rotates the avatar based on remote player input
    float getGroundRotation(glm::vec3 playerPos, float yRot, bool flipped) const; //rotates the player to reduce feet clipping/floating
    std::int32_t getClub() const;
    float getDampening() const;
    void applyDSTriggers() const;


    struct ShadowQuality final
    {
        std::uint32_t cascadeCount = 1;

        void update(std::int32_t q)
        {
            //somewhat superfluous now, but I'm too lazy to refactor :)
            cascadeCount = getCascadeCount(q);
        }

        float getMaxDistance(std::int32_t camID) const
        {
            if (cascadeCount == 1)
            {
                //assume this is lowQ
                switch (camID)
                {
                //assumes default is freecam which has no ID
                default: return 20.f;
                case CameraID::Player:
                case CameraID::Green: 
                    return 10.f;
                case CameraID::Idle:
                case CameraID::Bystander:
                    return 14.f;
                case CameraID::Transition:
                case CameraID::Sky:
                case CameraID::Drone:
                    return 25.f;
                }
            }
            else
            {
                //extend these by 50% if using 3 cascades in ultra
                float val = 90.f;
                switch (camID)
                {
                default: break;
                case CameraID::Player:
                case CameraID::Green:
                case CameraID::Bystander:
                case CameraID::Idle:
                    val = 30.f;
                    break;
                case CameraID::Transition:
                case CameraID::Sky:
                case CameraID::Drone:
                    val = 150.f;
                    break;
                }
                return val + ((val / 2.f) * (cascadeCount - 1));
            }
        }
    }m_shadowQuality;


    //allows switching camera, TV style (GolfStateCameras.cpp)
    std::array<cro::Entity, CameraID::Count> m_cameras = {};
    std::int32_t m_currentCamera;
    void createCameras();
    void setActiveCamera(std::int32_t);
    void updateCameraHeight(float);
    void setGreenCamPosition();

    struct SkyCam final
    {
        enum
        {
            Main, Flight,
            Count
        };
    };
    std::array<cro::Entity, SkyCam::Count> m_skyCameras = {};
    void updateSkybox(float);

    struct LensFlare final
    {
        glm::vec3 sunPos = glm::vec3(0.f);
        float attenuation = 1.f; //at night we attenuate based on moon phase

        std::uint32_t shaderID = 0;
        std::int32_t positionUniform = -1;

    }m_lensFlare;
    void updateLensFlare(cro::Entity, float); //bound as a callback to the lens flare entity
    void updatePointFlares(cro::Entity, float); //bound as a callback to UI entity if night time
    cro::Colour m_baseSkyColour;

    void setIdleGroup(std::uint8_t);

    static const cro::Time DefaultIdleTime;
    cro::Time m_idleTime;
    void resetIdle();

    struct PuttViewState final
    {
        bool isPuttView = false;
        bool isBusy = false;
        bool isEnabled = false;
    }m_puttViewState;
    void togglePuttingView(bool); //only used when switching to putter manually
    void setCameraTarget(const ActivePlayer&, bool usePlayerLookat = false);//target for createTransition() and spectateNextPlayer()
    void rotateCameraToTarget(); //performs animation to rotate to target set by above
    void createTransition(const ActivePlayer&, bool = true);
    void startFlyBy();
    void setCameraPosition(glm::vec3, float, float);
    bool m_cameraJumpActive = false;
    void sendFreecamToTarget();

    //tracks the player positions in group play so we can switch cameras
    //between them while idling (1 for each active group)
    std::array<ActivePlayer, ConstVal::MaxClients> m_groupPlayerPositions = {};
    std::size_t m_idleCameraIndex; //index of group we're currently watching
    cro::Clock m_spectateTimer;
    glm::vec3 m_lastSpectatePosition;
    cro::Entity m_spectateGhost;
    void setGhostPosition(glm::vec3);
    void spectateGroup(std::uint8_t group);

    //look up table so we can find player info based on their team index
    std::array<Team, ConstVal::MaxPlayers> m_teams = {};

    //follows the ball mid-flight
    cro::Entity m_flightCam;
    cro::Entity m_drone;
    cro::Entity m_defaultCam;
    cro::Entity m_freeCam;
    bool m_photoMode;
    bool m_showTrailHistory;
    bool m_useDOF;
    bool m_restoreInput;
    void toggleFreeCam(bool = false); //if true skips the animation
    void enableDOF(bool);
    void applyShadowQuality();

    //scoring related stuff in GolfStateScoring.cpp
    void updateHoleScore(std::uint16_t); //< diplays result of a hole win/loss
    void updateLeaderboardScore(bool&, cro::String&); //updates the params with personal best from current leaderboard
    void updateTournament(bool); //if player won the round updates all other CPU for that round, else for the rest of the tournament
    void updateInventory(std::int32_t); //if the ball went out of bounds did the player lose it?

    //UI stuffs - found in GolfStateUI.cpp
    struct SpriteID final
    {
        enum
        {
            PowerBar,
            PowerBar10,
            PowerBarInner,
            PowerBarInnerHC, //high contrast
            HookBar,

            PowerBarDouble,
            PowerBarDouble10,
            PowerBarDoubleInner,
            PowerBarDoubleInnerHC,
            HookBarDouble,

            SlopeStrength,
            BallSpeed,
            MiniFlag,
            MiniMapFlag,
            MiniFlagLarge,
            MapFlag,
            MapTarget,
            WindIndicator,
            WindSpeed,
            WindSpeedBg,
            Thinking,
            Sleeping,
            Typing,
            Freecam,
            MessageBoard,
            Bunker,
            Foul,
            QuitReady,
            QuitNotReady,
            EmoteHappy,
            EmoteGrumpy,
            EmoteLaugh,
            EmoteSad,
            EmotePulse,
            SpinBg,
            SpinFg,
            BirdieLeft,
            BirdieRight,
            EagleLeft,
            EagleRight,
            AlbatrossLeft,
            AlbatrossRight,
            Hio,
            NoBalls,
            BounceAnim,

            Count
        };
    };
    std::array<cro::Sprite, SpriteID::Count> m_sprites = {};

    std::array<std::array<Avatar, ConstVal::MaxPlayers>, ConstVal::MaxClients> m_avatars;
    Avatar* m_activeAvatar;
    std::unordered_map<std::uint32_t, ClubModels> m_clubModels;


    glm::vec3 m_terrainLevel;
    float m_camRotation; //used to offset the rotation of the wind indicator
    bool m_roundEnded;
    bool m_newHole; //prevents closing scoreboard until everyone is ready
    bool m_suddenDeath;
    glm::vec2 m_viewScale;
    std::size_t m_scoreColumnCount;
    LeaderboardTexture m_leaderboardTexture;

    //TODO refactor this into an array?
    cro::Entity m_courseEnt;
    cro::Entity m_waterEnt;
    cro::Entity m_minimapEnt;
    cro::Entity m_minimapIndicatorEnt; //used by the estimated version when recreating verts
    cro::Entity m_miniGreenEnt;
    cro::Entity m_strokeDistanceEnt;
    cro::Entity m_scoreboardEnt;
    cro::Entity m_nemesisEnt;
    cro::Entity m_droneTextEnt;
    cro::Entity m_freecamMenuEnt;
    std::uint16_t m_readyQuitFlags;

    std::unique_ptr<FriendlyPlayers> m_friendlyPlayers;

    void buildUI();
    void createPowerBars(cro::Entity parent);
    void showCountdown(std::uint8_t);
    void createScoreboard();
    void updateScoreboard(bool updatePardiff = true);
    void logCSV() const;
    void showScoreboard(bool visible);
    void updateWindDisplay(glm::vec3);
    float estimatePuttPower();
    void calcTerrainLevel();

    enum class MessageBoardID
    {
        Bunker, Scrub, Water,
        PlayerName, HoleScore,
        Gimme, 
        Eliminated, EliminatedStroke,
        NTPForfeit, NTPDistance
    };
    void showMessageBoard(MessageBoardID, bool special = false);
    void floatingMessage(const std::string&);
    void createTransition();
    void notifyAchievement(const std::array<std::uint8_t, 2u>&);
    void showNotification(const cro::String&);
    void showLevelUp(std::uint64_t);
    void toggleQuitReady();

    bool m_sliceTutShown;
    bool m_puttTutShown;
    std::array<std::array<std::int32_t, ConstVal::MaxPlayers>, ConstVal::MaxClients> m_sliceCounter = {};
    std::array<std::array<std::int32_t, ConstVal::MaxPlayers>, ConstVal::MaxClients> m_puttCounter = {};
    void updateProTip(const ActivePlayer&); //displays mini-tutorials for low level players if slicing or missing putts a lot

    SkipState m_skipState;
    void updateSkipMessage(float);
    void refreshUI();
    void catAuth();
    glm::vec3 findTargetPos(glm::vec3 playerPos) const; //decides if we should be using the sub-target (if it exists)

    //hack to allow the profile update to be const.
    std::int32_t m_courseIndex; //-1 if not an official course
    mutable std::array<std::array<PersonalBestRecord, 18>, ConstVal::MaxPlayers> m_personalBests = {};
    std::future<void> m_statResult; //stat updates are async - this makes sure to wait when quitting
    std::future<void> m_csvResult;
    void updateProfileDB() const;

    void buildTrophyScene();
    struct Trophy final
    {
        cro::Entity trophy;
        cro::Entity badge;
        cro::Entity label;
        std::array<cro::Entity, 2u> avatars = {};
    };
    std::array<Trophy, 3u> m_trophies = {};
    std::array<cro::Entity, 3u> m_fireworks = {};

    struct GridShader final
    {
        std::uint32_t shaderID = 0;
        std::int32_t transparency = -1;
        std::int32_t holeHeight = -1;
    };
    std::array<GridShader, 2u> m_gridShaders = {};

    struct EmoteWheel final
    {
        EmoteWheel(const SharedStateData& ib, const ActivePlayer& cp, TextChat& tc)
            : sharedData(ib), currentPlayer(cp), m_textChat(tc) {}

        const SharedStateData& sharedData;
        const ActivePlayer& currentPlayer;
        TextChat& m_textChat;
        cro::Entity rootNode;
        std::array<cro::Entity, 8u> buttonNodes = {};
        std::array<cro::Entity, 8u> labelNodes = {};
        cro::Entity chatNode;
        cro::Entity chatButtonNode;

        std::array<std::array<std::int16_t, 2u>, cro::GameController::MaxControllers> axisPos = {};

        float targetScale = 0.f;
        float currentScale = 0.f;
        float cooldown = 0.f;

        void build(cro::Entity, cro::Scene&, cro::TextureResource&);
        bool handleEvent(const cro::Event&);
        void update(float);

        void refreshLabels();
    }m_emoteWheel;
    void showEmote(std::uint32_t);

    //-----------

    cro::Entity m_mapRoot;
    std::vector<cro::Entity> m_minimapModels;
    cro::Entity m_minimapTrail;
    cro::Entity m_minimapRadius;
    cro::Entity m_minimapRadiusSmall;

    MinimapZoom m_minimapZoom;

    //GolfStateMinimap.cpp
    void createMinimapCamera();
    void updateMinimapModel();
    void updateMiniMap();
    void retargetMinimap(bool reset);


    cro::Entity m_greenCam;
    cro::MultiRenderTexture m_overheadBuffer;

    std::vector<cro::Entity> m_netStrengthIcons;

    //------------

    //used to track average wind speed and award XP
    struct WindTracker final
    {
        float totalSpeed = 0.f;
        std::int32_t tickCount = 0;

        float avg() const
        {
            return tickCount == 0 ? 0.f : totalSpeed / tickCount;
        }

        void reset()
        {
            tickCount = 0;
            totalSpeed = 0.f;
        }
        static constexpr float BonusSpeed = 2.2f;
    }m_windTracker;

    struct AchievementTracker final
    {
        bool hadFoul = false; //tracks 'boomerang' stat
        bool hadBackspin = false; //tracks 'spin class' and xp award
        bool hadTopspin = false; //tracks XP award
        bool hadFlop = false;
        
        bool hadPunch = false;
        bool wasGreen = false; //putt from fringe
        bool plusFour = false; //has at least 4 players
        bool noHolesOverPar = true; //no mistake
        
        bool noGimmeUsed = true; //never give you up
        bool twoShotsSpare = true; //greens in regulation
        bool alwaysOnTheCourse = true; //consistency
        bool under15metres = true; //NTP total for full courses (puttFromTee sets this false)

        std::int32_t puttCount = 0; //no more than two putts on every hole
        std::int32_t eagles = 0;
        std::int32_t birdies = 0; //nested achievement
        std::int32_t gimmes = 0; //gimme gimme gimme
        std::int32_t birdieChallenge = 0; //monthly challenge only incremented on front 9
        
        bool underTwoPutts = true;
        bool nearMissChallenge = false;
        bool bullseyeChallenge = false;
        bool leadingCareerRound = false;
        bool usedAssist = false;
        bool peskyKids = false;
        bool serpentine = false;
    }m_achievementTracker;
    cro::Clock m_playTimer; //track avg play time stat
    cro::Time m_playTime;

    //for tracking scoreboard based stats
    struct StatBoardEntry final
    {
        std::uint8_t client = 0;
        std::uint8_t player = 0;
        std::int32_t score = 0;
        std::int32_t team = -1;
        float distance = 0.f;
    };
    std::vector<StatBoardEntry> m_statBoardScores;

    //for displaying player score on the UI
    std::array<std::array<std::string, ConstVal::MaxPlayers>, ConstVal::MaxClients> m_uiScores = {};

    void updateLeague();
    void updateLeagueHole();
    void setUIHidden(bool hidden);
    
    glm::vec3 m_measurePosition;
    void showMeasureWidget();
    void hideMeasureWidget();

    struct GamepadNotify final
    {
        enum
        {
            NewPlayer, Hole, HoleInOne
        };
    };
    void gamepadNotify(std::int32_t);
    void sendWebsocketGameInfo() const;

#ifdef PATH_TRACING
    //------------
    struct BallDebugPoint final
    {
        glm::vec3 position = glm::vec3(0.f);
        glm::vec4 colour = glm::vec4(1.f);
        BallDebugPoint(glm::vec3 p, glm::vec4 c) : position(p), colour(c) {}
    };
    std::vector<BallDebugPoint> m_ballDebugPoints;
    std::vector<std::uint32_t> m_ballDebugIndices;
    bool m_ballDebugActive = false;
    void initBallDebug();
    void beginBallDebug();
    void updateBallDebug(glm::vec3);
    void endBallDebug();
#endif
    struct DebugTx final
    {
        glm::quat q = glm::quat(1.f,0.f,0.f,0.f);
        glm::vec3 pos = glm::vec3(0.f);
        bool hadUpdate = false;
        DebugTx(glm::quat r, glm::vec3 p, bool b) :q(r), pos(p), hadUpdate(b) {}
    };
    std::vector<std::vector<DebugTx>> m_cameraDebugPoints;
    void addCameraDebugging();
    void registerDebugCommands();
    void registerDebugWindows();
    std::vector<std::vector<std::pair<std::string, glm::vec3>>> m_pendingCubemaps;
    std::vector<cro::CubemapTexture> m_cubemaps;
    void buildCubemap(glm::vec3 position, const std::string& filePath);

    bool m_drawDebugMesh;

    void createRope(const RopeData&);
    void spawnRabbit(glm::vec3, std::uint32_t seed);
    void spawnGardener(glm::vec3);
    void spawnSeagulls(glm::vec3);
    void inflate();

    struct NetworkDebugContext final
    {
        std::size_t bitrate = 0;
        std::size_t bitrateCounter = 0;
        std::size_t total = 0;
        float bitrateTimer = 0.f;

        std::int32_t highestID = 0;
        std::int32_t lastHighestID = 0;
        std::array<std::int32_t, /*PacketID::Poke*/35> packetIDCounts = {};

        bool showUI = false;
        bool wasShown = false;
    }m_networkDebugContext;

    struct AchievementDebugContext final
    {
        bool wasActivated = false; //true after the first time and window was registered
        bool visible = false;

        std::string achievementEnableReason;
        std::string awardStatus;
    }m_achievementDebug;

#ifdef BENCHMARK
    struct Benchmark final
    {
        float minRate = std::numeric_limits<float>::max();
        float maxRate = 0.f;

        float getAverage() const
        {
            return m_averageAccumulator / m_sampleCount;
        }

        void update()
        {
            const float f = 1.f / m_timer.restart();

            if (f < minRate)
            {
                minRate = f;
            }
            else if (f > maxRate)
            {
                maxRate = f;
            }

            m_averageAccumulator += f;
            m_sampleCount++;
        }

        void reset()
        {
            minRate = std::numeric_limits<float>::max();
            maxRate = 0.f;

            m_averageAccumulator = 0.f;
            m_sampleCount = 1.f;
        }

    private:
        float m_averageAccumulator = 0.f;
        float m_sampleCount = 1.f;

        cro::HiResTimer m_timer;
    }m_benchmark;
    void dumpBenchmark();
#endif
};