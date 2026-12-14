#include "FirstLevel.h"
#include <algorithm>
#include <cmath>

namespace tutorial
{
    void FirstLevel::BuildWorldVisuals()
    {
        auto buildStart = PerformanceProfiler::Clock::now();
        mapTextureDirty = true; // houses and props reshape the map; redraw the map picture
        std::unique_ptr<LevelMap> legacyMap;
        if (legacyRendering)
        {
            legacyMap = std::make_unique<LevelMap>(map);
        }
        std::vector<Vec2> protectedPoints = {player.GetPosition(),
                                             keeper.GetPosition(),
                                             campfire.GetPosition(),
                                             herbSite.GetPosition(),
                                             relicSite.GetPosition()};
        for (const auto& npc : residents)
        {
            protectedPoints.push_back(npc.home);
            protectedPoints.push_back(npc.GetPosition());
        }
        // Protect the remaining billboard tent, its entrance and the player spawn.
        for (int y = -2; y <= 2; ++y)
        {
            for (int x = -3; x <= 3; ++x)
            {
                protectedPoints.push_back(shelter.GetPosition() + Vec2(float(x), float(y)));
            }
        }
        // Keep fixed sign verges free before buildings and village decorations claim their tiles.
        for (const auto& site : RoadSignSites())
        {
            for (int y = -1; y <= 1; ++y)
            {
                for (int x = -1; x <= 1; ++x)
                {
                    protectedPoints.push_back(site.position + Vec2(float(x), float(y)));
                }
            }
        }
        std::vector<const Actor*> props;
        for (const auto& prop : scenery)
        {
            props.push_back(&prop);
        }
        worldSet.Build(map,
                       villageBuildings,
                       protectedPoints,
                       props,
                       herbSite.GetPosition(),
                       relicSite.GetPosition());
        for (auto& npc : residents)
        {
            const wchar_t* owner = npc.storyId == "NPC_YENA"    ? L"예나"
                                   : npc.storyId == "NPC_DORAN" ? L"도란"
                                   : npc.storyId == "NPC_OREN"  ? L"오렌"
                                                                : nullptr;
            if (!owner)
            {
                continue;
            }
            for (size_t i = 0; i < villageBuildings.size(); ++i)
            {
                Vec2 entrance;
                if (villageBuildings[i].GetName().find(owner) != std::wstring::npos &&
                    worldSet.HouseEntrance(i, entrance))
                {
                    npc.home = entrance;
                    npc.SetPosition(entrance);
                    break;
                }
            }
        }
        ResolveNpcSpacing();
        // NPC positions are final. Only prop candidates may move from this point on.
        std::vector<Vec2> standingNpcs{keeper.GetPosition()};
        std::vector<Vec2> propProtected{player.GetPosition(), keeper.GetPosition()};
        for (const auto& npc : residents)
        {
            if (npc.health <= 0 || !npc.IsActive())
            {
                continue;
            }
            propProtected.push_back(npc.GetPosition());
            propProtected.push_back(npc.home);
            if (npc.staysAtHome || (!npc.walking && npc.route.empty()))
            {
                standingNpcs.push_back(npc.GetPosition());
            }
        }
        std::vector<Vec2> fieldProtected = propProtected;
        for (const Actor* actor : {&shelter, &campfire, &herbSite, &relicSite})
        {
            fieldProtected.push_back(actor->GetPosition());
        }
        for (const auto& enemy : enemies)
        {
            fieldProtected.push_back(enemy.GetPosition());
            fieldProtected.push_back(enemy.home);
        }
        for (const auto& site : RoadSignSites())
        {
            for (int y = -1; y <= 1; ++y)
            {
                for (int x = -1; x <= 1; ++x)
                {
                    propProtected.push_back(site.position + Vec2(float(x), float(y)));
                }
            }
        }
        worldSet.BuildVillageProps(map, standingNpcs, propProtected);
        if (!legacyRendering)
        {
            worldSet.BuildFieldProps(map, fieldProtected);
            // Do not erase scenery: existing static placements hold stable Actor pointers.
            for (auto& actor : scenery)
            {
                Vec2 p = actor.GetPosition();
                if (actor.tile == Ground::Tree && map.At(int(p.x), int(p.y)) != Ground::Tree)
                {
                    actor.SetActive(false);
                    actor.SetVisible(false);
                }
            }
        }
        CreateChests();
        CreateTravelSites();
        CreateTreasuries();
        unsigned blockedEnemies = 0;
        for (const auto& enemy : enemies)
        {
            blockedEnemies += !map.CanStand(enemy.GetPosition()) || !map.CanStand(enemy.home);
        }
        PerformanceProfiler::Get().WorldEvent(
            "{\"event\":\"field_enemy_navigation_validation\",\"checked\":" + std::to_string(enemies.size()) +
            ",\"blocked_positions_or_homes\":" + std::to_string(blockedEnemies) + "}");
        flow = map.Distances(player.GetPosition(), 24);
        flowTimer = .25f;
        unsigned failed = 0;
        for (auto& npc : residents)
        {
            npc.route.clear();
            npc.routeIndex = 0;
            npc.destination = npc.home;
            if (!map.CanStand(npc.GetPosition()) || !map.CanStand(npc.home) ||
                map.FindPath(VillageDefinitions()[npc.homeVillage].centre, npc.home).empty())
            {
                ++failed;
            }
        }
        for (const auto& village : VillageDefinitions())
        {
            if (map.FindPath(LevelMap::Camp(), village.centre).empty())
            {
                ++failed;
            }
        }
        bool connected = map.WalkableCount() == map.ReachableCount();
        PerformanceProfiler::Get().WorldEvent(
            "{\"event\":\"world_navigation_validation\",\"all_walkable_connected\":" +
            std::string(connected ? "true" : "false") + ",\"failed_npc_or_village_routes\":" +
            std::to_string(failed) + ",\"npc_home_routes_checked\":" + std::to_string(residents.size()) +
            ",\"village_routes_checked\":5}");
        if (failed || blockedEnemies || !connected)
        {
            Notify(L"마을 경로 검사 실패가 있습니다. 성능 로그의 경로 검사 항목을 확인해 주세요.");
        }
        if (legacyRendering)
        {
            map = std::move(*legacyMap);
            flow = map.Distances(player.GetPosition(), 24);
        }
        UpdateWorldVisuals(0);
        PerformanceProfiler::Get().WorldEvent(
            "{\"event\":\"world_visuals_build\",\"cpu_ms\":" +
            std::to_string(
                std::chrono::duration<double, std::milli>(PerformanceProfiler::Clock::now() - buildStart)
                    .count()) +
            "}");
    }

