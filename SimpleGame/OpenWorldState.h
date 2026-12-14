#pragma once

#include "Actor.h"
#include "CharacterAppearance.h"
#include "WorldLayout.h"
#include <array>
#include <deque>
#include <map>
#include <set>
#include <vector>

namespace tutorial
{
    enum class Profession
    {
        Mayor,
        Investigator,
        Hunter,
        Healer,
        Merchant,
        Child,
        Artisan,
        Raider
    };

    struct Resident : Actor
    {
        Resident(const char* id, const wchar_t* name, Profession job, Vec2 home)
            : Actor(ActorKind::NPC, home, name), storyId(id), job(job), home(home), destination(home)
        {
        }

        std::string storyId;
        Profession job;
        Vec2 home;
        Vec2 destination;
        Vec2 heading{1, 0};
        std::vector<Vec2> route;
        std::size_t routeIndex = 0;
        int health = 100;
        int wealth = 40;
        int goods = 0;
        int insight = 0;
        int raidIndex = 0;
        int affinity = 0;
        int trust = 0;
        int fear = 0;
        int resentment = 0;
        int weaponTier = 1; // 1..4, bought with savings as the home village's smiths improve
        // Treasury raid: 0 none, 1 marching, 2 breaking in, 3 fleeing (FirstLevelRaid.cpp).
        int raidPhase = 0, raidVillage = -1, stolenTax = 0;
        float raidTimer = 0;
        float actionTimer = 0;
        float thinkTimer = 0;
        bool walking = false;
        bool staysAtHome = false;
        float walkCycle = 0;
        AttackAnimation attack;
        HitReaction reaction;
        ActorId attackTarget = 0;
        Vec2 attackAim;
        std::wstring activity = L"마을에서 준비";
        int homeVillage = 0;
        int destinationVillage = -1;
        bool courier = false;
        float visitUntil = 0;
        std::set<std::uint64_t> knownNews;
    };

    // Technologies a village chief develops with taxes (rules in VillageEconomy.h).
    enum class VillageTech
    {
        Farming,
        Medicine,
        Smithing,
        Trade,
        Guard,
        Count
    };

    constexpr int VillageTechCount = static_cast<int>(VillageTech::Count);

    struct VillageState
    {
        int safety = 70, food = 55, medicine = 40, tension = 45, morale = 60, corruption = 25;
        std::set<std::uint64_t> knownNews;
        std::uint64_t lastNews = 0;
        float lastArrival = -1;
        std::string lastCarrier;
        std::wstring mood = L"평온";
        int treasury = 60, taxRate = 10;
        int lastTax = 0, salesTax = 0; // the last settled day, and shop tax since then
        std::array<int, VillageTechCount> techs{};
        int raidLost = 0;                      // coins raids have taken in total
        int playerLoot = 0, playerRaidDay = 0; // the player's own robbery: coins at stake, last day
        float wantedUntil = 0;                 // villagers attack the player until then
    };

    struct WorldNews
    {
        std::uint64_t id = 0;
        int origin = 0;
        float createdAt = 0;
        std::string kind;
        std::wstring title;
    };

    inline std::wstring VillageMood(const VillageState& village)
    {
        if (village.safety < 35 || village.tension > 75)
        {
            return L"불안과 경계";
        }
        if (village.food < 30 || village.medicine < 20)
        {
            return L"물자 부족";
        }
        if (village.corruption > 60)
        {
            return L"숲을 향한 두려움";
        }
        if (village.morale >= 70 && village.safety >= 60)
        {
            return L"활기와 기대";
        }
        if (village.morale < 40)
        {
            return L"침체와 피로";
        }
        return L"평온한 일상";
    }

    // Narrative identity never uses ActorId, vector offsets, map seeds or stage numbers.
    struct OpenWorldState
    {
        float elapsed = 0;
        float simulationAccumulator = 0;
        float herbDeadline = 0;
        float festivalDeadline = 480;
        float reopenAt = 0;
        int day = 1;
        int segment = 0;
        int safety = 70;
        int corruption = 25;
        int food = 55;
        int medicine = 40;
        int tension = 45;
        int morale = 60;
        int reputationArkhel = 0;
        int reputationVarka = 0;
        int karma = 0;
        int herbs = 0;
        int playerRaidIndex = 0;
        bool pkEnabled = false;
        bool promised = false;
        bool promiseSettled = false;
        bool journalOpen = false;
        std::string region = "REGION_RIVERFORD";
        std::string pathAccess = "open";
        std::string festivalStatus = "preparing";
        std::map<std::string, std::string> events{{"EVENT_HERB_PATH", "inactive"},
                                                  {"EVENT_LANTERN_FESTIVAL", "preparing"},
                                                  {"EVENT_RELIC_OBSERVATION", "inactive"}};
        std::set<std::string> memories;
        std::deque<std::wstring> journal;
        std::array<VillageState, 5> villages;
        std::vector<WorldNews> news;
        std::uint64_t nextNews = 1;
        std::set<std::uint64_t> playerKnownNews;
        float nextVillageUpdate = 12;
        float nextVillageNews = 45;
        int taxDay = 1; // the last day taxes were settled
        float nextRaid = 360;
        int raidVillage = -1, raidStolen = 0; // the treasury raid going on, if any
        int monsterGrowth = 0;                // the highest growth step announced so far
        float nextBoss = 420, bossUntil = 0;
        int bossKind = -1, bossHealth = 0; // the field boss in the world, if any
        float bossX = 0, bossY = 0;
        int bossesSeen = 0, bossesDefeated = 0;
    };
} // namespace tutorial
