#include "WorldCamera.h"
#include "stdafx.h"
#include "FirstLevel.h"
#include "BuildOptions.h"
#include "GameAudio.h"
#include "PerformanceProfiler.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cctype>
#include <cstring>

namespace tutorial
{
    namespace
    {
        constexpr float Pi = 3.14159265f;
        constexpr bool DebugVillageTeleportEnabled = build::DevTools;

        float Length(Vec2 value)
        {
            return std::sqrt(value.x * value.x + value.y * value.y);
        }

        Vec2 Unit(Vec2 value)
        {
            float length = Length(value);
            return length > .001f ? value * (1 / length) : Vec2();
        }

        ModelKind ItemModel(ItemKind kind)
        {
            switch (kind)
            {
            case ItemKind::Potion:
                return ModelKind::Potion;
            case ItemKind::Weapon:
                return ModelKind::Weapon;
            case ItemKind::Armor:
                return ModelKind::Armor;
            default:
                return ModelKind::Coin;
            }
        }
    } // namespace

    void FirstLevel::Reset()
    {
        ResetSession();
        ChangeScreen(Screen::Intro);
    }

    void FirstLevel::ResetSession(std::optional<std::uint32_t> seed)
    {
        auto loadStart = PerformanceProfiler::Clock::now(); // whole world (re)build, for loading time
        chestState.clear(); // a new world starts with every chest closed; RestoreSave reapplies saved ones
        chests.clear();
        chestRegions.clear();
        chestOpened.clear();
        waystones.clear();
        questBoards.clear();
        travelOpen = false;
        shopMerchant.clear();
        treasuries.clear();
        treasuryOpen = playerRaidVillage = -1;
        raidAlarm = false;
        progress = RpgProgress();
        time = 0;
        allocatedPoint = false;
        auto now = std::chrono::high_resolution_clock::now().time_since_epoch().count();
        random.seed(seed.value_or(hasFixedWorldSeed ? fixedWorldSeed : static_cast<std::uint32_t>(now)));
        GenerateMap(seed ? *seed : hasFixedWorldSeed ? fixedWorldSeed : random());
        InitializeWorld();
        InitializeActions();
        musicVillage = musicRoadX = musicRoadY = -1;
        recentCombat = combatMusicHold = loadGrace = 0;
        autoSavePending = false;
        autoSaveVillage = VillageAt(player.GetPosition());
        autoSaveSegment = world.segment;
        saveIndicator = 0;
        std::fill(explored.begin(), explored.end(), 0);
        exploredDirty = mapTextureDirty = true;
        mapOpen = false;
        PerformanceProfiler::Get().WorldEvent(
            "{\"event\":\"session_world_load\",\"visuals\":" +
            std::string(worldSet.ready ? "true" : "false") + ",\"cpu_ms\":" +
            std::to_string(
                std::chrono::duration<double, std::milli>(PerformanceProfiler::Clock::now() - loadStart)
                    .count()) +
            "}");
    }

    void FirstLevel::GenerateMap(std::uint32_t seed)
    {
        ProfileScope profileScope(PerfStage::MapGeneration);
        map.Generate(seed);
        player.ResetState(LevelMap::Camp());
        CreateActors();
        camera = player.GetPosition();
        deathTime = -1;
        health = progress.MaxHealth();
        enemies.clear();
        loot.clear();
        effects.clear();
        hitFx.clear();
        damageNumbers.clear();
        dodgeProtection = 0;
        hurtVignetteTime = 0;
        shakeTime = 0;
        swingStop = 0;
        playerReaction = {};
        playerHitPending = false;
        slashPending = false;
        attackCooldown = dash = dashCooldown = invulnerable = flowTimer = 0;
        playerAttack = AttackAnimation();
        facing = {1, 0};
        player3D.ResetPose(facing);
        ClearInput();

        const auto& cells = map.SpawnCells();
        for (Vec2 cell : cells)
        {
            bool separated = true;
            for (const auto& other : enemies)
            {
                if (Length(other.home - cell) < 3.5f)
                {
                    separated = false;
                }
            }

            if (!separated)
            {
                continue;
            }

            Enemy enemy;
            enemy.home = cell;
            enemy.kind = static_cast<int>(enemies.size()) % 3;
            Respawn(enemy);
            enemies.push_back(enemy);
            if (enemies.size() == 280) // about the same density as 100 on the first, 4x smaller map
            {
                break;
            }
        }

        // A starter cache makes equipment and pickup immediately discoverable.
        loot.push_back({RiverfordPlace({10.5f, 16.5f}), ItemKind::Weapon, 1, 600});
        loot.push_back({RiverfordPlace({10.5f, 17.5f}), ItemKind::Armor, 2, 600});
        loot.push_back({RiverfordPlace({11.5f, 16.5f}), ItemKind::Potion, 1, 600});
        flow = map.Distances(player.GetPosition(), 24);
        Notify(L"새 사냥터가 열렸습니다. 야영지의 검과 물약을 E로 주워 보세요.");
    }

    void FirstLevel::CreateActors()
    {
        scenery.clear();
        for (int y = 0; y < LevelMap::Height; ++y)
        {
            for (int x = 0; x < LevelMap::Width; ++x)
            {
                Vec2 position(x + .5f, y + .5f);
                Ground tile = map.At(x, y);
                if (tile == Ground::Tree || tile == Ground::Rock)
                {
                    scenery.emplace_back(position, tile);
                }
            }
        }
        // Index scenery by 16-tile cells so drawing only looks at the cells around the camera.
        sceneryCells.assign(SceneryColumns * SceneryRows, {});
        for (int i = 0; i < int(scenery.size()); ++i)
        {
            Vec2 p = scenery[i].GetPosition();
            sceneryCells[(int(p.y) / SceneryCell) * SceneryColumns + int(p.x) / SceneryCell].push_back(i);
        }
        shelter.ResetState(RiverfordPlace({6.5f, 14.5f}));
        campfire.ResetState(RiverfordPlace({10.5f, 18.5f}));
        keeper.ResetState(RiverfordPlace({7.5f, 16.5f}));
        // The herb marker and the relic lookout stand beside the road from Riverford toward Pinewatch,
        // 20 and 36 tiles out, as they did on the first map.
        herbSite.ResetState(RoadPaths()[0].At(20));
        relicSite.ResetState(RoadPaths()[0].At(36));
        background.ResetState({});
        hud.ResetState({});
    }

    void FirstLevel::VisitActors(const ActorVisitor& visitor)
    {
        for (Actor* actor :
             {&background, &player, &shelter, &campfire, &keeper, &hud, &statusFrame, &actionBar})
        {
            visitor(*actor);
        }
        for (auto& actor : actionButtons)
        {
            visitor(actor);
        }
        for (auto& actor : statButtons)
        {
            visitor(actor);
        }
        for (auto& actor : inventoryButtons)
        {
            visitor(actor);
        }
        for (auto& actor : residents)
        {
            visitor(actor);
        }
        for (auto& actor : villageBuildings)
        {
            visitor(actor);
        }
        worldSet.VisitDecorationActors(visitor);
        visitor(herbSite);
        visitor(relicSite);
        for (auto& actor : scenery)
        {
            visitor(actor);
        }
        for (auto& actor : enemies)
        {
            visitor(actor);
        }
        for (auto& actor : loot)
        {
            visitor(actor);
        }
        for (auto& actor : damageNumbers)
        {
            visitor(actor);
        }
        for (auto& actor : hitFx)
        {
            visitor(actor);
        }
        for (auto& actor : effects)
        {
            visitor(actor);
        }
    }

    Actor* FirstLevel::FindActor(ActorId id)
    {
        if (player.GetId() == id)
        {
            return &player;
        }
        for (auto& npc : residents)
        {
            if (npc.GetId() == id)
            {
                return &npc;
            }
        }
        for (auto& enemy : enemies)
        {
            if (enemy.GetId() == id)
            {
                return &enemy;
            }
        }
        Actor* result = nullptr;
        VisitActors(
            [&](Actor& actor)
            {
                if (actor.GetId() == id && !actor.IsDestroyed())
                {
                    result = &actor;
                }
            });
        return result;
    }

    void FirstLevel::Respawn(Enemy& enemy)
    {
        if (enemy.hasSpawned)
        {
            bool found = false;
            const auto& candidates = map.SpawnCells();
            for (int attempt = 0; attempt < 256 && !candidates.empty(); ++attempt)
            {
                Vec2 candidate = candidates[random() % candidates.size()];
                if (Length(candidate - enemy.home) < 8 || Length(candidate - enemy.firstSpawn) < 8 ||
                    Length(candidate - enemy.GetPosition()) < 8 ||
                    Length(candidate - player.GetPosition()) < 12)
                {
                    continue;
                }
                bool occupied = false;
                for (const auto& other : enemies)
                {
                    if (&other != &enemy && other.health > 0 && Length(candidate - other.GetPosition()) < 3)
                    {
                        occupied = true;
                        break;
                    }
                }
                if (occupied)
                {
                    continue;
                }
                enemy.home = candidate;
                found = true;
                break;
            }
            if (!found)
            {
                enemy.respawn = 2;
                return;
            }
        }
        else
        {
            enemy.firstSpawn = enemy.home;
            enemy.hasSpawned = true;
        }
        enemy.SetPosition(enemy.home);
        enemy.SetVisible(true);
        SetEnemyStrength(enemy);
        enemy.deathElapsed = -1;
        enemy.windup = enemy.respawn = 0;
        enemy.reaction = {};
        enemy.cooldown = 1;
    }

    void FirstLevel::ClearInput()
    {
        PointerLeave();
        for (bool& key : keys)
        {
            key = false;
        }
        moving = false;
    }

