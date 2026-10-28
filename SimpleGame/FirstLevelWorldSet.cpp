#include "FirstLevel.h"

namespace tutorial
{
    void FirstLevel::BuildWorldVisuals()
    {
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
        UpdateWorldVisuals(0);
    }

    void FirstLevel::UpdateWorldVisuals(float dt)
    {
        if (legacyRendering || !worldSet.ready)
        {
            return;
        }
        for (const auto& npc : residents)
        {
            Vec2 p = Project(npc.GetPosition());
            bool visible =
                (npc.IsVisible() || npc.health <= 0) && p.x > -160 && p.x < 1440 && p.y > -160 && p.y < 880;
            worldSet.UpdateNpc(npc.storyId,
                               npc.GetId(),
                               npc.GetPosition(),
                               npc.heading,
                               npc.health,
                               npc.attack.active ? npc.attack.Phase() : -1,
                               dt,
                               visible);
        }
        for (const auto& enemy : enemies)
        {
            Vec2 screenPosition = Project(enemy.GetPosition());
            bool visible = enemy.IsVisible() && screenPosition.x > -160 && screenPosition.x < 1440 &&
                           screenPosition.y > -160 && screenPosition.y < 880;
            worldSet.UpdateWolf(enemy.GetId(),
                                enemy.GetPosition(),
                                enemy.windup > 0 ? enemy.aim : player.GetPosition(),
                                enemy.windup,
                                enemy.health,
                                dt,
                                visible);
        }
    }
} // namespace tutorial