    void FirstLevel::ResolveNpcSpacing()
    {
        struct Standing
        {
            Actor* actor;
            Resident* resident;
            std::string id;
            Vec2 anchor;
            int village, priority;
            bool story;
        };

        std::vector<Standing> standing{{&keeper, nullptr, "CAMP_KEEPER", keeper.GetPosition(), 0, 0, true}};
        for (auto& npc : residents)
        {
            if (npc.health <= 0 || !npc.IsActive() ||
                (!npc.staysAtHome && (npc.walking || !npc.route.empty())))
            {
                continue;
            }
            bool story = WorldSet::NamedNpc(npc.storyId);
            standing.push_back({&npc,
                                &npc,
                                npc.storyId,
                                npc.GetPosition(),
                                npc.homeVillage,
                                story             ? 1
                                : npc.staysAtHome ? 2
                                                  : 3,
                                story});
        }
        std::stable_sort(standing.begin(),
                         standing.end(),
                         [](const Standing& a, const Standing& b)
                         {
                             return a.priority < b.priority;
                         });
        auto overlaps = [](Vec2 a, Vec2 b)
        {
            Vec2 d = a - b;
            return std::abs(d.x - d.y) / 1.41421356f < 1.5f && std::abs(d.x + d.y) / 1.41421356f < 2.f;
        };
        auto squared = [](Vec2 a, Vec2 b)
        {
            Vec2 d = a - b;
            return d.x * d.x + d.y * d.y;
        };
        auto tie = [&](const std::string& id, int x, int y)
        {
            std::uint32_t value = map.Seed() ^ 2166136261u;
            for (unsigned char byte : id)
            {
                value = (value ^ byte) * 16777619u;
            }
            value = (value ^ std::uint32_t(x)) * 16777619u;
            return (value ^ std::uint32_t(y)) * 16777619u;
        };
        auto reachable = map.Distances(LevelMap::Camp());
        std::vector<Vec2> occupied;
        unsigned moved = 0, failed = 0;
        for (auto& item : standing)
        {
            auto free = [&](Vec2 point)
            {
                for (Vec2 other : occupied)
                {
                    if (overlaps(point, other))
                    {
                        return false;
                    }
                }
                return true;
            };
            Vec2 chosen = item.anchor;
            if (!map.CanStand(chosen) || !free(chosen))
            {
                float best = 1e9f;
                std::uint32_t bestTie = 0xffffffffu;
                Vec2 centre = VillageDefinitions()[item.village].centre;
                for (int y = int(centre.y) - 14; y <= int(centre.y) + 14; ++y)
                {
                    for (int x = int(centre.x) - 14; x <= int(centre.x) + 14; ++x)
                    {
                        Vec2 point(x + .5f, y + .5f);
                        float score = squared(point, item.anchor);
                        if (x < 1 || y < 1 || x >= LevelMap::Width - 1 || y >= LevelMap::Height - 1 ||
                            (item.story && score > 4.0001f) || map.At(x, y) != Ground::Grass ||
                            map.ProtectedRoad(x, y) || VillageAt(point) != item.village ||
                            reachable[y * LevelMap::Width + x] < 0 || !map.CanStand(point) || !free(point))
                        {
                            continue;
                        }
                        bool safe = true;
                        for (size_t house = 0; house < villageBuildings.size(); ++house)
                        {
                            Vec2 entrance;
                            if (worldSet.HouseEntrance(house, entrance) && squared(point, entrance) < .64f)
                            {
                                safe = false;
                            }
                        }
                        for (const Actor* prop : {&shelter, &campfire, &herbSite, &relicSite})
                        {
                            if (squared(point, prop->GetPosition()) < (prop == &shelter ? 9.f : 1.44f))
                            {
                                safe = false;
                            }
                        }
                        if (!safe)
                        {
                            continue;
                        }
                        std::uint32_t order = tie(item.id, x, y);
                        if (score < best || (score == best && order < bestTie))
                        {
                            best = score;
                            bestTie = order;
                            chosen = point;
                        }
                    }
                }
                if (best < 1e9f)
                {
                    item.actor->SetPosition(chosen);
                    if (item.resident)
                    {
                        item.resident->home = chosen;
                        item.resident->destination = chosen;
                        item.resident->route.clear();
                        item.resident->routeIndex = 0;
                    }
                    ++moved;
                    PerformanceProfiler::Get().WorldEvent("{\"event\":\"npc_spacing_move\",\"story_id\":\"" +
                                                          item.id + "\",\"x\":" + std::to_string(chosen.x) +
                                                          ",\"z\":" + std::to_string(chosen.y) + "}");
                }
                else
                {
                    ++failed;
                }
            }
            occupied.push_back(chosen);
        }
        unsigned pairs = 0;
        for (size_t i = 0; i < occupied.size(); ++i)
        {
            for (size_t j = i + 1; j < occupied.size(); ++j)
            {
                pairs += overlaps(occupied[i], occupied[j]) ? 1 : 0;
            }
        }
        PerformanceProfiler::Get().WorldEvent(
            "{\"event\":\"npc_spacing_moved\",\"seed\":" + std::to_string(map.Seed()) +
            ",\"checked\":" + std::to_string(standing.size()) + ",\"moved\":" + std::to_string(moved) +
            ",\"failed\":" + std::to_string(failed) + ",\"overlap_pairs\":" + std::to_string(pairs) + "}");
        if (pairs || failed)
        {
            Notify(L"주민 자리 점검에 남은 겹침 또는 배치 실패가 있습니다. 배치 로그를 확인해 주세요.");
        }
    }

