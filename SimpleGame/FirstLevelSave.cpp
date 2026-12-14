#include "FirstLevel.h"
#include "GameAudio.h"
#include <chrono>
#include <locale>
#include <sstream>

namespace tutorial
{
    namespace
    {
        bool InMap(Vec2 position)
        {
            return position.x >= 0 && position.y >= 0 && position.x < LevelMap::Width &&
                   position.y < LevelMap::Height;
        }

        Vec2 SavedPosition(const std::optional<Vec2>& position, Vec2 fallback)
        {
            return position && InMap(*position) ? *position : fallback;
        }

        Vec2 SavedDirection(Vec2 direction)
        {
            float length = std::hypot(direction.x, direction.y);
            return length > .001f ? direction * (1 / length) : Vec2{1, 0};
        }
    } // namespace

    SaveGame FirstLevel::CaptureSave() const
    {
        using namespace std::chrono;
        SaveGame save;
        save.summary.savedAt = static_cast<std::uint64_t>(
            duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count());
        save.summary.level = progress.level;
        save.summary.region = RegionAt(player.GetPosition());
        save.summary.day = world.day;
        save.summary.segment = world.segment;
        save.summary.coins = progress.coins;
        save.summary.village = NearestVillage(player.GetPosition());
        save.summary.playSeconds = time;
        save.worldSeed = map.Seed();
        save.mapWidth = LevelMap::Width;
        save.mapHeight = LevelMap::Height;
        save.player = {player.GetPosition(), facing, health};
        save.progress = progress;
        save.world = world;
        save.world.region = save.summary.region;
        save.world.journalOpen = false;
        save.herbRegrow = herbRegrow;
        save.explored = EncodeExplored();
        save.openedChests = EncodeChests();
        save.droppedLoot = EncodeLoot();
        save.allocatedPoint = allocatedPoint;
        for (const auto& npc : residents)
        {
            auto& entry = save.residents[npc.storyId];
            entry.position = npc.GetPosition();
            entry.home = npc.home;
            entry.destination = npc.destination;
            entry.heading = npc.heading;
            entry.health = npc.health;
            entry.wealth = npc.wealth;
            entry.goods = npc.goods;
            entry.insight = npc.insight;
            entry.raidIndex = npc.raidIndex;
            entry.affinity = npc.affinity;
            entry.trust = npc.trust;
            entry.fear = npc.fear;
            entry.resentment = npc.resentment;
            entry.weaponTier = npc.weaponTier;
            entry.raidPhase = npc.raidPhase;
            entry.raidVillage = npc.raidVillage;
            entry.stolenTax = npc.stolenTax;
            entry.actionTimer = npc.actionTimer;
            entry.thinkTimer = npc.thinkTimer;
            entry.visitUntil = npc.visitUntil;
            entry.activity = npc.activity;
            entry.homeVillage = npc.homeVillage;
            entry.destinationVillage = npc.destinationVillage;
            entry.knownNews = npc.knownNews;
        }
        return save;
    }

    bool FirstLevel::SaveCurrentGame(SaveSlot slot)
    {
        if (SaveBlocked() != SaveBlock::None)
        {
            return false;
        }
        SyncStoryVillage(true);
        if (!WriteSaveSlot(slot, CaptureSave()))
        {
            return false;
        }
        saveIndicator = 1;
        return true;
    }

    FirstLevel::SaveBlock FirstLevel::SaveBlocked() const
    {
        if (!sessionActive || health <= 0 || !player.IsActive())
        {
            return SaveBlock::NoLivingPlayer;
        }
        return InCombat() ? SaveBlock::Combat : SaveBlock::None;
    }

    void FirstLevel::UpdateAutoSave()
    {
        int village = VillageAt(player.GetPosition());
        autoSavePending |= village >= 0 && village != autoSaveVillage;
        autoSavePending |= autoSaveSegment >= 0 && world.segment != autoSaveSegment;
        autoSaveVillage = village;
        autoSaveSegment = world.segment;
        if (autoSavePending)
        {
            TryAutoSave(false);
        }
    }

    bool FirstLevel::TryAutoSave(bool endingSession)
    {
        using namespace std::chrono;
        auto now = steady_clock::now();
        if (!endingSession && now < nextAutoSaveAttempt)
        {
            return false;
        }
        if (SaveBlocked() != SaveBlock::None)
        {
            return false;
        }
        bool saved = SaveCurrentGame(SaveSlot::Auto);
        nextAutoSaveAttempt = steady_clock::now() + seconds(saved ? 30 : 5);
        if (saved)
        {
            autoSavePending = false;
        }
        return saved;
    }

    void FirstLevel::SaveOnExit()
    {
        TryAutoSave(true);
    }

    bool FirstLevel::LoadGame(SaveSlot slot)
    {
        auto loaded = ReadSaveSlot(slot);
        if (!loaded)
        {
            return false;
        }
        RestoreSave(std::move(loaded->game));
        ChangeScreen(Screen::Play);
        UpdateAudioMusic(0, true);
        StartCutscene(false);
        Notify(loaded->fromBackup ? L"저장을 불러왔습니다. 이전 저장을 사용했습니다."
                                  : L"저장을 불러왔습니다.");
        return true;
    }