    void FirstLevel::ChangeScreen(Screen next)
    {
        auto menu = [](Screen value)
        {
            return value == Screen::Pause || value == Screen::Settings || value == Screen::Inventory ||
                   value == Screen::Stats || value == Screen::SaveSlots || value == Screen::Confirm;
        };
        if (next != screen)
        {
            if (menu(screen))
            {
                GameAudio().Play("ui_close");
            }
            if (menu(next))
            {
                GameAudio().Play("ui_open");
            }
        }
        Screen screenBefore = screen;
        screen = next;
        if (next == Screen::Intro || next == Screen::Play)
        {
            sessionActive = next == Screen::Play;
        }
        menuFeedback.clear();
        menuRow = 0;
        if (next == Screen::Intro)
        {
            if (!menu(screenBefore) && screenBefore != Screen::Intro)
            {
                titleSince = menuClock;
            }
            RefreshSaveSlots();
            menuRow = NewestSaveSlot() ? 0 : 1;
        }
        ClearInput();
    }

    void FirstLevel::Notify(const std::wstring& message)
    {
        notice = message;
        noticeTimer = 5;
        GameAudio().Play("notify");
    }

    Vec2 FirstLevel::Project(Vec2 position, float elevation) const
    {
        Vec2 relative = position - ViewCamera();
        return {640 + (relative.x - relative.y) * 39, 365 + (relative.x + relative.y) * 19.5f - elevation};
    }

    bool FirstLevel::ClearLine(Vec2 from, Vec2 to) const
    {
        int samples = (std::max)(1, int(Length(to - from) / .12f) + 1);
        for (int i = 0; i <= samples; ++i)
        {
            if (!map.CanStand(from + (to - from) * (float(i) / samples)))
            {
                return false;
            }
        }
        return true;
    }

    void FirstLevel::Attack()
    {
        if (health <= 0 || !player.IsActive() || screen != Screen::Play || attackCooldown > 0 || dash > 0 ||
            playerAttack.active || playerReaction.IsStopped() || !pointerValid)
        {
            return;
        }

        // Invert Project's ground-plane axes; camera offset cancels against the player's screen position.
        Vec2 offset = pointer - Project(player.GetPosition());
        Vec2 direction = Unit({offset.x / 39 + offset.y / 19.5f, offset.y / 19.5f - offset.x / 39});
        if (Length(direction) > .001f)
        {
            facing = direction;
        }
        attackCooldown = progress.AttackInterval();
        playerAttack.Start(AttackWeapon::Sword, (std::min)(.4f, progress.AttackInterval()));
        slashPending = true;
        GameAudio().Play("sword_swing");
    }

    void FirstLevel::ResolvePlayerAttack()
    {
        if (!player.IsActive() || health <= 0)
        {
            return;
        }
        swingStop = 0;
        AttackResident();
        std::vector<std::ptrdiff_t> struck;

        for (auto& enemy : enemies)
        {
            Vec2 difference = enemy.GetPosition() - player.GetPosition();
            float dot = difference.x * facing.x + difference.y * facing.y;
            if (!enemy.IsActive() || enemy.health <= 0 ||
                Length(difference) >= (IsBoss(enemy.kind) ? 3.1f : 1.9f) || dot < -.15f ||
                !ClearLine(player.GetPosition(), enemy.GetPosition()))
            {
                continue;
            }

            // The shadow lord's blade sometimes strikes twice as hard.
            const bool critical = progress.Wears(ItemKind::Weapon, 1) && random() % 5 == 0;
            StrikeEnemy(enemy, progress.AttackPower() * (critical ? 2 : 1), critical);
            struck.push_back(&enemy - enemies.data());
        }
        if (progress.Wears(ItemKind::Weapon, 2)) // the ember axe bursts among those standing close
        {
            const std::vector<std::ptrdiff_t> direct = struck;
            for (std::ptrdiff_t index : direct)
            {
                const Vec2 centre = enemies[index].GetPosition();
                AddHitFx("defeat_dust", centre, .35f, {1, 0}, 0xff9a3c);
                AddHitFx("hit_flash", centre, .6f, {1, 0}, 0xffb050);
                for (auto& enemy : enemies)
                {
                    const std::ptrdiff_t at = &enemy - enemies.data();
                    if (!enemy.IsActive() || enemy.health <= 0 ||
                        Length(enemy.GetPosition() - centre) > 2.4f ||
                        std::find(struck.begin(), struck.end(), at) != struck.end() ||
                        !ClearLine(centre, enemy.GetPosition()))
                    {
                        continue;
                    }
                    struck.push_back(at);
                    StrikeEnemy(enemy, (std::max)(1, progress.AttackPower() * 35 / 100), false);
                }
            }
        }
        if (swingStop > 0)
        {
            playerReaction.Stop(swingStop);
            ShakeCamera(swingStop > .05f ? 3.f : 2.f, .08f);
        }
    }

    void FirstLevel::StrikeEnemy(Enemy& enemy, int damage, bool critical)
    {
        damage = (std::min)(enemy.health, damage);
        enemy.health -= damage;
        PlayWorldSound("hit_flesh", enemy.GetPosition());
        recentCombat = 4.f;
        PlayerLandedHit(enemy.reaction,
                        enemy.health <= 0,
                        IsBoss(enemy.kind) ? 0.f
                        : enemy.kind == 2  ? .5f
                                           : 1.f);
        AddEnemyImpact(enemy);
        AddDamageNumber(enemy,
                        critical || enemy.health <= 0 ? DamageKind::Critical : DamageKind::Normal,
                        damage,
                        EnemyEffectHeight(enemy.kind));
        if (progress.Wears(ItemKind::Weapon, 0)) // the slime king's sceptre drinks the damage
        {
            const int healed = (std::min)(progress.MaxHealth() - health, (std::max)(1, damage * 6 / 100));
            if (healed > 0)
            {
                health += healed;
                AddDamageNumber(player, DamageKind::Heal, healed, 87);
            }
        }
        if (enemy.health <= 0)
        {
            Defeat(enemy);
        }
    }

    void FirstLevel::UpdateLegendArmor(float dt)
    {
        if (!progress.Wears(ItemKind::Armor, 0) || health <= 0 || health >= progress.MaxHealth())
        {
            legendHealing = 0;
            return;
        }
        legendHealing += dt * progress.MaxHealth() * .006f;
        const int whole = int(legendHealing);
        legendHealing -= whole;
        health = (std::min)(progress.MaxHealth(), health + whole);
    }

    // Development only: puts on the next set so that every look can be checked in the game.
    void FirstLevel::DebugNextEquipment()
    {
        static int next = 0;
        constexpr int Ordinary = EquipmentItem::Variants * (EquipmentItem::LegendTier - 1);
        const int set = next++ % (Ordinary + EquipmentItem::LegendVariants);
        for (ItemKind kind : {ItemKind::Weapon, ItemKind::Armor})
        {
            // The legendary sets come first.
            progress.equipped[kind == ItemKind::Weapon ? 0 : 1] =
                set < EquipmentItem::LegendVariants
                    ? EquipmentItem::Legend(kind, set)
                    : EquipmentItem::Create(
                          kind,
                          (set - EquipmentItem::LegendVariants) % (EquipmentItem::LegendTier - 1) + 1,
                          unsigned((set - EquipmentItem::LegendVariants) / (EquipmentItem::LegendTier - 1)));
        }
        health = (std::min)(health, progress.MaxHealth());
        Notify(L"디버그: " + progress.equipped[0].Name() + L" / " + progress.equipped[1].Name());
    }

    void FirstLevel::Defeat(Enemy& enemy)
    {
        enemy.health = 0;
        PlayWorldSound("enemy_defeat", enemy.GetPosition());
        enemy.deathElapsed = 0;
        enemy.SetVisible(
            enemy.reaction.IsStopped() ||
            (!legacyRendering && worldSet.EnemyMeshEnabled(enemy.kind) && MonsterDeathSeconds > 0));
        enemy.windup = 0;
        enemy.respawn = MonsterRespawnSeconds;
        ++progress.kills;
        RegionQuestKill(enemy.GetPosition());
        int experience = MonsterExperience(enemy.kind, enemy.level);
        bool levelUp = progress.GainExperience(experience);
        effects.push_back({enemy.GetPosition(),
                           L"경험치 +" + std::to_wstring(experience),
                           0x95dab4,
                           1.5f,
                           EnemyEffectHeight(enemy.kind) - 18});
        loot.push_back({enemy.GetPosition(), ItemKind::Coin, MonsterCoins(enemy.kind, enemy.level)});

        if (progress.kills % 3 == 0)
        {
            loot.push_back({enemy.GetPosition(), ItemKind::Potion, 1});
        }
        // Equipment drops are rarer now that shops sell it; coins buy the rest.
        if (progress.kills % 8 == 0)
        {
            loot.push_back({enemy.GetPosition(), ItemKind::Weapon, 1 + enemy.level / 3});
        }
        if (progress.kills % 12 == 0)
        {
            loot.push_back({enemy.GetPosition(), ItemKind::Armor, 1 + enemy.level / 3});
        }

        if (levelUp)
        {
            autoSavePending = true;
            GameAudio().Play("level_up");
            health = progress.MaxHealth();
            effects.push_back({player.GetPosition(), L"레벨 상승", 0xffe29b, 2});
            Notify(L"레벨 " + std::to_wstring(progress.level) +
                   L"! 체력이 회복되었습니다. C를 열어 능력치 포인트를 배분하세요.");
        }
        if (IsBoss(enemy.kind))
        {
            BossDefeated(enemy);
        }
    }

    void FirstLevel::UsePotion()
    {
        if (!player.IsActive())
        {
            return;
        }

        if (progress.potions <= 0)
        {
            Notify(L"물약이 없습니다. 몬스터의 전리품을 확인하세요.");
            return;
        }
        if (health >= progress.MaxHealth())
        {
            Notify(L"체력이 가득 차 있어 물약을 사용하지 않았습니다.");
            return;
        }

        --progress.potions;
        GameAudio().Play("potion_use");
        int recovered = (std::min)(progress.MaxHealth() - health, progress.MaxHealth() / 2);
        health += recovered;
        AddDamageNumber(player, DamageKind::Heal, recovered, 87);
    }

