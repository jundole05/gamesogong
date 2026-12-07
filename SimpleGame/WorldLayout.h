#pragma once

#include "GameMath.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

namespace tutorial
{
    struct VillageDefinition
    {
        const char* id;
        const wchar_t* name;
        Vec2 centre;
        unsigned tint;
    };

    // The five villages form the central region of the 656 x 388 map. They sit at irregular spots
    // (not on a grid) and are joined by gently curving roads.
    inline const std::array<VillageDefinition, 5>& VillageDefinitions()
    {
        static const std::array<VillageDefinition, 5> villages{
            {{"REGION_RIVERFORD", L"여울목", {238.5f, 196.5f}, 0x657d5c},
             {"REGION_PINEWATCH", L"솔바람 초소", {330.5f, 112.5f}, 0x536e63},
             {"REGION_AMBERFIELD", L"황금들녘", {454.5f, 150.5f}, 0x8b855a},
             {"REGION_MISTHARBOR", L"안개나루", {292.5f, 284.5f}, 0x527784},
             {"REGION_EMBERHOLLOW", L"잿불골", {470.5f, 262.5f}, 0x79655d}}};
        return villages;
    }

    // Riverford content was authored around (8.5, 18.5) on the old map; it keeps its shape around the new centre.
    inline Vec2 RiverfordPlace(Vec2 legacy)
    {
        return legacy + (VillageDefinitions()[0].centre - Vec2(8.5f, 18.5f));
    }

    // Outer regions around the villages: each has a landmark centre and is reached by its own road.
    struct RegionDefinition
    {
        const char* id;
        const wchar_t* name;
        Vec2 centre;
        float radius;
        int fromVillage; // the village its road starts from
        unsigned tint;
    };

    inline const std::array<RegionDefinition, 4>& RegionDefinitions()
    {
        static const std::array<RegionDefinition, 4> regions{
            {{"REGION_OLD_FORTRESS", L"옛 성채 폐허", {104.5f, 92.5f}, 92, 0, 0x6d6a5e},
             {"REGION_SERAPH_FALL", L"세라프 추락지", {566.5f, 70.5f}, 92, 2, 0x5f7480},
             {"REGION_MIST_MARSH", L"안개 늪지", {132.5f, 318.5f}, 92, 3, 0x4f6a5e},
             {"REGION_EMBER_HIGHLAND", L"잿불 고원", {586.5f, 326.5f}, 92, 4, 0x7a5f4f}}};
        return regions;
    }

    struct VillageRoad
    {
        int first, second;
    };

    inline const std::array<VillageRoad, 5>& VillageRoads()
    {
        static const std::array<VillageRoad, 5> roads{{{0, 1}, {1, 2}, {0, 3}, {2, 4}, {3, 4}}};
        return roads;
    }

    // A road as evenly spaced points (about one tile apart) with the distance covered at each point.
    struct RoadPath
    {
        std::vector<Vec2> points;
        std::vector<float> along;

        float Length() const
        {
            return along.empty() ? 0.f : along.back();
        }

        // Point and direction at `distance` from the start (clamped to the road).
        Vec2 At(float distance, Vec2* tangent = nullptr) const
        {
            if (points.size() < 2)
            {
                if (tangent)
                {
                    *tangent = {1, 0};
                }
                return points.empty() ? Vec2() : points[0];
            }
            size_t i = 1;
            while (i + 1 < points.size() && along[i] < distance)
            {
                ++i;
            }
            float span = (std::max)(.0001f, along[i] - along[i - 1]);
            float t = (std::max)(0.f, (std::min)(1.f, (distance - along[i - 1]) / span));
            Vec2 d = points[i] - points[i - 1];
            if (tangent)
            {
                float length = std::sqrt(d.x * d.x + d.y * d.y);
                *tangent = length > .0001f ? d * (1 / length) : Vec2(1, 0);
            }
            return points[i - 1] + d * t;
        }
    };

    // A curved road from a to b: a bent quadratic curve with a slow wobble. `bend` is the sideways pull
    // of the middle as a fraction of the length; `phase` varies the wobble per road.
    inline RoadPath MakeRoad(Vec2 a, Vec2 b, float bend, float phase)
    {
        Vec2 d = b - a;
        float length = std::sqrt(d.x * d.x + d.y * d.y);
        Vec2 side = length > .0001f ? Vec2(-d.y, d.x) * (1 / length) : Vec2(0, 1);
        Vec2 control = (a + b) * .5f + side * (bend * length);
        RoadPath path;
        Vec2 previous = a;
        float total = 0;
        path.points.push_back(a);
        path.along.push_back(0);
        int steps = (std::max)(8, int(length * 3));
        for (int s = 1; s <= steps; ++s)
        {
            float t = float(s) / steps;
            Vec2 p = a * ((1 - t) * (1 - t)) + control * (2 * (1 - t) * t) + b * (t * t);
            // Gentle wobble that fades out at both ends so roads still meet the village squares.
            p = p + side * (std::sin(t * 9.4f + phase) * 3.2f * std::sin(t * 3.14159265f));
            Vec2 step = p - previous;
            float advance = std::sqrt(step.x * step.x + step.y * step.y);
            if (advance >= 1.f || s == steps)
            {
                total += advance;
                path.points.push_back(p);
                path.along.push_back(total);
                previous = p;
            }
        }
        return path;
    }

