#include "WorldSet.h"
#include "WorldPropGeometry.h"
#include <algorithm>
#include <cmath>

namespace tutorial
{
    namespace
    {
        using namespace worldprop;

        float Squared(Vec2 a, Vec2 b)
        {
            Vec2 d = a - b;
            return d.x * d.x + d.y * d.y;
        }

        std::uint32_t Hash(std::uint32_t seed, int kind, int tile)
        {
            std::uint32_t value =
                seed ^ (std::uint32_t(kind) * 73856093u) ^ (std::uint32_t(tile) * 19349663u);
            value = (value ^ (value >> 16)) * 0x7feb352du;
            value = (value ^ (value >> 15)) * 0x846ca68bu;
            return value ^ (value >> 16);
        }

        Vec2 Unit(Vec2 d)
        {
            float length = std::sqrt(d.x * d.x + d.y * d.y);
            return length > .0001f ? d * (1 / length) : Vec2(1, 0);
        }

        Vec2 NearestRoad(Vec2 p)
        {
            return NearestRoadPoint(p);
        }

        // Road points bucketed in 8-tile cells. Placement asks "is a road within r tiles, and where?"
        // for every tile of the map; scanning all road points for each was most of the loading time.
        class RoadGrid
        {
        public:
            static constexpr int Cell = 8;

            RoadGrid() : columns(LevelMap::Width / Cell + 1), rows(LevelMap::Height / Cell + 1)
            {
                cells.resize(size_t(columns * rows));
                for (const auto& path : RoadPaths())
                {
                    for (Vec2 q : path.points)
                    {
                        int cx = (std::max)(0, (std::min)(columns - 1, int(q.x) / Cell));
                        int cy = (std::max)(0, (std::min)(rows - 1, int(q.y) / Cell));
                        cells[size_t(cy * columns + cx)].push_back(q);
                    }
                }
            }

            // True when a road point lies closer than `radius`; `road` is then the nearest one.
            bool Near(Vec2 p, float radius, Vec2& road) const
            {
                int x0 = (std::max)(0, int(std::floor((p.x - radius) / Cell)));
                int x1 = (std::min)(columns - 1, int(std::floor((p.x + radius) / Cell)));
                int y0 = (std::max)(0, int(std::floor((p.y - radius) / Cell)));
                int y1 = (std::min)(rows - 1, int(std::floor((p.y + radius) / Cell)));
                float best = radius * radius;
                bool found = false;
                for (int cy = y0; cy <= y1; ++cy)
                {
                    for (int cx = x0; cx <= x1; ++cx)
                    {
                        for (Vec2 q : cells[size_t(cy * columns + cx)])
                        {
                            float squared = Squared(p, q);
                            if (squared < best)
                            {
                                best = squared;
                                road = q;
                                found = true;
                            }
                        }
                    }
                }
                return found;
            }

        private:
            int columns, rows;
            std::vector<std::vector<Vec2>> cells;
        };
    } // namespace