    void FirstLevel::Interact()
    {
        if (!player.IsActive())
        {
            return;
        }

        if (WorldInteract())
        {
            return;
        }
        auto reachable = [this](const Loot& item)
        {
            return item.IsActive() && Length(item.GetPosition() - player.GetPosition()) <= 1.8f &&
                   ClearLine(player.GetPosition(), item.GetPosition());
        };
        // Loot within reach comes first, so drops next to a chest, waystone or quest board can be
        // picked up; with nothing to pick up, E reaches those objects instead.
        bool lootInReach = std::any_of(loot.begin(), loot.end(), reachable);
        if (!lootInReach &&
            (OpenNearbyChest() || TravelInteract() || RegionQuestInteract() || TreasuryInteract()))
        {
            return;
        }
        int picked = 0;
        bool bagFull = false;
        for (auto& item : loot)
        {
            if (!reachable(item))
            {
                continue;
            }

            if ((item.kind == ItemKind::Weapon || item.kind == ItemKind::Armor) &&
                !progress.Store(item.equipment))
            {
                bagFull = true;
                continue;
            }
            item.Destroy();
            ++picked;
            GameAudio().Play(item.kind == ItemKind::Coin     ? "pickup_coin"
                             : item.kind == ItemKind::Potion ? "pickup_item"
                                                             : "pickup_weapon");
            if (item.kind == ItemKind::Coin)
            {
                progress.coins += item.value;
            }
            else if (item.kind == ItemKind::Potion)
            {
                progress.potions += item.value;
            }
        }

        // Only equipment that did not fit was in reach: let E still use the object beside it.
        if (picked == 0 && bagFull &&
            (OpenNearbyChest() || TravelInteract() || RegionQuestInteract() || TreasuryInteract()))
        {
            return;
        }
        if (bagFull)
        {
            GameAudio().Play("ui_error");
        }
        if (picked > 0)
        {
            Notify(L"전리품 " + std::to_wstring(picked) +
                   (bagFull ? L"개 획득. 가방이 가득 차 일부 장비를 남겼습니다."
                            : L"개 획득! I로 가방을 열어 장비를 직접 장착하세요."));
        }
        else if (bagFull)
        {
            Notify(L"가방이 가득 찼습니다. 장비는 바닥에 남아 있습니다.");
        }
        else if ((keeper.IsActive() && Length(player.GetPosition() - keeper.GetPosition()) < 2) ||
                 (campfire.IsActive() && Length(player.GetPosition() - campfire.GetPosition()) < 2))
        {
            health = progress.MaxHealth();
            Notify(L"관리인: 회복을 마쳤어요. 두 진영이 함께 지키는 이 야영지에서 쉬어 가세요.");
        }
        else if (!InspectBuildingEntrance())
        {
            Notify(L"빛나는 전리품 가까이에서 E를 누르세요. 야영지에서는 무료로 회복할 수 있습니다.");
        }
    }

    void FirstLevel::PlayWorldSound(const char* event, Vec2 position) const
    {
        float distance = Length(position - camera);
        if (distance >= 18.f)
        {
            return;
        }
        float gain = std::clamp((18.f - distance) / 14.f, 0.f, 1.f);
        float pan = .6f * std::clamp((Project(position).x - 640.f) / 640.f, -1.f, 1.f);
        GameAudio().Play(event, gain, pan);
    }

    void FirstLevel::PlayFootstep() const
    {
        Vec2 position = player.GetPosition();
        auto ground = map.At(int(position.x), int(position.y));
        const char* event = "step_grass";
        if (ground == Ground::Bridge || worldSet.IsDockLanding(position))
        {
            event = "step_wood";
        }
        else if (ground == Ground::Path)
        {
            event = VillageAt(position) >= 0 ? "step_stone" : "step_dirt";
        }
        GameAudio().Play(event);
    }

    bool FirstLevel::InspectBuildingEntrance()
    {
        size_t nearest = villageBuildings.size();
        float distance = 1.8f;
        for (size_t i = 0; i < villageBuildings.size(); ++i)
        {
            Vec2 entrance;
            if (!worldSet.HouseEntrance(i, entrance))
            {
                continue;
            }
            float candidate = Length(entrance - player.GetPosition());
            if (candidate < distance && ClearLine(player.GetPosition(), entrance))
            {
                nearest = i;
                distance = candidate;
            }
        }
        if (nearest == villageBuildings.size())
        {
            return false;
        }
        GameAudio().Play("door");
        Notify(villageBuildings[nearest].GetName() + L" 입구입니다.");
        return true;
    }

    void FirstLevel::DebugTeleportToVillage(int index)
    {
        if (index < 0 || index >= int(VillageDefinitions().size()))
        {
            return;
        }
        const auto& village = VillageDefinitions()[index];
        DebugTeleport(village.centre,
                      12,
                      index,
                      -1,
                      static_cast<unsigned char>('1' + index),
                      village.name,
                      village.id);
    }

    void FirstLevel::DebugTeleportToRegion(int index)
    {
        static const unsigned char RegionKeys[] = {'!', '@', '#', '$'};
        if (index < 0 || index >= int(RegionDefinitions().size()) || index >= 4)
        {
            return;
        }
        const auto& region = RegionDefinitions()[index];
        DebugTeleport(region.centre, 24, -1, index, RegionKeys[index], region.name, region.id);
    }

    void FirstLevel::DebugTeleport(Vec2 centre,
                                   int range,
                                   int village,
                                   int region,
                                   unsigned char key,
                                   const std::wstring& name,
                                   const std::string& id)
    {
        auto connected = map.Distances(LevelMap::Camp());
        Vec2 destination;
        float nearest = 1e12f;
        for (int y = int(centre.y) - range; y <= int(centre.y) + range; ++y)
        {
            for (int x = int(centre.x) - range; x <= int(centre.x) + range; ++x)
            {
                Vec2 candidate(x + .5f, y + .5f);
                if (x < 0 || y < 0 || x >= LevelMap::Width || y >= LevelMap::Height ||
                    connected[y * LevelMap::Width + x] < 0 || !map.CanStand(candidate) ||
                    (village >= 0 && VillageAt(candidate) != village) ||
                    (region >= 0 && OuterRegionAt(candidate) != region))
                {
                    continue;
                }
                bool occupied =
                    std::any_of(residents.begin(),
                                residents.end(),
                                [&](const Resident& npc)
                                {
                                    return npc.health > 0 && Length(npc.GetPosition() - candidate) < .8f;
                                });
                float distance = Length(candidate - centre);
                if (!occupied && distance < nearest)
                {
                    destination = candidate;
                    nearest = distance;
                }
            }
        }
        if (nearest == 1e12f)
        {
            Notify(L"디버그 순간이동: " + name + L" 근처에 안전한 도착 위치가 없습니다.");
            return;
        }
        ArriveAt(destination);
        keys[key] = true; // Consume keyboard repeat until this key is released.
        Notify(L"디버그 순간이동: " + name);
        PerformanceProfiler::Get().WorldEvent("{\"event\":\"debug_teleport\",\"place\":\"" + id + "\"}");
    }

    void FirstLevel::ArriveAt(Vec2 destination)
    {
        player.SetPosition(destination);
        camera = destination;
        shakeTime = 0;
        playerReaction = {};
        playerHitPending = false;
        dodgeProtection = 0;
        dash = 0;
        slashPending = false;
        playerAttack = AttackAnimation();
        player3D.ResetPose(facing);
        flow = map.Distances(destination, 24);
        flowTimer = .25f;
        world.region = RegionAt(destination);
        ClearInput();
        UpdateWorldVisuals(0);
        MarkExplored();
    }