    // Roads 0..4 join villages (VillageRoads order); roads 5..8 lead from a village to each outer region.
    inline const std::vector<RoadPath>& RoadPaths()
    {
        static const std::vector<RoadPath> paths = []()
        {
            std::vector<RoadPath> result;
            const float bends[] = {.16f, -.12f, -.18f, .14f, -.1f};
            for (size_t i = 0; i < VillageRoads().size(); ++i)
            {
                auto road = VillageRoads()[i];
                result.push_back(MakeRoad(VillageDefinitions()[road.first].centre,
                                          VillageDefinitions()[road.second].centre,
                                          bends[i],
                                          float(i) * 1.7f));
            }
            const float regionBends[] = {.12f, -.15f, .1f, -.12f};
            for (size_t i = 0; i < RegionDefinitions().size(); ++i)
            {
                const auto& region = RegionDefinitions()[i];
                result.push_back(MakeRoad(VillageDefinitions()[region.fromVillage].centre,
                                          region.centre,
                                          regionBends[i],
                                          float(i) * 2.3f + 5));
            }
            return result;
        }();
        return paths;
    }

    // One landmark per outer region, just past the end of the road into it. `facing` points from the
    // landmark back toward the road, so its front greets the arriving player.
    struct LandmarkSite
    {
        Vec2 position;
        Vec2 facing;
    };

    constexpr float LandmarkDistance = 12;    // tiles past the road end
    constexpr float LandmarkClearing = 10.5f; // open ground kept around the landmark and the road end

    inline const std::vector<LandmarkSite>& LandmarkSites()
    {
        static const std::vector<LandmarkSite> sites = []()
        {
            std::vector<LandmarkSite> result;
            for (size_t i = 0; i < RegionDefinitions().size(); ++i)
            {
                const auto& path = RoadPaths()[VillageRoads().size() + i];
                Vec2 tangent;
                Vec2 end = path.At(path.Length(), &tangent);
                result.push_back({end + tangent * LandmarkDistance, tangent * -1.f});
            }
            return result;
        }();
        return sites;
    }

    // Inside the open ground around a landmark: the capsule from the road end to the landmark.
    inline bool LandmarkClearingAt(Vec2 p)
    {
        for (const auto& site : LandmarkSites())
        {
            Vec2 a = site.position + site.facing * LandmarkDistance, ab = site.position - a, ap = p - a;
            float t =
                (std::max)(0.f, (std::min)(1.f, (ap.x * ab.x + ap.y * ab.y) / (ab.x * ab.x + ab.y * ab.y)));
            Vec2 d = ap - ab * t;
            if (d.x * d.x + d.y * d.y <= LandmarkClearing * LandmarkClearing)
            {
                return true;
            }
        }
        return false;
    }

    struct RoadSignSite
    {
        Vec2 position;
        int first, second;
    };

    // Three signposts per village road: near each end and at the middle, three tiles beside the road.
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
                const auto& path = RoadPaths()[i];
                auto beside = [&](float distance, int sideSign)
                {
                    Vec2 tangent;
                    Vec2 p = path.At(distance, &tangent);
                    return p + Vec2(-tangent.y, tangent.x) * float(3 * sideSign);
                };
                result[i * 3] = {beside(17, startSide[i]), road.first, road.second};
                result[i * 3 + 1] = {beside(path.Length() - 17, endSide[i]), road.first, road.second};
                result[i * 3 + 2] = {beside(path.Length() * .5f, middleSide[i]), road.first, road.second};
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

    // Closest point on any road (village and region roads).
    inline Vec2 NearestRoadPoint(Vec2 p)
    {
        Vec2 best = p;
        float distance = 1e12f;
        for (const auto& path : RoadPaths())
        {
            for (Vec2 q : path.points)
            {
                Vec2 d = q - p;
                float squared = d.x * d.x + d.y * d.y;
                if (squared < distance)
                {
                    distance = squared;
                    best = q;
                }
            }
        }
        return best;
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

    // Outer region containing `position`, or -1 for the central woods between the villages.
    inline int OuterRegionAt(Vec2 position)
    {
        int result = -1;
        float best = 1e12f;
        for (int i = 0; i < int(RegionDefinitions().size()); ++i)
        {
            const auto& region = RegionDefinitions()[i];
            Vec2 d = position - region.centre;
            float distance = d.x * d.x + d.y * d.y;
            if (distance <= region.radius * region.radius && distance < best)
            {
                result = i;
                best = distance;
            }
        }
        return result;
    }

    inline std::string RegionAt(Vec2 position)
    {
        int index = VillageAt(position);
        if (index >= 0)
        {
            return VillageDefinitions()[index].id;
        }
        int region = OuterRegionAt(position);
        return region >= 0 ? RegionDefinitions()[region].id : "REGION_STARWOOD";
    }

    // Name shown on screen for where `position` is: a village, an outer region or the woods between.
    inline std::wstring PlaceName(Vec2 position)
    {
        int index = VillageAt(position);
        if (index >= 0)
        {
            return VillageDefinitions()[index].name;
        }
        int region = OuterRegionAt(position);
        return region >= 0 ? RegionDefinitions()[region].name : L"마을 사이 숲길";
    }
} // namespace tutorial
