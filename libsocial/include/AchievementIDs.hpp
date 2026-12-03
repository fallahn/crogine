/*-----------------------------------------------------------------------

Matt Marchant 2020 - 2026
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

#include <array>

namespace AchievementID
{
    enum
    {
        Unknown,
        HoleInOne = 1,
        BullsEye,
        LongDistanceClara,
        StrokeOfMidnight,
        LeaderOfThePack,
        PuttStar,
        TopChip,
        Boomerang,
        BetterWithFriends,

        BronzeStar,
        SilverStar,
        GoldStar,

        CluedUp,
        JoinTheClub,

        StrokeOfGenius,
        NoMatch,
        SkinOfYourTeeth,

        Socialiser,
        Spots,
        Stripes,
        EasyPink,

        PracticeMakesPerfect,
        AllOfATwitter,
        Soaring,

        HoleInOneMillion,
        GimmeFive,
        GimmeTen,
        DayJob,
        BigPutts,
        GolfinDolphin,

        GrandTour,
        GrandDesign,

        GettingStarted,
        Junior,
        Amateur,
        Enthusiast,
        SemiPro,
        Pro,

        HotStuff,
        ISeeNoShips,
        IntoOrbit,
        BadSport,
        FullHouse,
        Subscriber,
        BirdsEyeView,

        Dedicated,
        ResidentGolfer,
        MonthOfSundays,

        SpinClass,
        Complete01,
        Complete02,
        Complete03,
        Complete04,
        Complete05,
        Complete06,
        Complete07,
        Complete08,
        Complete09,
        Complete10,

        Master01,
        Master02,
        Master03,
        Master04,
        Master05,
        Master06,
        Master07,
        Master08,
        Master09,
        Master10,

        RoadToSuccess,
        NoMistake,
        NeverGiveUp,
        GreensInRegulation,
        ThreesACrowd,
        ConsistencyIsKey,

        Nested,
        GimmeGimmeGimme,
        DriveItHome,
        Gamer,
        CauseARacket,

        UpForTheChallenge,

        BigBird,
        BarnStormer,
        HitTheSpot,
        BeholdTheImpossible,
        TakeInAShow,

        LeagueChampion,
        LeagueSeasonal,

        NightOwl,
        RainOrShine,

        Complete11,
        Master11,
        Complete12,
        Master12,

        SemiRetired,
        AllTime,
        Vandal,

        TopOfThePile,
        Survivor,
        LikeTotallyRandom,
        PinKing,
        ShortDistanceClara,
        SnugAsABug,
        HappySnapper,

        StartingOut,
        GettingTheHangOfIt,
        ProShow,

        PunchIt,
        TopOfTheFlops,
        FringeBenefit,
        TryTryAgain,

        OffTheWall,
        PlusFours,
        CleanWhistle,
        DiveIn,
        QuickStart,
        QuickStep,
        QuickOfIt,
        Unreal,
        Beauchamp,
        BeginnersLuck,
        FirstRodeo,
        BiggerShelf,

        AheadOfTheGame,

        Upgrade,
        CustomKit,
        BigSpender,
        Hoarder,
        Entrepreneur,
        Fickle,
        GetThisOver,
        AnotherLevel,
        Tag,
        PartyPlanner,
        WhatABanger,
        PeskyKids,

        Complete13,
        Complete14,
        Complete15,
        Complete16,

        Master13,
        Master14,
        Master15,
        Master16,

        TossingCopper,
        BeefStick,
        Serpentine,

        Count
    };
    static_assert(Count <= 256, "Count exceeds maximum 256 Achievements!");
}

//DON'T change this order, it breaks existing save files
namespace StatID
{
    enum
    {
        HolesPlayed,
        PuttDistance,
        StrokeDistance,
        GoldWins,
        SilverWins,
        BronzeWins,
        TotalRounds,
        EightballWon,
        NineballWon,
        SnookerWon,
        TimeOnTheRange,
        Birdies,
        Eagles,
        HIOs,
        LeatherGimmies,
        PutterGimmies,
        TimeOnTheCourse,
        LongPutts,
        WaterTrapRounds,
        WaterTrapCount,
        SandTrapCount,
        Course01Complete,
        Course02Complete,
        Course03Complete,
        Course04Complete,
        Course05Complete,
        Course06Complete,
        Course07Complete,
        Course08Complete,
        Course09Complete,
        Course10Complete,
        Albatrosses,

        LeagueFirst,
        LeagueSecond,
        LeagueThird,
        LeagueRounds,
        ChipIns,
        FlagHits,

        Course11Complete,
        Course12Complete,

        PlaysInClearWeather,
        PlaysInRain,
        PlaysInShowers,
        PlaysInFog,

        DroneHits,
        SundaysPlayed,
        UnrealWon,
        BeauchampWon,
        UnrealPlayed,
        BeauchampPlayed,
        UnrealBest,
        BeauchampBest,

        AverageDrive,
        LongestDrive,
        AveragePutt,
        LongestPutt,
        LongestChipIn,
        CreditsSpent,
        ChallengeComplete,

        Count
    };
    static_assert(Count <= 64, "Count exceeds maximum number of stats");
}

namespace XPID
{
    enum
    {
        HIO, Albatross, Eagle, Birdie, Par, Special,
        CompleteCourse, Third, Second, First,
        Good, NotBad, Excellent,

        Count
    };
}

static constexpr inline std::array<std::int32_t, XPID::Count> XPValues =
{
    500, 250, 100, 50, 20, 100,
    100, 120, 250, 350,
    30, 60, 120
};

static constexpr inline std::array<std::int32_t, 7u> StreakXP =
{
    10,40,90,160,250,360,500
};