    void FirstLevel::KeyDown(unsigned char raw)
    {
        unsigned char key = static_cast<unsigned char>(std::tolower(raw));
        if (keys[key])
        {
            return;
        }
        keys[key] = true;
        if (key == 'n')
        {
            ToggleAudioMute();
            return;
        }
        if (opening.Playing())
        {
            if (key == 27 || key == 13 || key == ' ')
            {
                opening.Stop();
                titleSince = menuClock;
            }
            return;
        }
        if (cutscene.kind != 0 && screen == Screen::Play)
        {
            if (key == 27 || key == 13 || key == ' ')
            {
                EndCutscene();
                keys[key] = true; // Do not let the skip key also act in the world.
            }
            return;
        }
        if (screen == Screen::Settings)
        {
            SettingsKey(key);
            return;
        }
        if (HasSaveMenu())
        {
            MenuKey(key);
            return;
        }
        if (travelOpen && screen == Screen::Play && health > 0)
        {
            TravelKey(key);
            return;
        }
        if (!shopMerchant.empty() && screen == Screen::Play && health > 0)
        {
            ShopKey(key);
            return;
        }
        if (treasuryOpen >= 0 && screen == Screen::Play && health > 0)
        {
            if (key == 27 || key == 'e')
            {
                CloseTreasury();
            }
            else if (key == 'r')
            {
                StartPlayerRaid(treasuryOpen);
            }
            return;
        }
        if (health <= 0)
        {
            return;
        }
        if (screen == Screen::Play)
        {
            if (key == 'p')
            {
                world.pkEnabled = !world.pkEnabled;
                Notify(world.pkEnabled ? L"주민 공격 켜짐: 사망과 약탈은 되돌릴 수 없습니다."
                                       : L"주민 공격 꺼짐");
                return;
            }
            if (key == 'm' || (key == 27 && mapOpen))
            {
                mapOpen = key == 'm' && !mapOpen;
                GameAudio().Play(mapOpen ? "ui_open" : "ui_close");
                return;
            }
            if (key == 'b')
            {
                world.journalOpen = !world.journalOpen;
                GameAudio().Play(world.journalOpen ? "ui_open" : "ui_close");
                return;
            }
            if (!talkingTo.empty() && key >= '1' && key <= '4')
            {
                WorldChoice(key - '0');
                return;
            }
            if (DebugVillageTeleportEnabled && talkingTo.empty() && !world.journalOpen && key >= '1' &&
                key <= '5')
            {
                DebugTeleportToVillage(key - '1');
                return;
            }
            const bool debugKeys = DebugVillageTeleportEnabled && talkingTo.empty() && !world.journalOpen;
            if (debugKeys && key == '%') // Shift+5: raiders attack the nearest village's treasury
            {
                if (!StartTreasuryRaid(NearestVillage(player.GetPosition()), true))
                {
                    Notify(L"디버그: 지금은 금고 약탈을 시작할 수 없습니다.");
                }
                return;
            }
            if (debugKeys && key == '^') // Shift+6: settle a day's taxes on the next world step
            {
                world.taxDay = world.day - 1;
                Notify(L"디버그: 하루 세금 정산");
                return;
            }
            if (debugKeys && key == '&') // Shift+7: a field boss close by
            {
                if (!StartBoss(true))
                {
                    Notify(world.bossKind >= 0 ? L"디버그: 이미 보스가 있습니다."
                                               : L"디버그: 마을에서 더 떨어진 곳에서 눌러 주세요.");
                }
                return;
            }
            if (debugKeys && key == '*') // Shift+8: four world days pass (one monster growth step)
            {
                world.elapsed += 720;
                Notify(L"디버그: 나흘이 지났습니다.");
                return;
            }
            if (debugKeys && key == '(') // Shift+9: wear the next equipment set (replaces what is worn)
            {
                DebugNextEquipment();
                return;
            }
            static const char RegionKeys[] = "!@#$"; // Shift+1..4
            const char* regionKey = key != 0 ? std::strchr(RegionKeys, key) : nullptr;
            if (DebugVillageTeleportEnabled && talkingTo.empty() && !world.journalOpen && regionKey)
            {
                DebugTeleportToRegion(int(regionKey - RegionKeys));
                return;
            }
        }

        if (key == 27)
        {
            ActivateAction(UIAction::Rest);
            return;
        }
        if (key == 'c')
        {
            ActivateAction(UIAction::Stats);
            return;
        }
        if (key == 'i')
        {
            ActivateAction(UIAction::Inventory);
            return;
        }
        if (screen == Screen::Stats)
        {
            return;
        }
        if (screen == Screen::Inventory)
        {
            if (key == 'q')
            {
                ActivateAction(UIAction::Potion);
            }
            if (key == 127)
            {
                DropInventoryItem();
            }
            return;
        }
        if (key == 'e')
        {
            ActivateAction(UIAction::Pickup);
        }
        if (key == 'q')
        {
            ActivateAction(UIAction::Potion);
        }
        if (key == ' ')
        {
            ActivateAction(UIAction::Dodge);
        }
    }

    void FirstLevel::KeyUp(unsigned char key)
    {
        keys[static_cast<unsigned char>(std::tolower(key))] = false;
    }

    void FirstLevel::UpdateEnemies(float dt)
    {
        ProfileScope profileScope(PerfStage::EnemyAI);
        for (auto& enemy : enemies)
        {
            if (!enemy.IsActive())
            {
                continue;
            }
            float enemyDt = enemy.reaction.ActiveDelta(dt);
            if (enemyDt <= 0)
            {
                continue;
            }
            enemy.poseTime += enemyDt;
            bool pushed = enemy.reaction.knockbackTime > 0;
            if (pushed)
            {
                Vec2 next = map.Move(enemy.GetPosition(), enemy.reaction.AdvanceKnockback(enemyDt));
                if (VillageAt(next) < 0)
                {
                    enemy.SetPosition(next);
                }
            }
            if (enemy.health <= 0)
            {
                enemy.deathElapsed = enemy.deathElapsed < 0 ? 0 : enemy.deathElapsed + enemyDt;
                enemy.SetVisible(!legacyRendering && worldSet.EnemyMeshEnabled(enemy.kind) &&
                                 enemy.deathElapsed < MonsterDeathSeconds);
                enemy.respawn -= enemyDt;
                if (enemy.respawn <= 0)
                {
                    Respawn(enemy);
                }
                continue;
            }

            if (IsBoss(enemy.kind))
            {
                UpdateBossAttack(enemy, enemyDt);
                continue;
            }
            enemy.cooldown = (std::max)(0.f, enemy.cooldown - enemyDt);
            if (enemy.windup > 0)
            {
                enemy.windup -= enemyDt;
                if (enemy.windup <= 0)
                {
                    if (loadGrace <= 0 && health > 0 && player.IsActive() &&
                        VillageAt(player.GetPosition()) < 0 &&
                        Length(player.GetPosition() - enemy.aim) < 1.25f &&
                        ClearLine(enemy.GetPosition(), player.GetPosition()))
                    {
                        if (invulnerable <= 0)
                        {
                            int damage = progress.DamageTaken(MonsterDamage(enemy.kind, enemy.level) -
                                                              progress.Defense());
                            damage = (std::min)(damage, health);
                            health -= damage;
                            PlayerTookHit(enemy.GetPosition());
                            GameAudio().Play("player_hurt");
                            recentCombat = 4.f;
                            invulnerable = .55f;
                            AddDamageNumber(player, DamageKind::Player, damage, 87);
                        }
                        else if (dodgeProtection > 0)
                        {
                            AddDamageNumber(player, DamageKind::Dodge, 0, 87);
                        }
                    }
                    enemy.cooldown = 1.25f;
                }
                continue;
            }

            float distance = Length(player.GetPosition() - enemy.GetPosition());
            // Safe camp: enemies neither pursue nor begin attacks inside its boundary.
            if (pushed || loadGrace > 0 || health <= 0 || !player.IsActive() ||
                VillageAt(player.GetPosition()) >= 0 || distance > 9)
            {
                continue;
            }
            if (distance < 1.1f && enemy.cooldown <= 0 &&
                ClearLine(enemy.GetPosition(), player.GetPosition()))
            {
                enemy.aim = player.GetPosition();
                enemy.windup = EnemyWindupSeconds;
                continue;
            }
            if (distance < .9f)
            {
                continue;
            }

            ChasePlayer(enemy, enemy.speed, enemyDt);
        }
    }

    // One step toward the hero, around obstacles with the flow field.
    void FirstLevel::ChasePlayer(Enemy& enemy, float speed, float dt)
    {
        constexpr int dx[] = {1, -1, 0, 0};
        constexpr int dy[] = {0, 0, 1, -1};
        Vec2 destination = player.GetPosition();
        if (!ClearLine(enemy.GetPosition(), player.GetPosition()))
        {
            int x = int(enemy.GetPosition().x);
            int y = int(enemy.GetPosition().y);
            if (!map.Walkable(x, y))
            {
                return;
            }
            int best = flow[y * LevelMap::Width + x];
            destination = enemy.GetPosition();
            for (int i = 0; i < 4; ++i)
            {
                int nx = x + dx[i];
                int ny = y + dy[i];
                if (!map.Walkable(nx, ny))
                {
                    continue;
                }
                int value = flow[ny * LevelMap::Width + nx];
                if (value >= 0 && (best < 0 || value < best))
                {
                    destination = {nx + .5f, ny + .5f};
                    best = value;
                }
            }
            Vec2 centre(x + .5f, y + .5f);
            if (!ClearLine(enemy.GetPosition(), destination))
            {
                destination = centre;
            }
        }

        Vec2 delta = destination - enemy.GetPosition();
        float step = (std::min)(Length(delta), speed * dt);
        Vec2 next = map.Move(enemy.GetPosition(), Unit(delta) * step);
        if (VillageAt(next) < 0)
        {
            enemy.SetPosition(next);
        }
    }

    FirstLevel::Threats FirstLevel::PlayerThreats() const
    {
        Threats threats;
        threats.danger = health * 4 <= progress.MaxHealth();
        auto position = player.GetPosition();
        bool inSafeVillage = VillageAt(position) >= 0;
        for (const auto& enemy : enemies)
        {
            if (!enemy.IsActive() || enemy.health <= 0)
            {
                continue;
            }
            Vec2 delta = enemy.GetPosition() - position;
            float distance2 = delta.x * delta.x + delta.y * delta.y;
            threats.targeted |= !inSafeVillage && distance2 <= 81.f;
            threats.danger |=
                (enemy.kind == 2 && distance2 <= 196.f) || (IsBoss(enemy.kind) && distance2 <= 484.f);
        }
        for (const auto& npc : residents)
        {
            if (!npc.IsActive() || npc.health <= 0 || npc.job != Profession::Raider)
            {
                continue;
            }
            Vec2 delta = npc.GetPosition() - position;
            float distance2 = delta.x * delta.x + delta.y * delta.y;
            threats.targeted |= npc.attack.active && npc.attackTarget == player.GetId();
            threats.danger |= distance2 <= 100.f;
        }
        threats.targeted = threats.targeted && health > 0 && loadGrace <= 0;
        return threats;
    }

    bool FirstLevel::InCombat() const
    {
        return recentCombat > 0 || PlayerThreats().targeted;
    }