    void FirstLevel::UpdateWorldVisuals(float dt)
    {
        if (legacyRendering || !worldSet.ready)
        {
            return;
        }
        Vec2 keeperScreen = Project(keeper.GetPosition());
        Vec2 keeperHeading = campfire.GetPosition() - keeper.GetPosition();
        float keeperHeadingLength =
            std::sqrt(keeperHeading.x * keeperHeading.x + keeperHeading.y * keeperHeading.y);
        if (keeperHeadingLength > .001f)
        {
            keeperHeading = keeperHeading * (1.f / keeperHeadingLength);
        }
        worldSet.UpdateKeeper(keeper.GetId(),
                              keeper.GetPosition(),
                              keeperHeading,
                              dt,
                              keeper.IsActive() && keeper.IsVisible() && keeperScreen.x > -160 &&
                                  keeperScreen.x < 1440 && keeperScreen.y > -160 && keeperScreen.y < 880);
        for (const auto& npc : residents)
        {
            float npcDt = npc.reaction.ActiveDelta(dt);
            if (dt > 0 && npcDt <= 0)
            {
                continue;
            }
            Vec2 p = Project(npc.GetPosition());
            bool visible =
                (npc.IsVisible() || npc.health <= 0) && p.x > -160 && p.x < 1440 && p.y > -160 && p.y < 880;
            worldSet.UpdateNpc(npc.storyId,
                               npc.job,
                               map.Seed(),
                               npc.GetId(),
                               npc.GetPosition(),
                               npc.heading,
                               npc.health,
                               npc.job != Profession::Child && npc.attack.active ? npc.attack.Phase() : -1,
                               npcDt,
                               visible);
        }
        for (const auto& enemy : enemies)
        {
            float enemyDt = enemy.reaction.ActiveDelta(dt);
            if (dt > 0 && enemyDt <= 0)
            {
                continue;
            }
            Vec2 screenPosition = Project(enemy.GetPosition());
            const float margin = IsBoss(enemy.kind) ? 320.f : 160.f;
            bool visible = enemy.IsVisible() && screenPosition.x > -margin &&
                           screenPosition.x < 1280 + margin && screenPosition.y > -margin &&
                           screenPosition.y < 720 + margin;
            // The attack clip is timed for an ordinary windup: a boss starts it late in its longer one,
            // and runs instead when it charges.
            float windup = enemy.windup > EnemyWindupSeconds ||
                                   (IsBoss(enemy.kind) && enemy.attack == BossAttack::Charge)
                               ? 0
                               : enemy.windup;
            worldSet.UpdateWolf(enemy.GetId(),
                                enemy.kind,
                                enemy.GetPosition(),
                                enemy.windup > 0 ? enemy.aim : player.GetPosition(),
                                windup,
                                enemy.health,
                                enemyDt,
                                visible);
        }
    }

    float FirstLevel::EnemyEffectHeight(int kind) const
    {
        return worldSet.EnemyMeshEnabled(kind) ? worldSet.WolfHeight(kind) * 47.76505f + 12 : 83;
    }
} // namespace tutorial
