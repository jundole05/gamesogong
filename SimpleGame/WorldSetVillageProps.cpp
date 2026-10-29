#include "WorldSet.h"
#include <algorithm>
#include <cmath>
#include <queue>

namespace tutorial
{
    namespace
    {
        constexpr float VillageRadius = 32;

        float Squared(Vec2 a, Vec2 b)
        {
            Vec2 d = a - b;
            return d.x * d.x + d.y * d.y;
        }

        std::uint32_t Hash(std::uint32_t seed, int village, int slot, int tile)
        {
            std::uint32_t value = seed ^ 0x50524f50u;
            for (int n : {village, slot, tile})
            {
                value = (value ^ std::uint32_t(n)) * 16777619u;
            }
            return value;
        }

        Vec2 Rotate(Vec2 p, float yaw)
        {
            float c = std::cos(yaw), s = std::sin(yaw);
            return {c * p.x - s * p.y, -s * p.x - c * p.y};
        }

        struct Footprint
        {
            Vec2 centre, half;

            float Distance(Vec2 p) const
            {
                float x = (std::max)(0.f, std::abs(p.x - centre.x) - half.x);
                float y = (std::max)(0.f, std::abs(p.y - centre.y) - half.y);
                return std::sqrt(x * x + y * y);
            }

            bool Intersects(const Footprint& other) const
            {
                return std::abs(centre.x - other.centre.x) < half.x + other.half.x + .25f &&
                       std::abs(centre.y - other.centre.y) < half.y + other.half.y + .25f;
            }
        };

        Footprint Bounds(const ManifestJson& bounds, Vec2 origin, int quarter)
        {
            const auto& lo = bounds.At("min_xyz_blender").array;
            const auto& hi = bounds.At("max_xyz_blender").array;
            Vec2 mid((lo[0].Number() + hi[0].Number()) / 2, (lo[1].Number() + hi[1].Number()) / 2);
            Vec2 half(bounds.At("width_x").Number() / 2, bounds.At("depth_front_back").Number() / 2);
            if (quarter % 2)
            {
                std::swap(half.x, half.y);
            }
            return {origin + Rotate(mid, quarter * skeletal::Pi / 2), half};
        }

        // Distance uses the conservative tile footprint too: the collider must not touch a resident.
        Footprint TileBounds(Footprint box)
        {
            Vec2 lo(std::floor(box.centre.x - box.half.x), std::floor(box.centre.y - box.half.y));
            Vec2 hi(std::ceil(box.centre.x + box.half.x), std::ceil(box.centre.y + box.half.y));
            return {(lo + hi) * .5f, (hi - lo) * .5f};
        }

        bool NpcSafe(Footprint box, float height, const std::vector<Vec2>& npcs)
        {
            Footprint collider = TileBounds(box);
            float halfSum = box.half.x + box.half.y;
            for (Vec2 npc : npcs)
            {
                if (collider.Distance(npc) < 1.5f)
                {
                    return false;
                }
                if (height <= 1)
                {
                    continue;
                }
                Vec2 d = box.centre - npc;
                float along = (d.x + d.y) / 1.41421356f;
                float side = std::abs(d.x - d.y) / 1.41421356f;
                float extent = halfSum / 1.41421356f;
                if (along + extent > 0 && along - extent < 3 && side < 1.5f + extent)
                {
                    return false; // No tall prop in the camera-facing three-metre corridor.
                }
                float sx = 39 * (d.x - d.y), sy = 19.5f * (d.x + d.y);
                if (along + extent > 0 && std::abs(sx) < 24 + 39 * halfSum &&
                    sy + 19.5f * halfSum > -2 * 47.76505f && sy - 19.5f * halfSum - height * 47.76505f < 0)
                {
                    return false; // Also protect the projected body behind taller, more distant props.
                }
            }
            return true;
        }

        std::vector<int> SurfaceDistance(const LevelMap& map, bool water)
        {
            std::vector<int> distance(LevelMap::CellCount, LevelMap::CellCount);
            std::queue<int> queue;
            for (int y = 0; y < LevelMap::Height; ++y)
            {
                for (int x = 0; x < LevelMap::Width; ++x)
                {
                    if (water ? map.At(x, y) == Ground::Water : map.Walkable(x, y))
                    {
                        int at = y * LevelMap::Width + x;
                        distance[at] = 0;
                        queue.push(at);
                    }
                }
            }
            while (!queue.empty())
            {
                int at = queue.front();
                queue.pop();
                for (Vec2 d : {Vec2(1, 0), Vec2(-1, 0), Vec2(0, 1), Vec2(0, -1)})
                {
                    int x = at % LevelMap::Width + int(d.x), y = at / LevelMap::Width + int(d.y);
                    if (x < 0 || y < 0 || x >= LevelMap::Width || y >= LevelMap::Height)
                    {
                        continue;
                    }
                    int next = y * LevelMap::Width + x;
                    if (distance[next] > distance[at] + 1)
                    {
                        distance[next] = distance[at] + 1;
                        queue.push(next);
                    }
                }
            }
            return distance;
        }