    void FirstLevel::UpdateAudioMusic(float dt, bool immediate)
    {
        if (!sessionActive)
        {
            GameAudio().SetMusic("title", false, immediate);
            return;
        }
        bool ducked = Paused() || screen == Screen::Inventory;
        auto threats = PlayerThreats();
        if (threats.targeted || recentCombat > 0)
        {
            combatMusicHold = 6.f;
        }
        else if (!Paused())
        {
            combatMusicHold = (std::max)(0.f, combatMusicHold - dt);
        }

        auto position = player.GetPosition();
        if (musicVillage < 0 || Length(position - VillageDefinitions()[musicVillage].centre) > 26.f)
        {
            musicVillage = VillageAt(position, 22.f);
        }
        if (combatMusicHold > 0)
        {
            GameAudio().SetMusic("combat", ducked, immediate);
            return;
        }
        if (threats.danger && loadGrace <= 0)
        {
            GameAudio().SetMusic("danger", ducked, immediate);
            return;
        }
        if (musicVillage >= 0)
        {
            static const char* const villageMusic[] = {"village_riverford",
                                                       "village_pinewatch",
                                                       "village_amberfield",
                                                       "village_mistharbor",
                                                       "village_emberhollow"};
            GameAudio().SetMusic(villageMusic[musicVillage], ducked, immediate);
            return;
        }

        int x = int(position.x), y = int(position.y);
        if (x != musicRoadX || y != musicRoadY)
        {
            musicRoadX = x;
            musicRoadY = y;
            musicNearRoad = false;
            for (int dy = -12; dy <= 12 && !musicNearRoad; ++dy)
            {
                for (int dx = -12; dx <= 12; ++dx)
                {
                    if (dx * dx + dy * dy > 144)
                    {
                        continue;
                    }
                    auto ground = map.At(x + dx, y + dy);
                    if (ground == Ground::Path || ground == Ground::Bridge)
                    {
                        musicNearRoad = true;
                        break;
                    }
                }
            }
        }
        GameAudio().SetMusic(musicNearRoad ? "field_day" : "field_quiet", ducked, immediate);
    }

    void FirstLevel::Update(float dt)
    {
        ProfileScope profileScope(PerfStage::Update);
        saveIndicator = (std::max)(0.f, saveIndicator - dt);
        UpdateTitle(dt);
        if (!sessionActive || Paused())
        {
            return;
        }
        int healthBefore = health;
        Vec2 positionBefore = player.GetPosition();
        bool dashBefore = dash > 0;
        recentCombat = (std::max)(0.f, recentCombat - dt);
        UpdateHitFx(dt);
        UpdateDamageNumbers(dt);
        shakeTime = (std::max)(0.f, shakeTime - dt);
        playerReaction.BeginFrame(dt);
        for (auto& enemy : enemies)
        {
            enemy.reaction.BeginFrame(dt);
        }
        for (auto& npc : residents)
        {
            npc.reaction.BeginFrame(dt);
        }
        UpdateWorld(dt);
        SyncStoryVillage(true);
        if (!talkingTo.empty())
        {
            auto* npc = ResidentById(talkingTo);
            if (!npc || npc->health <= 0 || Length(npc->GetPosition() - player.GetPosition()) > 3)
            {
                talkingTo.clear();
            }
        }
        float previousTime = time;
        time += dt;
        // Permanent terrain and residents do not have expiring lifetimes.
        for (auto& item : loot)
        {
            item.AdvanceLifetime(dt);
        }
        for (auto& effect : effects)
        {
            effect.AdvanceLifetime(dt);
        }
        float playerDt = playerReaction.ActiveDelta(dt);
        attackCooldown = (std::max)(0.f, attackCooldown - playerDt);
        dashCooldown = (std::max)(0.f, dashCooldown - dt);
        bool strike = playerAttack.Advance(playerDt);
        if (slashPending && playerAttack.elapsed >= .08f)
        {
            slashPending = false;
            const auto& weapon = progress.equipped[0];
            const unsigned trails[] = {0xd9a8ff, 0x7fe8ff, 0xff9a3c};
            AddHitFx("slash_trail",
                     player.GetPosition() + facing * .55f,
                     1.08f,
                     facing,
                     weapon.Legendary() ? trails[weapon.variant] : 0xffffff);
        }
        if (strike)
        {
            ResolvePlayerAttack();
        }
        invulnerable = (std::max)(0.f, invulnerable - dt);
        dodgeProtection = (std::max)(0.f, dodgeProtection - dt);
        noticeTimer = (std::max)(0.f, noticeTimer - dt);
        UpdateLegendArmor(dt);
        // The shop uses W/A/S/D to choose goods, so the hero stands still while it is open.
        bool walk = screen == Screen::Play && shopMerchant.empty();
        float sx = walk ? float(keys['d']) - float(keys['a']) : 0;
        float sy = walk ? float(keys['s']) - float(keys['w']) : 0;
        Vec2 direction = Unit({sx + sy * 2, sy * 2 - sx});
        float walkScale = 1;
        if (cutscene.kind != 0)
        {
            direction = CutsceneStep(dt, walkScale);
        }
        float motionDt = playerReaction.ActiveDelta(dt);
        bool pushed = playerReaction.knockbackTime > 0;
        if (pushed && motionDt > 0)
        {
            player.SetPosition(map.Move(player.GetPosition(), playerReaction.AdvanceKnockback(motionDt)));
        }
        moving = health > 0 && player.IsActive() && !pushed && motionDt > 0 && Length(direction) > .1f;

        if (health > 0 && player.IsActive() && dash > 0 && motionDt > 0)
        {
            player.SetPosition(map.Move(player.GetPosition(), dashDirection * (12 * motionDt)));
            dash = (std::max)(0.f, dash - motionDt);
        }
        else if (moving)
        {
            if (!playerAttack.active)
            {
                facing = direction;
            }
            player.SetPosition(map.Move(player.GetPosition(),
                                        direction * (progress.MoveSpeed() * motionDt * walkScale *
                                                     (playerAttack.active ? .5f : 1.f))));
        }

        camera = camera + (player.GetPosition() - camera) * (1 - std::exp(-6 * dt));
        MarkExplored();
        UpdateWaystones();
        UpdateShop();
        UpdateTreasuryPanel();
        UpdatePlayerRaid(dt);
        if (cutscene.kind != 0)
        {
            camera = CutsceneCamera();
        }
        flowTimer -= dt;
        if (flowTimer <= 0)
        {
            flow = map.Distances(player.GetPosition(), 24);
            flowTimer = .25f;
        }

        UpdateEnemies(dt);
        if (cutscene.kind == 0)
        {
            UpdateMonsterGrowth();
            UpdateBoss();
        }
        if (player.IsActive() && health <= 0)
        {
            moving = false;
            dash = 0;
            slashPending = false;
            playerAttack = AttackAnimation();
            ClearInput();
            travelOpen = false; // a fallen hero cannot fast-travel
            deathTime = deathTime < 0 ? 0 : deathTime + dt;
        }
        else
        {
            deathTime = -1;
        }
        float actualSpeed =
            !pushed && motionDt > 0 ? Length(player.GetPosition() - positionBefore) / motionDt : 0;
        playerHitPending |= health < healthBefore;
        // Sample the contact pose on the strike frame, then hold it until the hitstop expires.
        if (playerDt > 0)
        {
            player3D.Update(playerDt,
                            facing,
                            actualSpeed,
                            playerAttack.Phase(),
                            dashBefore || dash > 0,
                            playerHitPending,
                            health <= 0);
            playerHitPending = false;
        }
        if (moving && actualSpeed > .15f && health > 0 && !dashBefore && dash <= 0 && !playerAttack.active)
        {
            bool use3D = !legacyRendering && player3D.ready && player3D.visible;
            bool contact = use3D ? player3D.FootContact() : int(previousTime * 3) != int(time * 3);
            if (contact)
            {
                PlayFootstep();
            }
        }
        if (player.IsActive() && health <= 0 && deathTime >= PlayerDeathSeconds)
        {
            deathTime = -1;
            player3D.ResetPose(facing);
            health = progress.MaxHealth();
            player.SetPosition(LevelMap::Camp());
            camera = player.GetPosition();
            shakeTime = 0;
            playerReaction = {};
            playerHitPending = false;
            invulnerable = 2;
            dodgeProtection = 0;
            dash = 0;
            slashPending = false;
            playerAttack = AttackAnimation();
            ClearInput();
            Notify(L"야영지에서 회복했습니다. 경험치·장비·획득 아이템은 유지됩니다.");
        }

        UpdateWorldVisuals(dt);
        loadGrace = (std::max)(0.f, loadGrace - dt);
        SyncStoryVillage(true);
        loot.erase(std::remove_if(loot.begin(),
                                  loot.end(),
                                  [](const Loot& item)
                                  {
                                      return item.IsDestroyed();
                                  }),
                   loot.end());

        effects.erase(std::remove_if(effects.begin(),
                                     effects.end(),
                                     [](const Effect& effect)
                                     {
                                         return effect.IsDestroyed();
                                     }),
                      effects.end());
        UpdateAutoSave();
    }

    void FirstLevel::EffectQuad(TutorialRenderer& renderer,
                                Vec2 centre,
                                Vec2 size,
                                int material,
                                Color color,
                                float angle)
    {
        Vec2 x(std::cos(angle) * size.x, std::sin(angle) * size.x);
        Vec2 y(-std::sin(angle) * size.y, std::cos(angle) * size.y);
        renderer.MaterialQuad(centre - x - y,
                              centre + x - y,
                              centre + x + y,
                              centre - x + y,
                              color,
                              material,
                              {0, 0},
                              {1, 1});
    }