    Vec2 FirstLevel::SafeLoadPosition(Vec2 position, const std::string& region) const
    {
        if (InMap(position) && map.CanStand(position))
        {
            return position;
        }

        const auto& villages = VillageDefinitions();
        auto village = std::find_if(villages.begin(),
                                    villages.end(),
                                    [&](const VillageDefinition& value)
                                    {
                                        return value.id == region;
                                    });
        Vec2 centre = village != villages.end() ? village->centre : villages[NearestVillage(position)].centre;
        Vec2 result = LevelMap::Camp();
        float nearest = 15 * 15;
        for (int y = int(centre.y) - 14; y <= int(centre.y) + 14; ++y)
        {
            for (int x = int(centre.x) - 14; x <= int(centre.x) + 14; ++x)
            {
                Vec2 candidate{x + .5f, y + .5f};
                Vec2 offset = candidate - centre;
                float distance = offset.x * offset.x + offset.y * offset.y;
                if (distance < nearest && VillageAt(candidate) >= 0 && map.CanStand(candidate))
                {
                    result = candidate;
                    nearest = distance;
                }
            }
        }
        return result;
    }

    std::string FirstLevel::EncodeLoot() const
    {
        std::ostringstream text;
        text.imbue(std::locale::classic());
        for (const auto& item : loot)
        {
            if (!item.IsActive())
            {
                continue;
            }
            Vec2 p = item.GetPosition();
            text << int(item.kind) << ',' << item.value << ',' << item.equipment.variant << ',' << p.x << ','
                 << p.y << ',' << item.GetLifetime() << ';';
        }
        return text.str();
    }

    void FirstLevel::DecodeLoot(const std::string& text)
    {
        std::istringstream entries(text);
        entries.imbue(std::locale::classic());
        std::string entry;
        while (std::getline(entries, entry, ';'))
        {
            std::replace(entry.begin(), entry.end(), ',', ' ');
            std::istringstream fields(entry);
            fields.imbue(std::locale::classic());
            int kind = 0, value = 0, variant = 0;
            float x = 0, y = 0, life = 0;
            if (!(fields >> kind >> value >> variant >> x >> y >> life) || kind < 0 ||
                kind > int(ItemKind::Armor) || !InMap({x, y}) || life == 0)
            {
                continue;
            }
            loot.push_back({{x, y}, ItemKind(kind), value, life});
            if ((loot.back().kind == ItemKind::Weapon || loot.back().kind == ItemKind::Armor) &&
                value < Loot::LegendValue)
            {
                // Same item as before saving: its stats follow from kind, tier and variant.
                loot.back().equipment =
                    EquipmentItem::Create(ItemKind(kind), value, unsigned((std::max)(0, variant)));
            }
        }
    }

    void FirstLevel::RestoreSave(SaveGame save)
    {
        ResetSession(save.worldSeed);
        // Saves made before the map grew (328x194) hold positions for a different layout: keep the
        // character, story and world state, but start from the village and the generated places.
        bool sameMap = save.mapWidth == LevelMap::Width && save.mapHeight == LevelMap::Height;
        if (!sameMap)
        {
            save.player.position.reset();
            save.explored.clear();
            save.openedChests.clear();
            save.droppedLoot.clear();
            for (auto& entry : save.residents)
            {
                entry.second.position.reset();
                entry.second.home.reset();
                entry.second.destination.reset();
            }
        }
        time = save.summary.playSeconds;
        progress = save.progress;
        world = std::move(save.world);
        herbRegrow = save.herbRegrow;
        DecodeExplored(save.explored);
        DecodeChests(save.openedChests);
        allocatedPoint = save.allocatedPoint;
        loot.clear();
        DecodeLoot(save.droppedLoot);
        conversation.clear();
        RemoveBoss(); // UpdateBoss puts the saved one back
        for (auto& enemy : enemies)
        {
            // Reapply the spawn rules with the restored player level.
            enemy.hasSpawned = false;
            Respawn(enemy);
        }
        for (auto& npc : residents)
        {
            auto found = save.residents.find(npc.storyId);
            if (found == save.residents.end())
            {
                continue;
            }
            auto& entry = found->second;
            npc.home = SavedPosition(entry.home, npc.home);
            npc.destination = SavedPosition(entry.destination, npc.home);
            npc.SetPosition(SavedPosition(entry.position, npc.GetPosition()));
            npc.heading = SavedDirection(entry.heading);
            npc.health = entry.health;
            npc.SetVisible(npc.health > 0);
            npc.wealth = entry.wealth;
            npc.goods = entry.goods;
            npc.insight = entry.insight;
            npc.raidIndex = entry.raidIndex;
            npc.affinity = entry.affinity;
            npc.trust = entry.trust;
            npc.fear = entry.fear;
            npc.resentment = entry.resentment;
            npc.weaponTier = entry.weaponTier;
            npc.raidPhase = entry.raidPhase;
            npc.raidVillage = entry.raidVillage;
            npc.stolenTax = entry.stolenTax;
            npc.actionTimer = entry.actionTimer;
            npc.thinkTimer = entry.thinkTimer;
            npc.visitUntil = entry.visitUntil;
            npc.destinationVillage = entry.destinationVillage;
            npc.knownNews = std::move(entry.knownNews);
            if (entry.activity)
            {
                npc.activity = std::move(*entry.activity);
            }
            if (entry.homeVillage)
            {
                npc.homeVillage = *entry.homeVillage;
            }
            Vec2 remaining = npc.destination - npc.GetPosition();
            if (npc.health > 0 && !npc.staysAtHome && std::hypot(remaining.x, remaining.y) > .1f)
            {
                npc.route = map.FindPath(npc.GetPosition(), npc.destination);
            }
        }

        Vec2 position = save.player.position.value_or(LevelMap::Camp());
        position = SafeLoadPosition(position, world.region);
        player.SetPosition(position);
        camera = position;
        world.region = RegionAt(position);
        health = save.player.health;
        facing = SavedDirection(save.player.facing);
        player3D.ResetPose(facing);
        flow = map.Distances(position, 24);
        flowTimer = .25f;
        loadGrace = 3;
        autoSaveVillage = VillageAt(position);
        autoSaveSegment = world.segment;
        UpdateWorldVisuals(0);
    }
} // namespace tutorial