        Vec2 RoadPoint(Vec2 p, Vec2 village)
        {
            std::vector<Vec2> choices{{p.x, 18.5f},
                                      {152.5f, p.y},
                                      {296.5f, p.y},
                                      {(std::max)(140.5f, p.x), 162.5f},
                                      {(std::max)(village.x - 3, (std::min)(village.x + 3, p.x)),
                                       (std::max)(village.y - 3, (std::min)(village.y + 3, p.y))}};
            return *std::min_element(choices.begin(),
                                     choices.end(),
                                     [&](Vec2 a, Vec2 b)
                                     {
                                         return Squared(a, p) < Squared(b, p);
                                     });
        }
    } // namespace

    void WorldSet::BuildVillageProps(LevelMap& map,
                                     const std::vector<Vec2>& standingNpcs,
                                     const std::vector<Vec2>& protectedPoints)
    {
        if (!ready || !villageProps.empty())
        {
            return;
        }
        villageProps.reserve(4 * 18); // Placement owners stay stable throughout this build.
        auto toWater = SurfaceDistance(map, true), toLand = SurfaceDistance(map, false);
        const wchar_t* names[] = {L"버섯 무리", L"통나무 의자", L"덩굴 등",   L"새집",      L"장작 더미",
                                  L"갈대 무리", L"나룻배",      L"징검돌",    L"생선 덕대", L"건초 더미",
                                  L"돛단배",    L"그물 틀",     L"밧줄 더미", L"부표",      L"계류 말뚝",
                                  L"우물",      L"화로와 모루", L"깃발",      L"돌담",      L"손수레"};

        static_assert(sizeof(names) / sizeof(*names) == EmberCart - PineMushrooms + 1, "prop names");

        struct Existing
        {
            int resource;
            Vec2 origin;
            Footprint box;
            float height;
        };

        std::vector<Existing> existing;
        std::vector<Vec2> entrances;
        for (size_t i = 0; i < entranceValid.size(); ++i)
        {
            if (entranceValid[i])
            {
                entrances.push_back(houseEntrances[i]);
            }
        }

        struct House
        {
            int role;
            Footprint box;
        };

        std::array<std::vector<House>, 5> houses;
        for (const auto& item : placements)
        {
            if (BuildingResource(item.resource))
            {
                houses[NearestVillage(item.centre)].push_back(
                    {item.villageSlot,
                     TileBounds(Bounds(resources[item.resource]->config.At("bounds_m"),
                                       item.centre,
                                       int(std::round(item.yaw / (skeletal::Pi / 2)))))});
            }
        }
        for (int village = 1; village <= 4; ++village)
        {
            int target = 12 + int(Hash(map.Seed(), village, 0, 0) % 7);
            unsigned placed = 0, npcRelocated = 0, npcRejected = 0;
            std::array<int, 5> counts{};
            Vec2 centre = VillageDefinitions()[village].centre;
            for (int slot = 0; slot < target; ++slot)
            {
                // All five types first; unique well/forge are never used as filler.
                int type = village == 4 && slot >= 5 ? 2 + (slot - 5) % 3 : slot % 5;
                bool done = false, avoidedNpc = false;
                for (int attempt = 0; attempt < 5 && !done; ++attempt)
                {
                    int local = (type + attempt) % 5, resource = PineMushrooms + (village - 1) * 5 + local;
                    auto& r = *resources[resource];
                    if (!r.loaded || (village == 4 && local <= 1 && counts[local]))
                    {
                        continue;
                    }
                    const auto& bounds = r.config.At("bounds_m");
                    std::string surface = r.config.At("placement").String();

                    struct Candidate
                    {
                        Vec2 point;
                        Footprint box;
                        int quarter;
                        float score;
                        std::uint32_t tie;
                    };

                    std::vector<Candidate> candidates;
                    for (int y = (std::max)(1, int(centre.y) - 32);
                         y <= (std::min)(LevelMap::Height - 2, int(centre.y) + 32);
                         ++y)
                    {
                        for (int x = (std::max)(1, int(centre.x) - 32);
                             x <= (std::min)(LevelMap::Width - 2, int(centre.x) + 32);
                             ++x)
                        {
                            Vec2 p(x + .5f, y + .5f);
                            if (VillageAt(p, VillageRadius) != village)
                            {
                                continue;
                            }
                            int at = y * LevelMap::Width + x;
                            bool wet = map.At(x, y) == Ground::Water;
                            if ((surface == "land" && (wet || !map.CanStand(p))) ||
                                ((surface == "water" || surface == "sea" || surface == "shallow water") &&
                                 !wet) ||
                                (surface == "sea" && (x < LevelMap::SeaLeft || x > LevelMap::SeaRight ||
                                                      y < LevelMap::SeaStart)) ||
                                // No bathymetry: the near-shore allowance includes the stone line half-length.
                                (surface == "shallow water" &&
                                 toLand[at] > 2 + int(std::ceil((std::max)(r.width, r.depth) / 2))) ||
                                (surface == "water edge" && (wet ? toLand[at] : toWater[at]) != 1))
                            {
                                continue;
                            }
                            int role = resource == EmberForge    ? 3
                                       : resource == EmberCart   ? 2
                                       : resource == EmberBanner ? 0
                                                                 : -1;
                            float building = 1e4f;
                            Vec2 buildingPoint = centre;
                            for (const auto& house : houses[village])
                            {
                                float d = house.box.Distance(p);
                                if ((role < 0 || house.role == role) && d < building)
                                {
                                    building = d;
                                    buildingPoint = house.box.centre;
                                }
                            }
                            Vec2 road = RoadPoint(p, centre), direction = buildingPoint - p;
                            float roadDistance = std::sqrt(Squared(road, p));
                            float score = std::abs(building - 2);
                            if (resource == PineLogBench || resource == PineVineLantern)
                            {
                                direction = road - p;
                                score = std::abs(roadDistance - 2) + building * .25f;
                            }
                            if (resource == AmberReeds || resource == MistMooringPost)
                            {
                                score = building * .2f;
                            }
                            if (resource == AmberFishRack)
                            {
                                score += .5f * std::abs(float(toWater[at]) - 2);
                            }
                            if (resource == AmberRowboat)
                            {
                                Vec2 radial = p - LevelMap::AmberLake();
                                direction = {radial.y, -radial.x};
                            }
                            if (resource == AmberSteppingStones)
                            {
                                direction = LevelMap::AmberLake() - p;
                                score = std::abs(float(toLand[at]) - 2) + building * .1f;
                            }
                            if (surface == "sea")
                            {
                                direction = {1, 0}; // Along the straight harbour shore/dock frontage.
                                float dock = 1e4f;
                                for (const auto& house : houses[village])
                                {
                                    if (house.role == 0)
                                    {
                                        dock = house.box.Distance(p);
                                    }
                                }
                                score = std::abs(dock - (resource == MistSailboat ? 4.f : 7.f));
                            }
                            if (resource == EmberWell)
                            {
                                direction = centre - p;
                                score = std::abs(std::sqrt(Squared(p, centre)) - 7);
                            }
                            if (resource == EmberBanner && slot % 2)
                            {
                                direction = road - p;
                                score = std::abs(roadDistance - 2) + building * .1f;
                            }
                            if (resource == EmberStoneWall)
                            {
                                direction = centre - p;
                                score = std::abs(std::sqrt(Squared(p, centre)) - 26);
                            }
                            int quarter =
                                int(std::round(std::atan2(-direction.x, -direction.y) / (skeletal::Pi / 2)));
                            Footprint box = Bounds(bounds, p, quarter);
                            // Align the footprint, including asymmetric origins, to the minimum tile cover.
                            // Otherwise a 1.1m-wide mesh at a half-tile pivot unnecessarily blocks three tiles.
                            auto align = [](float position, float half)
                            {
                                float offset = int(std::ceil(half * 2)) % 2 ? .5f : 0.f;
                                return std::round(position - offset) + offset;
                            };
                            Vec2 shift =
                                Vec2(align(box.centre.x, box.half.x), align(box.centre.y, box.half.y)) -
                                box.centre;
                            p = p + shift;
                            box.centre = box.centre + shift;
                            Footprint collider = TileBounds(box);
                            bool safe = true;
                            for (int ty = int(collider.centre.y - collider.half.y);
                                 ty < int(collider.centre.y + collider.half.y);
                                 ++ty)
                            {
                                for (int tx = int(collider.centre.x - collider.half.x);
                                     tx < int(collider.centre.x + collider.half.x);
                                     ++tx)
                                {
                                    Ground tile = map.At(tx, ty);
                                    safe = safe && tx > 0 && ty > 0 && tx < LevelMap::Width - 1 &&
                                           ty < LevelMap::Height - 1 && !map.HousePlot(tx, ty) &&
                                           VillageAt({tx + .5f, ty + .5f}, VillageRadius) == village &&
                                           (surface == "land" ? tile == Ground::Grass
                                            : surface == "water edge"
                                                ? tile == Ground::Grass || tile == Ground::Water
                                                : tile == Ground::Water) &&
                                           (tile == Ground::Water || !map.ProtectedRoad(tx, ty)) &&
                                           (surface != "sea" ||
                                            (tx >= LevelMap::SeaLeft && tx <= LevelMap::SeaRight &&
                                             ty >= LevelMap::SeaStart));
                                }
                            }
                            if (safe)
                            {
                                std::uint32_t tie = Hash(map.Seed(), village, slot, at);
                                // Seed changes the preferred area, rather than just exact-distance ties.
                                score += float(tie & 65535u) / 65535.f * 3;
                                candidates.push_back({p, box, quarter, score, tie});
                            }
                        }
                    }
                    std::sort(candidates.begin(),
                              candidates.end(),
                              [](const Candidate& a, const Candidate& b)
                              {
                                  return a.score != b.score ? a.score < b.score : a.tie < b.tie;
                              });
                    for (const auto& candidate : candidates)
                    {
                        Footprint collider = TileBounds(candidate.box);
                        bool safe = true;
                        for (const auto& other : existing)
                        {
                            safe =
                                safe && !collider.Intersects(TileBounds(other.box)) &&
                                (other.resource != resource || Squared(candidate.point, other.origin) >= 9);
                        }
                        for (Vec2 entrance : entrances)
                        {
                            safe = safe && collider.Distance(entrance) >= 2;
                        }
                        for (Vec2 point : protectedPoints)
                        {
                            safe = safe && collider.Distance(point) >= .35f;
                        }
                        if (!safe)
                        {
                            continue;
                        }
                        if (!NpcSafe(candidate.box, r.height, standingNpcs))
                        {
                            ++npcRejected;
                            avoidedNpc = true;
                            continue;
                        }
                        if (!map.ReserveProp(candidate.box.centre, candidate.box.half))
                        {
                            continue;
                        }
                        villageProps.emplace_back(ActorKind::Prop,
                                                  candidate.point,
                                                  names[resource - PineMushrooms]);
                        auto& actor = villageProps.back();
                        float yaw = candidate.quarter * skeletal::Pi / 2;
                        actor.SetRotation(yaw);
                        actor.SetRenderHalfExtent(
                            {(r.width + r.depth) * 39, r.height * 48 + (r.width + r.depth) * 20});
                        Placement item;
                        item.owner = &actor;
                        item.centre = candidate.point;
                        item.resource = resource;
                        item.yaw = yaw;
                        placements.push_back(item);
                        existing.push_back({resource, candidate.point, candidate.box, r.height});
                        ++counts[local];
                        ++placed;
                        npcRelocated += avoidedNpc;
                        done = true;
                        PerformanceProfiler::Get().WorldEvent(
                            "{\"event\":\"village_prop_placement\",\"village\":" + std::to_string(village) +
                            ",\"slot\":" + std::to_string(slot) + ",\"resource\":\"" + ResourceKey(resource) +
                            "\",\"resource_path\":\"" + r.config.At("glb").String() +
                            "\",\"x\":" + std::to_string(candidate.point.x) + ",\"z\":" +
                            std::to_string(candidate.point.y) + ",\"yaw\":" + std::to_string(yaw) +
                            ",\"npc_relocated\":" + (avoidedNpc ? "true" : "false") + "}");
                        break;
                    }
                }
            }
            unsigned violations = 0;
            for (const auto& item : existing)
            {
                if (NearestVillage(item.origin) == village && !NpcSafe(item.box, item.height, standingNpcs))
                {
                    ++violations;
                }
            }
            std::string typeCounts = "{";
            unsigned typesPlaced = 0;
            for (int type = 0; type < 5; ++type)
            {
                typesPlaced += counts[type] > 0;
                typeCounts += (type ? ",\"" : "\"") +
                              std::string(ResourceKey(PineMushrooms + (village - 1) * 5 + type)) +
                              "\":" + std::to_string(counts[type]);
            }
            typeCounts += "}";
            PerformanceProfiler::Get().WorldEvent(
                "{\"event\":\"village_props_placement\",\"seed\":" + std::to_string(map.Seed()) +
                ",\"village\":" + std::to_string(village) + ",\"target\":" + std::to_string(target) +
                ",\"placed\":" + std::to_string(placed) + ",\"npc_relocated\":" +
                std::to_string(npcRelocated) + ",\"npc_candidates_rejected\":" + std::to_string(npcRejected) +
                ",\"npc_violations\":" + std::to_string(violations) +
                ",\"types_placed\":" + std::to_string(typesPlaced) + ",\"type_counts\":" + typeCounts +
                ",\"within_requested_count\":" + (placed >= 12 && placed <= 18 ? "true" : "false") + "}");
        }
        RebuildChunks();
    }
} // namespace tutorial