    void FirstLevel::Terrain(TutorialRenderer& renderer)
    {
        ProfileScope profileScope(PerfStage::Terrain);
        background.Render(renderer,
                          {},
                          [&]()
                          {
                              renderer.Rect(0, 0, 1280, 720, Color(0x162e35));
                          });
        if (!legacyRendering)
        {
            renderer.BeginWorld();
        }
        renderer.DrawStaticTerrain(
            std::uint64_t(map.Seed()) | (worldSet.Enabled(WorldSet::Soil) ? 1ULL << 32 : 0) |
                (worldSet.Enabled(WorldSet::Bridge) ? 1ULL << 33 : 0),
            Project({0, 0}),
            [&]()
            {
                for (int sum = 0; sum < LevelMap::Width + LevelMap::Height - 1; ++sum)
                {
                    for (int x = 0; x < LevelMap::Width; ++x)
                    {
                        int y = sum - x;
                        if (y < 0 || y >= LevelMap::Height)
                        {
                            continue;
                        }
                        Vec2 p = Project({x + .5f, y + .5f});
                        // Tiles are plain map cells (no Actor per cell): draw the quad straight away.
                        {
                            {
                                Ground tile = map.At(x, y);
                                if (tile == Ground::Bridge && worldSet.Enabled(WorldSet::Bridge))
                                {
                                    tile = Ground::Water;
                                }
                                if (tile == Ground::Path && worldSet.Enabled(WorldSet::Soil))
                                {
                                    tile = Ground::Grass;
                                }
                                int material = tile == Ground::Water    ? 3
                                               : tile == Ground::Path   ? 2
                                               : tile == Ground::Bridge ? 6
                                                                        : 1;
                                unsigned color = tile == Ground::Water                         ? 0x315c65
                                                 : tile == Ground::Path                        ? 0x9b9272
                                                 : tile == Ground::Bridge                      ? 0x9e845b
                                                 : std::abs(x + .5f - LevelMap::Camp().x) < 20 ? 0x657d5c
                                                                                               : 0x4d665b;
                                renderer.MaterialQuad(p + Vec2(0, -19.5f),
                                                      p + Vec2(39, 0),
                                                      p + Vec2(0, 19.5f),
                                                      p + Vec2(-39, 0),
                                                      Color(color),
                                                      material,
                                                      {float(x), float(y)},
                                                      {1, 1});
                            }
                        }
                    }
                }
            });
        renderer.GroundEffects(true);
        int minX = (std::max)(0, int(camera.x) - 42),
            maxX = (std::min)(LevelMap::Width - 1, int(camera.x) + 42);
        int minY = (std::max)(0, int(camera.y) - 42),
            maxY = (std::min)(LevelMap::Height - 1, int(camera.y) + 42);
        for (int sum = minX + minY; sum <= maxX + maxY; ++sum)
        {
            for (int x = minX; x <= maxX; ++x)
            {
                int y = sum - x;
                if (y < minY || y > maxY)
                {
                    continue;
                }
                Vec2 p = Project({x + .5f, y + .5f});
                {
                    {
                        Ground tile = map.At(x, y);
                        if (tile == Ground::Water)
                        {
                            float foam = .30f + .12f * std::sin(time * 1.5f + x + y);
                            if (map.Walkable(x, y - 1))
                            {
                                renderer.Line(p + Vec2(0, -19), p + Vec2(38, 0), 2, Color(0xc0e0cf, foam));
                            }
                            if (map.Walkable(x - 1, y))
                            {
                                renderer.Line(p + Vec2(-38, 0), p + Vec2(0, -19), 2, Color(0xc0e0cf, foam));
                            }
                        }
                        if (tile == Ground::Grass && !worldSet.Enabled(WorldSet::Grass) &&
                            (x * 13 + y * 7) % 9 == 0)
                        {
                            renderer.Line(p,
                                          p + Vec2(std::sin(time + x) * 3, -9),
                                          1.5f,
                                          Color(0xaab77c, .6f));
                            renderer.Ellipse(p + Vec2(2, -7), 2, 2, Color(0xe2c08b), 8);
                        }
                    }
                }
            }
        }

        for (const auto& enemy : enemies)
        {
            if (enemy.health > 0 && enemy.windup > 0)
            {
                enemy.Render(renderer,
                             Project(enemy.GetPosition()),
                             [&]()
                             {
                                 DrawEnemyWarning(renderer, enemy);
                             });
            }
        }

        for (const auto& item : loot)
        {
            item.Render(renderer,
                        Project(item.GetPosition()),
                        [&]()
                        {
                            renderer.SoftEllipse(Project(item.GetPosition()), 25, 12, Color(0xeacc80, .35f));
                        });
        }
        campfire.Render(
            renderer,
            Project(campfire.GetPosition()),
            [&]()
            {
                renderer.SoftEllipse(Project(campfire.GetPosition()), 140, 65, Color(0xffb760, .25f));
            });
    }

    void FirstLevel::Actors(TutorialRenderer& renderer)
    {
        renderer.GroundEffects(false);
        ProfileScope profileScope(PerfStage::World);

        struct DrawItem
        {
            const Actor* actor;
            int kind;
            int index;
        };

        std::vector<DrawItem> drawItems;
        drawItems.reserve(enemies.size() + loot.size() + 256);
        std::vector<const Scenery*> nearScenery;
        int cx0 = (std::max)(0, int(camera.x - 42) / SceneryCell),
            cx1 = (std::min)(SceneryColumns - 1, int(camera.x + 42) / SceneryCell);
        int cy0 = (std::max)(0, int(camera.y - 42) / SceneryCell),
            cy1 = (std::min)(SceneryRows - 1, int(camera.y + 42) / SceneryCell);
        for (int cy = cy0; cy <= cy1; ++cy)
        {
            for (int cx = cx0; cx <= cx1; ++cx)
            {
                for (int index : sceneryCells[cy * SceneryColumns + cx])
                {
                    nearScenery.push_back(&scenery[index]);
                }
            }
        }
        for (const Scenery* item : nearScenery)
        {
            const auto& prop = *item;
            if (std::abs(prop.GetPosition().x - camera.x) > 42 ||
                std::abs(prop.GetPosition().y - camera.y) > 42)
            {
                continue;
            }
            drawItems.push_back({&prop, 0, prop.tile == Ground::Tree ? 0 : 1});
            prop.Render(renderer,
                        Project(prop.GetPosition()),
                        [&]()
                        {
                            renderer.SoftEllipse(Project(prop.GetPosition()) + Vec2(27, 13),
                                                 prop.tile == Ground::Tree ? 60.f : 32.f,
                                                 19,
                                                 Color(0x10202a, .4f));
                        });
        }

        drawItems.push_back({&shelter, 1, 0});
        drawItems.push_back({&campfire, 2, 0});
        drawItems.push_back({&keeper, 3, 0});
        drawItems.push_back({&player, 4, 0});
        for (int i = 0; i < static_cast<int>(residents.size()); ++i)
        {
            if (residents[i].health > 0 || residents[i].reaction.IsStopped())
            {
                drawItems.push_back({&residents[i], 7, i});
            }
        }
        for (int i = 0; i < static_cast<int>(villageBuildings.size()); ++i)
        {
            drawItems.push_back({&villageBuildings[i], 8, i});
        }
        drawItems.push_back({&herbSite, 9, 0});
        drawItems.push_back({&relicSite, 10, 0});
        player.Render(renderer,
                      Project(player.GetPosition()),
                      [&]()
                      {
                          renderer.SoftEllipse(Project(player.GetPosition()) + Vec2(10, 4),
                                               25,
                                               10,
                                               Color(0x11202a, .5f));
                      });

        for (int i = 0; i < static_cast<int>(enemies.size()); ++i)
        {
            const auto& enemy = enemies[i];
            if (enemy.health > 0 || enemy.reaction.IsStopped() ||
                (worldSet.EnemyMeshEnabled(enemy.kind) && enemy.IsVisible()))
            {
                drawItems.push_back({&enemy, 5, i});
                enemy.Render(renderer,
                             Project(enemy.GetPosition()),
                             [&]()
                             {
                                 float shadow = IsBoss(enemy.kind) ? 2.4f : enemy.size;
                                 renderer.SoftEllipse(Project(enemy.GetPosition()) + Vec2(10, 4),
                                                      27 * shadow,
                                                      12 * shadow,
                                                      Color(0x11202a, .5f));
                             });
            }
        }
        for (int i = 0; i < static_cast<int>(loot.size()); ++i)
        {
            drawItems.push_back({&loot[i], 6, i});
        }
        {
            ProfileScope sortScope(PerfStage::Sort);
            if (legacyRendering)
            {
                std::stable_sort(drawItems.begin(),
                                 drawItems.end(),
                                 [](const DrawItem& a, const DrawItem& b)
                                 {
                                     return a.actor->GetDepth() < b.actor->GetDepth();
                                 });
            }
        }

        for (const auto& item : drawItems)
        {
            Vec2 p = Project(item.actor->GetPosition());
            item.actor->Render(
                renderer,
                p,
                [&]()
                {
                    if (item.kind >= 7)
                    {
                        DrawWorldActor(renderer, item.kind, item.index, p);
                    }
                    else if (item.kind == 0)
                    {
                        if ((item.index == 0 ? worldSet.TreeMeshEnabled(item.actor->GetId())
                                             : worldSet.Enabled(WorldSet::Rock)))
                        {
                            return;
                        }
                        float opacity = Length(item.actor->GetPosition() - player.GetPosition()) < 2.8f &&
                                                item.actor->GetPosition().x + item.actor->GetPosition().y >
                                                    player.GetPosition().x + player.GetPosition().y
                                            ? .38f
                                            : 1;
                        renderer.Model(item.index == 0 ? ModelKind::Tree : ModelKind::Rock,
                                       p,
                                       {1, 1},
                                       Color(0xffffff, opacity));
                    }
                    else if (item.kind == 1)
                    {
                        if (!worldSet.Enabled(WorldSet::Camp))
                        {
                            renderer.Model(ModelKind::Shelter, p);
                        }
                    }
                    else if (item.kind == 2)
                    {
                        Vec2 anchor;
                        if (worldSet.Enabled(WorldSet::Camp))
                        {
                            auto flame = worldSet.FlameAnchor();
                            anchor = Vec2(39 * (flame.x - flame.z),
                                          19.5f * (flame.x + flame.z) - 47.76505f * flame.y);
                        }
                        else
                        {
                            renderer.Model(ModelKind::Firewood, p);
                        }
                        EffectQuad(renderer, p + anchor + Vec2(0, -38), {31, 48}, 7, Color(0xffffff));
                    }
                    else if (item.kind == 3)
                    {
                        if (!worldSet.NpcMesh(keeper.GetId()))
                        {
                            renderer.Character(p, 0xc88b56, 1, 0, 1, CharacterAppearance::Keeper);
                        }
                    }
                    else if (item.kind == 4)
                    {
                        float angle = std::atan2((facing.x + facing.y) * .5f, facing.x - facing.y);
                        if (!legacyRendering && player3D.ready && player3D.visible)
                        {
                            return;
                        }
                        int direction = (int(std::floor(angle * 4 / Pi + .5f)) + 8) % 8;
                        int frame = moving ? int(time * 12) % 8 : 0;
                        if (dash > 0)
                        {
                            for (int i = 3; i > 0; --i)
                            {
                                renderer.Character(Project(player.GetPosition() - dashDirection * (.2f * i)),
                                                   progress.BodyColor(),
                                                   direction,
                                                   frame,
                                                   .10f);
                            }
                        }
                        float flash = playerReaction.FlashStrength();
                        float opacity = flash <= 0 && invulnerable > 0 && int(time * 18) % 2 == 0 ? .5f : 1;
                        renderer.Character(p,
                                           progress.BodyColor(),
                                           direction,
                                           frame,
                                           opacity,
                                           CharacterAppearance::Adventurer,
                                           playerAttack.Phase(),
                                           flash);
                        if (!playerAttack.active)
                        {
                            float side = std::cos(angle) >= 0 ? 1.f : -1.f;
                            float swordAngle = side > 0 ? -1.12f : -2.02f;
                            Vec2 hand = p + Vec2(side * 12, -23);
                            renderer.Line(hand,
                                          hand + Vec2(std::cos(swordAngle), std::sin(swordAngle)) * 27,
                                          3,
                                          Color(progress.equipped[0].Empty()
                                                    ? 0xd6dbbd
                                                    : progress.equipped[0].BorderColor()));
                        }
                    }
                    else if (item.kind == 5)
                    {
                        const auto& enemy = enemies[item.index];
                        if (worldSet.EnemyMeshEnabled(enemy.kind))
                        {
                            return;
                        }
                        float pulse = std::sin(enemy.poseTime * 5 + item.index) * .04f;
                        float elite = IsBoss(enemy.kind) ? 2.2f : enemy.kind == 2 ? 1.22f : enemy.size;
                        renderer.Model(enemy.kind % MonsterKinds == 0 ? ModelKind::Slime : ModelKind::Shadow,
                                       p,
                                       {elite + pulse, elite - pulse},
                                       Color(),
                                       enemy.reaction.FlashStrength());
                        if (legacyRendering && enemy.health > 0)
                        {
                            renderer.Rect(p.x - 22, p.y - 67, 44, 4, Color(0x253c43));
                            renderer.Rect(p.x - 22,
                                          p.y - 67,
                                          44.f * enemy.health / enemy.maxHealth,
                                          4,
                                          Color(0xd28b9b));
                        }
                    }
                    else
                    {
                        const auto& drop = loot[item.index];
                        if (worldSet.LootResource(drop.kind, drop.equipment) >= 0)
                        {
                            return;
                        }
                        renderer.Model(
                            ItemModel(drop.kind),
                            p + Vec2(0, -3 - std::sin(time * 3 + item.index) * 2),
                            {1, 1},
                            Color(drop.equipment.Empty() ? 0xffffff : drop.equipment.BorderColor()));
                    }
                });
        }

        for (const auto& effect : effects)
        {
            effect.Render(renderer,
                          Project(effect.GetPosition()),
                          [&]()
                          {
                              EffectQuad(renderer,
                                         Project(effect.GetPosition(), 26),
                                         {30, 30},
                                         9,
                                         Color(effect.color, (std::min)(1.f, effect.GetLifetime())));
                          });
        }
    }

