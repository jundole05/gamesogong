#include "FirstLevel.h"
#include <cmath>

namespace tutorial
{
    void FirstLevel::BuildWorldVisuals()
    {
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
        auto* nari = ResidentById("NPC_NARI");
        auto* yena = ResidentById("NPC_YENA");
        if (nari && yena)
        {
            const Vec2 proposed(9.f, 21.5f);
            Vec2 chosen = nari->home;
            float best = 1e9f;
            auto distance = [](Vec2 a, Vec2 b)
            {
                Vec2 d = a - b;
                return std::sqrt(d.x * d.x + d.y * d.y);
            };
            for (int iy = -20; iy <= 20; ++iy)
            {
                for (int ix = -20; ix <= 20; ++ix)
                {
                    Vec2 candidate = proposed + Vec2(ix * .5f, iy * .5f);
                    if (!map.CanStand(candidate) || VillageAt(candidate) != 0)
                    {
                        continue;
                    }
                    bool safe = true;
                    for (const auto& other : residents)
                    {
                        if (other.GetId() == nari->GetId())
                        {
                            continue;
                        }
                        for (Vec2 point : {other.home, other.GetPosition()})
                        {
                            Vec2 d = candidate - point;
                            if (std::abs(d.x - d.y) / 1.41421356f < 1.5f &&
                                std::abs(d.x + d.y) / 1.41421356f < 2.f)
                            {
                                safe = false;
                            }
                        }
                    }
                    for (size_t i = 0; i < villageBuildings.size(); ++i)
                    {
                        Vec2 entrance;
                        if (worldSet.HouseEntrance(i, entrance) && distance(candidate, entrance) < 1.2f)
                        {
                            safe = false;
                        }
                    }
                    for (const Actor* prop : {&shelter, &campfire, &keeper, &herbSite, &relicSite})
                    {
                        if (distance(candidate, prop->GetPosition()) < (prop == &shelter ? 3.f : 1.2f))
                        {
                            safe = false;
                        }
                    }
                    if (!safe || map.FindPath(LevelMap::Camp(), candidate).empty())
                    {
                        continue;
                    }
                    float score = distance(candidate, proposed);
                    if (score < best)
                    {
                        best = score;
                        chosen = candidate;
                    }
                }
            }
            bool found = best < 1e9f;
            if (found)
            {
                nari->home = chosen;
                nari->SetPosition(chosen);
                nari->destination = chosen;
                nari->route.clear();
                nari->routeIndex = 0;
            }
            else
            {
                Notify(L"나리의 안전한 배치 후보를 찾지 못했습니다. 배치 로그를 확인해 주세요.");
            }
            Vec2 delta = chosen - yena->GetPosition();
            PerformanceProfiler::Get().WorldEvent(
                "{\"event\":\"nari_placement\",\"valid\":" + std::string(found ? "true" : "false") +
                ",\"x\":" + std::to_string(chosen.x) + ",\"z\":" + std::to_string(chosen.y) +
                ",\"yena_entrance_x\":" + std::to_string(yena->GetPosition().x) +
                ",\"yena_entrance_z\":" + std::to_string(yena->GetPosition().y) +
                ",\"screen_horizontal_m\":" + std::to_string(std::abs(delta.x - delta.y) / 1.41421356f) +
                ",\"screen_vertical_m\":" + std::to_string(std::abs(delta.x + delta.y) / 1.41421356f) + "}");
        }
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
        if (failed || !connected)
        {
            Notify(L"마을 경로 검사 실패가 있습니다. 성능 로그의 경로 검사 항목을 확인해 주세요.");
        }
        if (legacyRendering)
        {
            map = std::move(*legacyMap);
            flow = map.Distances(player.GetPosition(), 24);
        }
        UpdateWorldVisuals(0);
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
                               dt,
                               visible);
        }
        for (const auto& enemy : enemies)
        {
            Vec2 screenPosition = Project(enemy.GetPosition());
            bool visible = enemy.IsVisible() && screenPosition.x > -160 && screenPosition.x < 1440 &&
                           screenPosition.y > -160 && screenPosition.y < 880;
            worldSet.UpdateWolf(enemy.GetId(),
                                enemy.kind,
                                enemy.GetPosition(),
                                enemy.windup > 0 ? enemy.aim : player.GetPosition(),
                                enemy.windup,
                                enemy.health,
                                dt,
                                visible);
        }
    }

    float FirstLevel::EnemyEffectHeight(int kind) const
    {
        return worldSet.EnemyMeshEnabled(kind) ? worldSet.WolfHeight(kind) * 47.76505f + 12 : 83;
    }
} // namespace tutorial
