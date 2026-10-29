#pragma once

#include "GameMath.h"
#include <array>
#include <cmath>
#include <string>

namespace tutorial
{
    struct VillageDefinition
    {
        const char* id;
        const wchar_t* name;
        Vec2 centre;
        unsigned tint;
    };

    inline const std::array<VillageDefinition, 5>& VillageDefinitions()
    {
        // Adjacent road centres are 144 tiles apart: 30 seconds at base speed 4.8.
        static const std::array<VillageDefinition, 5> villages{
            {{"REGION_RIVERFORD", L"여울목", {8.5f, 18.5f}, 0x657d5c},
             {"REGION_PINEWATCH", L"솔바람 초소", {152.5f, 18.5f}, 0x536e63},
             {"REGION_AMBERFIELD", L"황금들녘", {296.5f, 18.5f}, 0x8b855a},
             {"REGION_MISTHARBOR", L"안개나루", {152.5f, 162.5f}, 0x527784},
             {"REGION_EMBERHOLLOW", L"잿불골", {296.5f, 162.5f}, 0x79655d}}};
        return villages;
    }

    struct VillageRoad
    {
        int first, second;
    };

    inline const std::array<VillageRoad, 5>& VillageRoads()
    {
        static const std::array<VillageRoad, 5> roads{{{0, 1}, {1, 2}, {1, 3}, {2, 4}, {3, 4}}};
        return roads;
    }

    struct RoadSignSite
    {
        Vec2 position;
        int first, second;
    };

    inline const std::array<RoadSignSite, 15>& RoadSignSites()
    {
        static const auto sites = []()
        {
            std::array<RoadSignSite, 15> result{};
            const int startSide[] = {1, -1, 1, 1, -1};
            const int endSide[] = {1, 1, -1, -1, -1};
            const int middleSide[] = {1, 1, -1, -1, -1};
            for (size_t i = 0; i < VillageRoads().size(); ++i)
            {
                auto road = VillageRoads()[i];
                Vec2 a = VillageDefinitions()[road.first].centre,
                     b = VillageDefinitions()[road.second].centre;
                Vec2 d = b - a;
                d = d * (1 / std::sqrt(d.x * d.x + d.y * d.y));
                Vec2 side(-d.y, d.x);
                result[i * 3] = {a + d * 17 + side * float(3 * startSide[i]), road.first, road.second};
                result[i * 3 + 1] = {b - d * 17 + side * float(3 * endSide[i]), road.first, road.second};
                result[i * 3 + 2] = {(a + b) * .5f + side * float(3 * middleSide[i]),
                                     road.first,
                                     road.second};
            }
            return result;
        }();
        return sites;
    }

    inline bool RoadSignPad(int x, int y)
    {
        for (const auto& site : RoadSignSites())
        {
            if (std::abs(x - int(site.position.x)) <= 1 && std::abs(y - int(site.position.y)) <= 1)
            {
                return true;
            }
        }
        return false;
    }

    inline int NearestVillage(Vec2 position)
    {
        int result = 0;
        float best = 1e12f;
        for (int i = 0; i < 5; ++i)
        {
            Vec2 d = position - VillageDefinitions()[i].centre;
            float distance = d.x * d.x + d.y * d.y;
            if (distance < best)
            {
                result = i;
                best = distance;
            }
        }
        return result;
    }

    inline int VillageAt(Vec2 position, float radius = 14)
    {
        int index = NearestVillage(position);
        Vec2 d = position - VillageDefinitions()[index].centre;
        return d.x * d.x + d.y * d.y <= radius * radius ? index : -1;
    }

    inline std::string RegionAt(Vec2 position)
    {
        int index = VillageAt(position);
        return index >= 0 ? VillageDefinitions()[index].id : "REGION_STARWOOD";
    }
} // namespace tutorial