    void WorldSet::BuildFieldProps(LevelMap& map, const std::vector<Vec2>& protectedPoints)
    {
        if (!ready || !fieldProps.empty())
        {
            return;
        }
        auto buildStart = PerformanceProfiler::Clock::now();
        const RoadGrid roads;
        Vec2 nearestRoad;
        fieldProps.reserve(256); // Owners of the post and its arrow attachments must stay stable.
        signLabels.reserve(60);

        struct Candidate
        {
            Vec2 point;
            int quarter;
            float score;
            std::uint32_t tie;
            float along = 0; // distance along the road this spot is beside
        };

        struct Placed
        {
            int resource;
            Vec2 point;
            Footprint box;
            bool sight;
        };

        std::vector<Placed> placed;
        unsigned clearedTrees = 0;
        const wchar_t* names[] = {
            L"이정표",         L"방향 화살표",        L"돌무더기",         L"길가 쉼터",
            L"탑 폐허",        L"돌 원형 제단",       L"버려진 수레",      L"사당",
            L"옛 성채 망루",   L"세라프 잔해",        L"물에 잠긴 나루",   L"잿불 동굴",
            L"무너진 성벽",    L"부서진 투석기",      L"수정 무리",        L"선체 조각",
            L"물에 잠긴 고목", L"버려진 수상 오두막", L"잿불 분화구",      L"현무암 기둥",
            L"보물상자",       L"열린 보물상자",      L"빠른 이동 표지석", L"지역 의뢰 게시판",
            L"마을 금고"};
        auto valid = [&](int resource, Vec2 p, Footprint box, bool sight)
        {
            Footprint collider = TileBounds(box);
            // Cheapest test first: most candidates fail on the ground under them.
            for (int y = int(collider.centre.y - collider.half.y);
                 y < int(collider.centre.y + collider.half.y);
                 ++y)
            {
                for (int x = int(collider.centre.x - collider.half.x);
                     x < int(collider.centre.x + collider.half.x);
                     ++x)
                {
                    Ground tile = map.At(x, y);
                    if (x < 1 || y < 1 || x >= LevelMap::Width - 1 || y >= LevelMap::Height - 1 ||
                        map.ProtectedRoad(x, y) || map.HousePlot(x, y) ||
                        (tile != Ground::Grass && !(sight && tile == Ground::Tree)) ||
                        (tile == Ground::Grass && !map.Walkable(x, y)))
                    {
                        return false;
                    }
                }
            }
            for (Vec2 point : protectedPoints)
            {
                if (collider.Distance(point) < 1.5f)
                {
                    return false;
                }
            }
            for (size_t i = 0; i < entranceValid.size(); ++i)
            {
                if (entranceValid[i] && collider.Distance(houseEntrances[i]) < 2)
                {
                    return false;
                }
            }
            for (const auto& other : placed)
            {
                if (collider.Intersects(TileBounds(other.box)) ||
                    (sight && other.sight && Squared(p, other.point) < 1600))
                {
                    return false;
                }
            }
            return resources[resource]->loaded;
        };
        auto place = [&](int resource, Vec2 point, int quarter, bool sight)
        {
            auto& r = *resources[resource];
            Footprint box = Bounds(r.config.At("bounds_m"), point, quarter);
            if (!valid(resource, point, box, sight))
            {
                return false;
            }
            unsigned removed = 0;
            if (!map.ReserveFieldProp(box.centre, box.half, sight, removed))
            {
                return false;
            }
            fieldProps.emplace_back(ActorKind::Prop, point, names[resource - SignPost]);
            auto& actor = fieldProps.back();
            float yaw = quarter * skeletal::Pi / 2;
            actor.SetRotation(yaw);
            actor.SetRenderHalfExtent(
                {(r.width + r.depth) * 39 + 120, r.height * 48 + (r.width + r.depth) * 20});
            Placement item;
            item.owner = &actor;
            item.centre = point;
            item.resource = resource;
            item.yaw = yaw;
            placements.push_back(item);
            placed.push_back({resource, point, box, sight});
            clearedTrees += removed;
            PerformanceProfiler::Get().WorldEvent(
                "{\"event\":\"field_prop_placement\",\"resource\":\"" + std::string(ResourceKey(resource)) +
                "\",\"x\":" + std::to_string(point.x) + ",\"z\":" + std::to_string(point.y) + ",\"yaw\":" +
                std::to_string(yaw) + ",\"cleared_tree_tiles\":" + std::to_string(removed) + "}");
            return true;
        };

        // Region landmarks first, on the open ground LevelMap keeps for them past each region road's end.
        unsigned landmarks = 0;
        for (size_t i = 0; i < LandmarkSites().size() && i < 4; ++i)
        {
            const auto& site = LandmarkSites()[i];
            int quarter = int(std::round(std::atan2(-site.facing.x, -site.facing.y) / (skeletal::Pi / 2)));
            if (place(LandmarkFortress + int(i), site.position, (quarter + 4) % 4, true))
            {
                ++landmarks;
            }
            else
            {
                PerformanceProfiler::Get().WorldEvent(
                    "{\"event\":\"landmark_placement_failed\",\"resource\":\"" +
                    std::string(ResourceKey(LandmarkFortress + int(i))) + "\"}");
            }
        }

        // Fast-travel waystones and region quest boards. In a village: the nearest free spot to a point
        // beside the centre; in a region: beside the landmark, across from its chest.
        auto placeNear = [&](int resource, Vec2 around, float from, float to, TravelSite& site)
        {
            for (float radius = from; radius <= to && !site.placed; radius += 1)
            {
                int steps = (std::max)(8, int(radius * 4));
                for (int k = 0; k < steps && !site.placed; ++k)
                {
                    float angle = k * 2 * skeletal::Pi / steps;
                    Vec2 p(std::floor(around.x + std::cos(angle) * radius) + .5f,
                           std::floor(around.y + std::sin(angle) * radius) + .5f);
                    Vec2 toward = around - p;
                    int quarter = int(std::round(std::atan2(-toward.x, -toward.y) / (skeletal::Pi / 2)));
                    if (place(resource, p, (quarter + 4) % 4, false))
                    {
                        site.position = p;
                        site.placed = true;
                    }
                }
            }
        };
        if (resources[Waystone]->loaded)
        {
            for (int village = 0; village < int(VillageDefinitions().size()); ++village)
            {
                TravelSite site;
                site.village = village;
                placeNear(Waystone, VillageDefinitions()[village].centre, 4, 18, site);
                waystoneSites.push_back(site);
            }
            for (int region = 0; region < int(LandmarkSites().size()) && region < 4; ++region)
            {
                const auto& landmark = LandmarkSites()[region];
                Vec2 side(-landmark.facing.y, landmark.facing.x);
                TravelSite site;
                site.region = region;
                placeNear(Waystone, landmark.position + landmark.facing * 9.5f - side * 3.5f, 0, 5, site);
                waystoneSites.push_back(site);
            }
        }
        if (resources[QuestBoard]->loaded)
        {
            for (int region = 0; region < int(RegionDefinitions().size()) && region < 4; ++region)
            {
                TravelSite site;
                site.region = region;
                site.village = RegionDefinitions()[region].fromVillage;
                const auto& village = VillageDefinitions()[site.village];
                // Toward the region road, so the board stands on the way out.
                Vec2 out = RoadPaths()[VillageRoads().size() + region].At(14) - village.centre;
                float length = std::sqrt(out.x * out.x + out.y * out.y);
                Vec2 around = village.centre + (length > .01f ? out * (8 / length) : Vec2(0, 8));
                placeNear(QuestBoard, around, 0, 14, site);
                questBoardSites.push_back(site);
            }
        }

        // Tax treasuries: in every village, near the centre but after the waystone and the quest boards, so
        // those keep the spots they had before.
        if (resources[VillageTreasury]->loaded)
        {
            for (int village = 0; village < int(VillageDefinitions().size()); ++village)
            {
                TravelSite site;
                site.village = village;
                placeNear(VillageTreasury, VillageDefinitions()[village].centre, 5, 18, site);
                if (!site.placed)
                {
                    PerformanceProfiler::Get().WorldEvent(
                        "{\"event\":\"treasury_placement_failed\",\"village\":" + std::to_string(village) +
                        "}");
                }
                treasurySites.push_back(site);
            }
        }

        // Reward chests: one in front of each landmark, two more hidden in the region. They are drawn as
        // dynamic objects by FirstLevel (closed or open), so only their spots are kept here.
        auto openGround = [&](Vec2 p, float clearance)
        {
            int r = int(std::ceil(clearance));
            for (int y = int(p.y) - r; y <= int(p.y) + r; ++y)
            {
                for (int x = int(p.x) - r; x <= int(p.x) + r; ++x)
                {
                    if (x < 1 || y < 1 || x >= LevelMap::Width - 1 || y >= LevelMap::Height - 1 ||
                        map.At(x, y) != Ground::Grass || !map.Walkable(x, y) || map.ProtectedRoad(x, y) ||
                        map.HousePlot(x, y))
                    {
                        return false;
                    }
                }
            }
            for (const auto& other : placed)
            {
                if (TileBounds(other.box).Distance(p) < clearance + .5f)
                {
                    return false;
                }
            }
            return true;
        };
        if (resources[ChestClosed]->loaded && resources[ChestOpen]->loaded)
        {
            for (int region = 0; region < int(RegionDefinitions().size()) && region < 4; ++region)
            {
                const auto& site = LandmarkSites()[region];
                Vec2 side(-site.facing.y, site.facing.x);
                Vec2 front = site.position + site.facing * 9.5f + side * 3.f;
                if (openGround(front, 1))
                {
                    chestSites.push_back({front, std::atan2(-site.facing.x, -site.facing.y), region});
                }
                std::vector<Candidate> spots;
                const auto& area = RegionDefinitions()[region];
                for (int y = int(area.centre.y - area.radius); y <= int(area.centre.y + area.radius); y += 2)
                {
                    for (int x = int(area.centre.x - area.radius); x <= int(area.centre.x + area.radius);
                         x += 2)
                    {
                        Vec2 p(x + .5f, y + .5f);
                        if (x < 2 || y < 2 || x >= LevelMap::Width - 2 || y >= LevelMap::Height - 2 ||
                            OuterRegionAt(p) != region || LandmarkClearingAt(p) ||
                            roads.Near(p, 8, nearestRoad) || !openGround(p, 1))
                        {
                            continue;
                        }
                        spots.push_back({p, 0, 0, Hash(map.Seed(), 900 + region, y * LevelMap::Width + x)});
                    }
                }
                std::sort(spots.begin(),
                          spots.end(),
                          [](const Candidate& a, const Candidate& b)
                          {
                              return a.tie < b.tie;
                          });
                int hidden = 0;
                for (const auto& spot : spots)
                {
                    bool apart = Squared(spot.point, site.position) > 30 * 30;
                    for (const auto& other : chestSites)
                    {
                        apart = apart && Squared(spot.point, other.position) > 35 * 35;
                    }
                    if (!apart)
                    {
                        continue;
                    }
                    chestSites.push_back({spot.point, float(spot.tie % 628) / 100.f, region});
                    if (++hidden == 2)
                    {
                        break;
                    }
                }
            }
            for (const auto& chest : chestSites)
            {
                // Keep later props off the chest's tile.
                placed.push_back({ChestClosed, chest.position, {chest.position, {.6f, .6f}}, false});
            }
        }

        // Region props: two kinds per outer region, scattered so the wilds are not empty.
        unsigned regionProps = 0;
        for (int region = 0; region < int(RegionDefinitions().size()) && region < 4; ++region)
        {
            const auto& area = RegionDefinitions()[region];
            std::vector<Candidate> spots;
            for (int y = int(area.centre.y - area.radius); y <= int(area.centre.y + area.radius); y += 3)
            {
                for (int x = int(area.centre.x - area.radius); x <= int(area.centre.x + area.radius); x += 3)
                {
                    Vec2 p(x + .5f, y + .5f);
                    if (x < 4 || y < 4 || x >= LevelMap::Width - 4 || y >= LevelMap::Height - 4 ||
                        OuterRegionAt(p) != region || LandmarkClearingAt(p) ||
                        map.At(x, y) != Ground::Grass || roads.Near(p, 5, nearestRoad))
                    {
                        continue;
                    }
                    auto tie = Hash(map.Seed(), 800 + region, y * LevelMap::Width + x);
                    spots.push_back({p, int(tie % 4), 0, tie});
                }
            }
            std::sort(spots.begin(),
                      spots.end(),
                      [](const Candidate& a, const Candidate& b)
                      {
                          return a.tie < b.tie;
                      });
            std::vector<Vec2> mine;
            int count = 0;
            for (const auto& spot : spots)
            {
                if (count >= 14)
                {
                    break;
                }
                bool apart = true;
                for (Vec2 other : mine)
                {
                    apart = apart && Squared(spot.point, other) > 12 * 12;
                }
                int resource = RegionFortressWall + region * 2 + count % 2;
                if (apart && place(resource, spot.point, spot.quarter, false))
                {
                    mine.push_back(spot.point);
                    ++count;
                }
            }
            regionProps += unsigned(count);
        }

        unsigned posts = 0, arrows = 0;
        if (resources[SignPost]->loaded && resources[SignArrow]->loaded)
        {
            const auto& config = resources[SignArrow]->config;
            const auto& heights = config.At("arrow_heights_m").array;
            const auto& maximum = config.At("bounds_m").At("max_xyz_blender").array;
            for (const auto& site : RoadSignSites())
            {
                if (!place(SignPost, site.position, 0, false))
                {
                    continue; // Do not move a fixed sign to a seed-dependent substitute site.
                }
                ++posts;
                const Actor* owner = &fieldProps.back();
                Vec2 a = VillageDefinitions()[site.first].centre,
                     b = VillageDefinitions()[site.second].centre;
                Vec2 tangent = Unit(b - a);
                int destinations[] = {site.first, site.second};
                for (size_t i = 0; i < (std::min)(size_t(2), heights.size()); ++i)
                {
                    Vec2 target = VillageDefinitions()[destinations[i]].centre;
                    Vec2 relative = target - a;
                    // Collinear villages use the road bearing; future off-road destinations use their centre.
                    bool onRoad = std::abs(relative.x * tangent.y - relative.y * tangent.x) < .01f;
                    Vec2 direction = onRoad ? tangent * (destinations[i] == site.first ? -1.f : 1.f)
                                            : Unit(target - site.position);
                    float yaw = std::atan2(-direction.y, direction.x); // GLB +X -> world destination.
                    Placement board;
                    board.owner = owner;
                    board.centre = site.position;
                    board.resource = SignArrow;
                    board.yaw = yaw;
                    board.elevation = heights[i].Number();
                    placements.push_back(board);
                    Vec2 tip = direction * (maximum[0].Number() + .12f);
                    signLabels.push_back({owner,
                                          tip,
                                          heights[i].Number() + maximum[2].Number() + .1f,
                                          destinations[i],
                                          direction.x - direction.y < 0});
                    ++arrows;
                    PerformanceProfiler::Get().WorldEvent(
                        "{\"event\":\"field_sign_arrow\",\"post_x\":" + std::to_string(site.position.x) +
                        ",\"post_z\":" + std::to_string(site.position.y) + ",\"destination_id\":\"" +
                        VillageDefinitions()[destinations[i]].id + "\",\"direction_x\":" +
                        std::to_string(direction.x) + ",\"direction_z\":" + std::to_string(direction.y) +
                        ",\"yaw\":" + std::to_string(yaw) +
                        ",\"height_m\":" + std::to_string(board.elevation) + "}");
                }
            }
        }

        auto roadside = [&](int resource, const VillageRoad& road, float along, int serial, float previous)
        {
            // Roads curve: measure `along` on the road itself and step sideways from the local direction.
            const auto& path = RoadPaths()[size_t(&road - VillageRoads().data())];
            std::vector<Candidate> candidates;
            int extent = resource == RestStop ? 8 : 6;
            for (int shift = -extent; shift <= extent; ++shift)
            {
                for (int offset = resource == RestStop ? 5 : 4; offset <= (resource == RestStop ? 11 : 12);
                     ++offset)
                {
                    for (int sign : {-1, 1})
                    {
                        float distance = along + shift;
                        if (previous >= 0 && (distance - previous < 20 || distance - previous > 30))
                        {
                            continue;
                        }
                        Vec2 tangent;
                        Vec2 base = path.At(distance, &tangent);
                        Vec2 p = base + Vec2(-tangent.y, tangent.x) * float(offset * sign);
                        if (VillageAt(p, 32) >= 0)
                        {
                            continue;
                        }
                        Vec2 facing = (roads.Near(p, 16, nearestRoad) ? nearestRoad : NearestRoad(p)) - p;
                        int quarter = int(std::round(std::atan2(-facing.x, -facing.y) / (skeletal::Pi / 2)));
                        auto tie = Hash(map.Seed(), serial, int(p.y) * LevelMap::Width + int(p.x));
                        float score = std::abs(float(shift)) * .2f + float(tie & 65535u) / 65535.f * 3 +
                                      (offset > (resource == RestStop ? 9 : 7) ? 10.f : 0.f);
                        candidates.push_back({p, quarter, score, tie, distance});
                    }
                }
            }
            std::sort(candidates.begin(),
                      candidates.end(),
                      [](const Candidate& x, const Candidate& y)
                      {
                          return x.score != y.score ? x.score < y.score : x.tie < y.tie;
                      });
            for (const auto& candidate : candidates)
            {
                if (place(resource, candidate.point, candidate.quarter, false))
                {
                    return candidate.along;
                }
            }
            return -1.f;
        };
        unsigned cairns = 0, rests = 0;
        bool allRoadCounts = true;
        for (size_t i = 0; i < VillageRoads().size(); ++i)
        {
            unsigned cairnsBefore = cairns;
            float previous = -1;
            for (int n = 0; n < 4; ++n)
            {
                float result =
                    roadside(Cairn, VillageRoads()[i], float(36 + n * 24), int(i * 4 + n), previous);
                if (result >= 0)
                {
                    ++cairns;
                    previous = result;
                }
            }
            bool restPlaced = roadside(RestStop, VillageRoads()[i], 72, 100 + int(i), -1) >= 0;
            rests += restPlaced;
            unsigned roadCairns = cairns - cairnsBefore;
            allRoadCounts = allRoadCounts && roadCairns >= 3 && roadCairns <= 5;
            PerformanceProfiler::Get().WorldEvent(
                "{\"event\":\"field_road_props\",\"first_id\":\"" +
                std::string(VillageDefinitions()[VillageRoads()[i].first].id) + "\",\"second_id\":\"" +
                VillageDefinitions()[VillageRoads()[i].second].id + "\",\"cairns\":" +
                std::to_string(roadCairns) + ",\"rest_stop\":" + (restPlaced ? "true" : "false") + "}");
        }

        unsigned sights = 0;
        int target =
            12 + int(Hash(map.Seed(), RuinedTower, 0) % 5); // the larger map holds twice as many sights
        std::array<std::vector<Candidate>, 4> candidates;
        for (int type = 0; type < 4; ++type)
        {
            int resource = RuinedTower + type;
            const auto& r = *resources[resource];
            if (!r.loaded)
            {
                continue;
            }
            for (int y = 3; y < LevelMap::Height - 3; ++y)
            {
                for (int x = 3; x < LevelMap::Width - 3; ++x)
                {
                    Vec2 p(x + .5f, y + .5f);
                    float farthest = resource == AbandonedCart ? 8.f : 15.f;
                    if (map.At(x, y) != Ground::Grass || VillageAt(p, 32) >= 0 ||
                        !roads.Near(p, farthest + .01f, nearestRoad))
                    {
                        continue;
                    }
                    Vec2 facing = nearestRoad - p;
                    float distance = std::sqrt(Squared(p, nearestRoad));
                    if (distance < (resource == AbandonedCart ? 4 : 6) || distance > farthest)
                    {
                        continue;
                    }
                    int quarter = int(std::round(std::atan2(-facing.x, -facing.y) / (skeletal::Pi / 2)));
                    auto box = Bounds(r.config.At("bounds_m"), p, quarter);
                    if (valid(resource, p, box, true))
                    {
                        auto tie = Hash(map.Seed(), resource, y * LevelMap::Width + x);
                        candidates[type].push_back({p, quarter, 0, tie});
                    }
                }
            }
            std::sort(candidates[type].begin(),
                      candidates[type].end(),
                      [](const Candidate& x, const Candidate& y)
                      {
                          return x.tie < y.tie;
                      });
        }
        std::array<int, 4> sightCounts{};
        for (int n = 0; n < target; ++n)
        {
            bool done = false;
            for (int attempt = 0; attempt < 4 && !done; ++attempt)
            {
                int type = (n % 4 + attempt) % 4;
                if (sightCounts[type] >= 5)
                {
                    continue;
                }
                for (const auto& candidate : candidates[type])
                {
                    if (place(RuinedTower + type, candidate.point, candidate.quarter, true))
                    {
                        ++sights;
                        ++sightCounts[type];
                        done = true;
                        break;
                    }
                }
            }
        }
        size_t spawnBefore = map.SpawnCells().size();
        map.RefreshSpawnCells();
        double placementMs =
            std::chrono::duration<double, std::milli>(PerformanceProfiler::Clock::now() - buildStart).count();
        std::string typeCounts = "{";
        for (int type = 0; type < 4; ++type)
        {
            typeCounts += (type ? ",\"" : "\"") + std::string(ResourceKey(RuinedTower + type)) +
                          "\":" + std::to_string(sightCounts[type]);
        }
        typeCounts += "}";
        bool complete = posts == 15 && arrows == 30 && allRoadCounts && rests == 5 &&
                        sights == unsigned(target) && landmarks == 4;
        PerformanceProfiler::Get().WorldEvent(
            "{\"event\":\"field_props_placement\",\"seed\":" + std::to_string(map.Seed()) +
            ",\"signposts_placed\":" + std::to_string(posts) +
            ",\"signposts_expected\":15,\"arrow_boards\":" + std::to_string(arrows) +
            ",\"cairns\":" + std::to_string(cairns) + ",\"rest_stops\":" + std::to_string(rests) +
            ",\"sights_target\":" + std::to_string(target) + ",\"sights_placed\":" + std::to_string(sights) +
            ",\"cleared_tree_tiles\":" + std::to_string(clearedTrees) + ",\"landmarks\":" +
            std::to_string(landmarks) + ",\"region_props\":" + std::to_string(regionProps) +
            ",\"chests\":" + std::to_string(chestSites.size()) + ",\"waystones\":" +
            std::to_string(std::count_if(waystoneSites.begin(),
                                         waystoneSites.end(),
                                         [](const TravelSite& t)
                                         {
                                             return t.placed;
                                         })) +
            ",\"sight_type_counts\":" + typeCounts + ",\"complete\":" + (complete ? "true" : "false") +
            ",\"placement_cpu_ms\":" + std::to_string(placementMs) + ",\"spawn_candidates_pruned\":" +
            std::to_string(spawnBefore - map.SpawnCells().size()) + ",\"all_walkable_connected\":" +
            (map.WalkableCount() == map.ReachableCount() ? "true" : "false") + "}");
        RebuildChunks();
    }

    std::vector<WorldSet::SignLabel> WorldSet::SignLabels(Vec2 player) const
    {
        std::vector<SignLabel> result;
        if (!Enabled(FieldProps))
        {
            return result;
        }
        for (auto label : signLabels)
        {
            if (label.owner->IsActive() && label.owner->IsVisible() &&
                Squared(player, label.owner->GetPosition()) <= 36)
            {
                label.position = label.owner->GetPosition() + label.position;
                result.push_back(label);
            }
        }
        return result;
    }
} // namespace tutorial