    void FirstLevel::Panel(TutorialRenderer& renderer, float x, float y, float width, float height)
    {
        renderer.Rect(x + 4, y + 5, width, height, Color(0x07131b, .25f));
        renderer.Rect(x, y, width, height, Color(0x10212d, .96f));
        renderer.Rect(x, y, width, 2, Color(0xcfb881, .85f));
    }

    void FirstLevel::WorldLabels(TutorialRenderer& renderer)
    {
        auto label = [&](const Actor& actor, float height = 100.f)
        {
            actor.Render(renderer,
                         Project(actor.GetPosition()),
                         [&]()
                         {
                             Vec2 p = Project(actor.GetPosition(), height);
                             renderer.Text(p.x - 38, p.y, actor.GetName(), 14, Color(0xf2dbaf));
                         });
        };
        for (const auto& npc : residents)
        {
            if (npc.health > 0)
            {
                label(npc, worldSet.NpcLabelHeight(npc.GetId(), 100));
                DrawQuestMarker(renderer, npc, worldSet.NpcLabelHeight(npc.GetId(), 100));
                if (worldSet.NpcMesh(npc.GetId()) && talkingTo == npc.storyId && npc.IsVisible())
                {
                    Vec2 p = Project(npc.GetPosition(), worldSet.NpcLabelHeight(npc.GetId(), 100) + 18);
                    renderer.Text(p.x - 24, p.y, L"대화 중", 13, Color(0xe9d090));
                }
            }
        }
        for (const auto& building : villageBuildings)
        {
            size_t index = size_t(&building - villageBuildings.data());
            label(building,
                  worldSet.HousePlaced(index) ? worldSet.RoofHeight(index) * 47.76505f + 12 : 100.f);
        }
        for (const auto& sign : worldSet.SignLabels(player.GetPosition()))
        {
            sign.owner->Render(renderer,
                               Project(sign.owner->GetPosition()),
                               [&]()
                               {
                                   Vec2 p = Project(sign.position, sign.height * 47.76505f);
                                   std::wstring name = VillageDefinitions()[sign.village].name;
                                   float x = sign.left ? p.x - renderer.MeasureText(name, 14).x : p.x;
                                   renderer.Text(x + 1, p.y + 1, name, 14, Color(0x071014));
                                   renderer.Text(x, p.y, name, 14, Color(0xf2dbaf));
                               });
        }
        for (const auto& treasury : treasuries)
        {
            float distance = Length(treasury.actor.GetPosition() - player.GetPosition());
            if (distance < 9)
            {
                label(treasury.actor, 140);
            }
            if (distance < 2.6f && treasuryOpen < 0)
            {
                Vec2 p = Project(treasury.actor.GetPosition(), 120);
                renderer.Text(p.x - 38, p.y, L"E 금고 살펴보기", 14, Color(0xf0d29e));
            }
        }
        DrawPlayerRaid(renderer);
        label(herbSite);
        label(relicSite);
        for (const auto& effect : effects)
        {
            effect.Render(renderer,
                          Project(effect.GetPosition()),
                          [&]()
                          {
                              Vec2 p = Project(effect.GetPosition(),
                                               effect.anchorHeight + (1.5f - effect.GetLifetime()) * 22);
                              renderer.Text(p.x - 30,
                                            p.y,
                                            effect.GetName(),
                                            17,
                                            Color(effect.color, (std::min)(1.f, effect.GetLifetime() * 2)));
                          });
        }
        Vec2 labelPosition = Project(keeper.GetPosition(), worldSet.NpcLabelHeight(keeper.GetId(), 88));
        if (keeper.IsVisible())
        {
            keeper.Render(renderer,
                          Project(keeper.GetPosition()),
                          [&]()
                          {
                              renderer.Text(labelPosition.x - 35, labelPosition.y, keeper.GetName(), 14);
                          });
        }
        bool nearbyLoot = false;
        for (const auto& item : loot)
        {
            nearbyLoot =
                nearbyLoot || (item.IsActive() && Length(item.GetPosition() - player.GetPosition()) < 1.8f &&
                               ClearLine(player.GetPosition(), item.GetPosition()));
        }
        if (player.IsActive() &&
            (nearbyLoot ||
             (campfire.IsActive() && Length(player.GetPosition() - campfire.GetPosition()) < 2) ||
             (keeper.IsActive() && Length(player.GetPosition() - keeper.GetPosition()) < 2)))
        {
            player.Render(renderer,
                          Project(player.GetPosition()),
                          [&]()
                          {
                              Vec2 p = Project(player.GetPosition(), 106);
                              renderer.Text(p.x - 48,
                                            p.y,
                                            nearbyLoot ? L"E 전리품 줍기" : L"E 무료 회복",
                                            17,
                                            Color(0xf0d29e));
                          });
        }
    }

    void FirstLevel::Interface(TutorialRenderer& renderer)
    {
        ProfileScope profileScope(PerfStage::UI);
        statusFrame.Render(renderer,
                           {24, 561},
                           [&]()
                           {
                               PlayerStatusFrame(renderer);
                           });

        DrawQuestTracker(renderer);

        DrawBossBar(renderer);

        DrawMinimap(renderer);

        if (noticeTimer > 0)
        {
            // Centred over the action bar, in the same frame as the quest tracker; fades in and out.
            float alpha = (std::min)(1.f, (std::min)(noticeTimer / .35f, (5 - noticeTimer) / .2f));
            const float x = 340, y = 546, w = 600, h = 70;
            if (!renderer.NineSlice("Resources/UI/Dialogue_v001/tracker_frame_v001.png", x, y, w, h, 20))
            {
                Panel(renderer, x, y, w, h);
            }
            renderer.Image("Resources/UI/Dialogue_v001/Icons/quest_active_v001.png",
                           x + 16,
                           y + 23,
                           22,
                           22,
                           Color(0xffffff, alpha));
            renderer.TextBlock(x + 48, y + 14, int(w - 66), notice, 15, Color(0xece5d2, alpha), int(h - 22));
        }

        if (screen == Screen::Play)
        {
            return;
        }

        renderer.Rect(0, 0, 1280, 720, Color(0x08141f, screen == Screen::Inventory ? .60f : .72f));
        if (screen == Screen::Stats)
        {
            DrawStats(renderer);
        }
        else if (screen == Screen::Inventory)
        {
            DrawInventory(renderer);
        }
        else if (screen == Screen::Settings)
        {
            DrawSettings(renderer);
        }
        else
        {
            DrawSaveMenu(renderer);
        }
    }

