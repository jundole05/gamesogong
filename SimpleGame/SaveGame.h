#pragma once

#include "OpenWorldState.h"
#include "RpgProgress.h"
#include <optional>

namespace tutorial
{
    struct SaveSummary
    {
        int level = 1;
        std::string region = "REGION_RIVERFORD";
        int day = 1;
        int segment = 0;
        int coins = 0;
        int village = 0; // nearest village, for the save card thumbnail
        float playSeconds = 0;
        std::uint64_t savedAt = 0;
    };

    struct SavedPlayer
    {
        std::optional<Vec2> position;
        Vec2 facing{1, 0};
        int health = 100;
    };

    struct SavedResident
    {
        std::optional<Vec2> position, home, destination;
        Vec2 heading{1, 0};
        int health = 100, wealth = 40, goods = 0, insight = 0, raidIndex = 0;
        int affinity = 0, trust = 0, fear = 0, resentment = 0;
        int weaponTier = 1, raidPhase = 0, raidVillage = -1, stolenTax = 0;
        float actionTimer = 0, thinkTimer = 0, visitUntil = 0;
        std::optional<std::wstring> activity;
        std::optional<int> homeVillage;
        int destinationVillage = -1;
        std::set<std::uint64_t> knownNews;
    };

    struct SaveGame
    {
        SaveSummary summary;
        std::uint32_t worldSeed = 0;
        int mapWidth = 328, mapHeight = 194; // map size the save was made on (v1 saves: always 328x194)
        SavedPlayer player;
        RpgProgress progress;
        OpenWorldState world;
        float herbRegrow = 0;
        bool allocatedPoint = false;
        std::map<std::string, SavedResident> residents;
        std::string explored;     // revealed map cells, run-length text (FirstLevel::EncodeExplored)
        std::string openedChests; // '0'/'1' per reward chest (FirstLevel::EncodeChests)
        std::string droppedLoot;  // ground loot "kind,value,variant,x,y,life;" (FirstLevel::EncodeLoot)
    };

    std::string EncodeSaveGame(const SaveGame& save);
    SaveGame DecodeSaveGame(const std::string& json);
} // namespace tutorial
