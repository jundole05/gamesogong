#pragma once

#include "Actor.h"
#include "CharacterAppearance.h"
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
        float actionTimer = 0;
        float thinkTimer = 0;
        bool walking = false;
        bool staysAtHome = false;
        float walkCycle = 0;
        AttackAnimation attack;
        ActorId attackTarget = 0;
        Vec2 attackAim;
        std::wstring activity = L"마을에서 준비";
    };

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
    };
} // namespace tutorial