    void FirstLevel::InitializeRendering(bool legacy, TutorialRenderer& renderer)
    {
        legacyRendering = legacy;
        InitializeHitFx(renderer);
        std::wstring error;
        if (!worldSet.Initialize(error, legacy))
        {
            Notify(L"일부 월드 자료를 읽지 못해 기존 표시를 사용합니다. " + error);
        }
        if (!legacy)
        {
            error.clear();
            if (!player3D.Initialize(worldSet.PlayerPath(), error))
            {
                PerformanceProfiler::Get().WorldEvent("{\"event\":\"world_player_load_failed\"}");
                Notify(L"3D 로딩 실패: 기존 캐릭터로 표시합니다. " + error);
            }
        }
        if (worldSet.ready)
        {
            BuildWorldVisuals();
        }
        PerformanceProfiler::Get().WorldEvent(
            legacy ? "{\"event\":\"world_render_configuration\",\"mode\":\"legacy_2d\"}"
                   : "{\"event\":\"world_render_configuration\",\"mode\":\"depth_world\"}");
    }

    void FirstLevel::ShutdownRendering()
    {
        for (unsigned* texture : {&mapTexture, &fogTexture})
        {
            if (*texture)
            {
                GLuint id = *texture;
                glDeleteTextures(1, &id);
                *texture = 0;
            }
        }
        mapTextureDirty = exploredDirty = true;
        player3D.Shutdown();
        worldSet.Shutdown();
    }

    void FirstLevel::Draw(TutorialRenderer& renderer)
    {
        UpdateShakeOffset(renderer.CanvasPerPixel());
        Vec2 view = ViewCamera();
        std::vector<WorldSet::OcclusionTarget> targets;
        auto addTarget = [&](const Actor& actor, float height, float width)
        {
            Vec2 p = Project(actor.GetPosition());
            if (actor.IsVisible() && p.x + width >= 0 && p.x - width <= 1280 && p.y >= 0 &&
                p.y - height <= 720)
            {
                targets.push_back({actor.GetPosition(), height, width});
            }
        };
        addTarget(player, 1.75f * 47.76505f, 22);
        worldSet.SetOcclusionTargets(std::move(targets), time);
        worldSet.Prepare(view, player.GetPosition());
        Vec2 campDirection = campfire.GetPosition() - shelter.GetPosition();
        worldSet.AddDynamic(WorldSet::Tent, shelter, 0, std::atan2(-campDirection.x, -campDirection.y));
        worldSet.AddDynamic(WorldSet::Fire, campfire);
        for (size_t i = 0; i < loot.size(); ++i)
        {
            const auto& drop = loot[i];
            if (drop.GetLifetime() < 5 && int(time * 8) % 2 == 0)
            {
                continue;
            }
            int resource = worldSet.LootResource(drop.kind, drop.equipment);
            std::uint32_t spin = std::uint32_t(drop.GetId()) ^ map.Seed();
            spin = (spin ^ (spin >> 16)) * 0x7feb352du;
            spin ^= spin >> 15;
            float yaw = float(spin >> 8) / 16777216.f * 2 * skeletal::Pi;
            worldSet.AddDynamic(resource,
                                drop,
                                (3 + std::sin(time * 3 + i) * 2) / 47.76505f,
                                yaw,
                                Color(drop.equipment.Empty() ? 0xffffff : drop.equipment.BorderColor()));
        }
        unsigned markerTint = world.pathAccess == "closed_temporarily" ? 0xc26e66
                              : world.pathAccess == "community_rules"  ? 0xe9d090
                                                                       : 0x87cbb7;
        worldSet.AddDynamic(WorldSet::Herb, herbSite, 0, 0, Color(markerTint));
        worldSet.AddDynamic(WorldSet::Relic, relicSite);
        for (size_t i = 0; i < chests.size(); ++i)
        {
            worldSet.AddDynamic(chestOpened[i] ? WorldSet::ChestOpen : WorldSet::ChestClosed, chests[i]);
        }
        worldSet.PrepareFestival(world.festivalStatus.find("held_") == 0);
        renderer.Begin(time);
        Terrain(renderer);
        Actors(renderer);
        DrawHitFx(renderer);
        if (!legacyRendering)
        {
            std::vector<skeletal::MeshDraw> meshes;
            if (player3D.ready && player3D.visible && player.IsVisible() &&
                renderer.IsVisible(Project(player.GetPosition()),
                                   player.GetRenderHalfExtent(),
                                   player.GetScale(),
                                   player.GetRotation(),
                                   {}))
            {
                player3D.Wear(progress.equipped[0].IconKey(),
                              progress.equipped[1].IconKey(),
                              worldSet.EquipmentFolder());
                player3D.Draw(player.GetPosition(), playerReaction.FlashStrength(), meshes);
            }
            for (const auto& enemy : enemies)
            {
                if (enemy.IsActive() && enemy.IsVisible())
                {
                    skeletal::MeshDraw wolf;
                    if (worldSet.WolfDraw(enemy.GetId(),
                                          enemy.GetPosition(),
                                          enemy.kind,
                                          enemy.size,
                                          enemy.reaction.FlashStrength(),
                                          wolf))
                    {
                        meshes.push_back(wolf);
                    }
                }
            }
            for (const auto& npc : residents)
            {
                skeletal::MeshDraw draw;
                if ((npc.IsVisible() || worldSet.NpcCorpse(npc.GetId())) &&
                    worldSet.NpcDraw(npc.GetId(), npc.GetPosition(), draw))
                {
                    draw.flash = npc.reaction.FlashStrength();
                    meshes.push_back(draw);
                }
            }
            skeletal::MeshDraw keeperDraw;
            if (keeper.IsActive() && keeper.IsVisible() &&
                worldSet.NpcDraw(keeper.GetId(), keeper.GetPosition(), keeperDraw))
            {
                meshes.push_back(keeperDraw);
            }
            std::vector<WorldTransparentDraw> transparent;
            worldSet.AppendTransparent(transparent);
            renderer.FinishWorld(
                meshes,
                skeletal::WorldCamera(view.x, view.y),
                {view.x + 100, 81.64966f, view.y + 100},
                Player3DBrightness,
                [&]()
                {
                    worldSet.GroundPass();
                },
                [&]()
                {
                    worldSet.OpaquePass();
                },
                std::move(transparent));
        }
        renderer.Composite();
        DrawHurtVignette(renderer);
        WorldLabels(renderer);
        if (!legacyRendering)
        {
            for (const auto& enemy : enemies)
            {
                if (enemy.health > 0 && !IsBoss(enemy.kind)) // the boss has its own bar at the top
                {
                    enemy.Render(
                        renderer,
                        Project(enemy.GetPosition()),
                        [&]()
                        {
                            Vec2 p = Project(enemy.GetPosition());
                            float bar = worldSet.EnemyMeshEnabled(enemy.kind)
                                            ? worldSet.WolfHeight(enemy.kind) * enemy.size * 47.76505f + 8
                                            : 67;
                            renderer.Rect(p.x - 22, p.y - bar, 44, 4, Color(0x253c43));
                            renderer.Rect(p.x - 22,
                                          p.y - bar,
                                          44.f * enemy.health / enemy.maxHealth,
                                          4,
                                          Color(0xd28b9b));
                            if (Length(enemy.GetPosition() - player.GetPosition()) < 7)
                            {
                                std::wstring level = std::to_wstring(enemy.level);
                                renderer.Text(p.x - 25 - renderer.MeasureText(level, 11).x,
                                              p.y - bar - 5,
                                              level,
                                              11,
                                              Color(enemy.level >= progress.level + 4 ? 0xff8a78 : 0xe6dcc4));
                            }
                        });
                }
            }
            for (const auto& npc : residents)
            {
                if (npc.health > 0)
                {
                    npc.Render(renderer,
                               Project(npc.GetPosition()),
                               [&]()
                               {
                                   Vec2 p = Project(npc.GetPosition());
                                   renderer.Rect(p.x - 20,
                                                 p.y - worldSet.NpcLabelHeight(npc.GetId(), 80),
                                                 40.f * npc.health / 100,
                                                 3,
                                                 Color(0x91c994));
                               });
                }
            }
        }
        DrawDamageNumbers(renderer);
        hud.Render(renderer,
                   {},
                   [&]()
                   {
                       if (opening.Playing())
                       {
                           opening.Draw(renderer);
                           renderer.Text(1256 - renderer.MeasureText(L"Enter · Esc 건너뛰기", 12).x,
                                         696,
                                         L"Enter · Esc 건너뛰기",
                                         12,
                                         Color(0xb8b09c, .55f));
                           return;
                       }
                       if (!sessionActive)
                       {
                           // Title, new game guide and the menus opened from the title draw over the title art.
                           DrawTitle(renderer);
                           if (screen == Screen::Settings)
                           {
                               DrawSettings(renderer);
                           }
                           else
                           {
                               DrawSaveMenu(renderer);
                           }
                           return;
                       }
                       if (cutscene.kind != 0)
                       {
                           DrawCutscene(renderer);
                           return;
                       }
                       Interface(renderer);
                       WorldInterface(renderer);
                       if (mapOpen && screen == Screen::Play)
                       {
                           DrawFullMap(renderer);
                       }
                       if (travelOpen && screen == Screen::Play && health > 0)
                       {
                           DrawTravelMenu(renderer);
                       }
                       if (!shopMerchant.empty() && screen == Screen::Play)
                       {
                           DrawShop(renderer);
                       }
                       if (treasuryOpen >= 0 && screen == Screen::Play)
                       {
                           DrawTreasuryPanel(renderer);
                       }
                       // The inventory and stats panels fill the screen; the action bar would cover them.
                       if (screen == Screen::Play || screen == Screen::Pause)
                       {
                           DrawActionBar(renderer);
                       }
                       DrawSaveIndicator(renderer);
                   });
        renderer.End(player3D.BufferBytes() + worldSet.BufferBytes(),
                     skeletal::TextureSet::SharedPayloadBytes());
    }
} // namespace tutorial
