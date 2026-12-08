#include "stdafx.h"
#include "LevelMap.h"
#include "PerformanceProfiler.h"
#include <algorithm>
#include <cmath>
#include <queue>
#include <random>

namespace tutorial
{
    Vec2 LevelMap::Camp()
    {
        return RiverfordPlace({8.5f, 18.5f});
    }

    void LevelMap::BuildRoadCells()
    {
        roadCells.assign(CellCount, 0);
        for (const auto& path : RoadPaths())
        {
            for (Vec2 p : path.points)
            {
                for (int dy = -1; dy <= 1; ++dy)
                {
                    for (int dx = -1; dx <= 1; ++dx)
                    {
                        int x = int(p.x) + dx, y = int(p.y) + dy;
                        if (x > 0 && y > 0 && x < Width - 1 && y < Height - 1)
                        {
                            roadCells[y * Width + x] = 1;
                        }
                    }
                }
            }
        }
    }

    Ground LevelMap::At(int x, int y) const
    {
        if (x < 0 || y < 0 || x >= Width || y >= Height)
        {
            return Ground::Rock;
        }

        return cells[y * Width + x];
    }

    bool LevelMap::Walkable(int x, int y) const
    {
        Ground tile = At(x, y);
        if ((houseCollision && HousePlot(x, y)) ||
            (x >= 0 && y >= 0 && x < Width && y < Height && propPlots[y * Width + x]))
        {
            return false;
        }
        return tile == Ground::Grass || tile == Ground::Path || tile == Ground::Bridge;
    }

    bool LevelMap::HousePlot(int x, int y) const
    {
        return x >= 0 && y >= 0 && x < Width && y < Height && housePlots[y * Width + x] != 0;
    }

    void LevelMap::ClearHousePlots(bool collision)
    {
        housePlots.assign(CellCount, 0);
        propPlots.assign(CellCount, 0);
        houseCollision = collision;
        reachableCount = -1; // walkability changed: the next reservation re-counts the whole map
    }

    bool LevelMap::ProtectedRoad(int x, int y) const
    {
        if (x >= 0 && y >= 0 && x < Width && y < Height && roadCells.size() == size_t(CellCount) &&
            roadCells[y * Width + x])
        {
            return true;
        }
        for (const auto& village : VillageDefinitions())
        {
            if (std::abs(x + .5f - village.centre.x) <= 3 && std::abs(y + .5f - village.centre.y) <= 3)
            {
                return true;
            }
        }
        return false;
    }

    bool LevelMap::FixedWater(int x, int y) const
    {
        if (x < 0 || y < 0 || x >= Width || y >= Height)
        {
            return false;
        }
        if (x >= SeaLeft && x <= SeaRight && y >= SeaStart)
        {
            return true;
        }
        Vec2 d = Vec2(x + .5f, y + .5f) - AmberLake();
        return d.x * d.x + d.y * d.y < 64 && !ProtectedRoad(x, y);
    }

    bool LevelMap::ReserveHouse(Vec2 centre,
                                Vec2 halfSize,
                                const std::vector<Vec2>& protectedPoints,
                                bool allowWater)
    {
        int x0 = int(std::floor(centre.x - halfSize.x)), x1 = int(std::ceil(centre.x + halfSize.x)) - 1;
        int y0 = int(std::floor(centre.y - halfSize.y)), y1 = int(std::ceil(centre.y + halfSize.y)) - 1;
        if (x0 < 1 || y0 < 1 || x1 >= Width - 1 || y1 >= Height - 1)
        {
            return false;
        }
        // Reserve the whole conservative roof bound and a walkable apron between houses.
        for (int y = y0 - 1; y <= y1 + 1; ++y)
        {
            for (int x = x0 - 1; x <= x1 + 1; ++x)
            {
                if (HousePlot(x, y))
                {
                    return false;
                }
            }
        }
        for (int y = y0; y <= y1; ++y)
        {
            for (int x = x0; x <= x1; ++x)
            {
                if (ProtectedRoad(x, y) || (!Walkable(x, y) && !(allowWater && At(x, y) == Ground::Water)) ||
                    At(x, y) == Ground::Bridge)
                {
                    return false;
                }
            }
        }
        for (Vec2 p : protectedPoints)
        {
            if (p.x >= x0 - .3f && p.x <= x1 + 1.3f && p.y >= y0 - .3f && p.y <= y1 + 1.3f)
            {
                return false;
            }
        }
        ChangedArea area{x0, y0, x1, y1, CountWalkable(x0, y0, x1, y1)};
        for (int y = y0; y <= y1; ++y)
        {
            for (int x = x0; x <= x1; ++x)
            {
                housePlots[y * Width + x] = 1;
            }
        }
        if (!KeepsConnected(area))
        {
            for (int y = y0; y <= y1; ++y)
            {
                for (int x = x0; x <= x1; ++x)
                {
                    housePlots[y * Width + x] = 0;
                }
            }
            return false;
        }
        return true;
    }

    int LevelMap::CountWalkable(int x0, int y0, int x1, int y1) const
    {
        int count = 0;
        for (int y = y0; y <= y1; ++y)
        {
            for (int x = x0; x <= x1; ++x)
            {
                count += Walkable(x, y);
            }
        }
        return count;
    }

    bool LevelMap::LocalConnected(const ChangedArea& area) const
    {
        // Any old route through the changed tiles entered and left it through the ring of tiles
        // around it, so if every walkable tile of that ring (and of the area) still reaches the others
        // nearby, the whole map is still connected. Unproven cases fall back to the full search.
        constexpr int Margin = 16;
        int wx0 = (std::max)(0, area.x0 - Margin), wx1 = (std::min)(Width - 1, area.x1 + Margin);
        int wy0 = (std::max)(0, area.y0 - Margin), wy1 = (std::min)(Height - 1, area.y1 + Margin);
        int ww = wx1 - wx0 + 1;
        std::vector<int> seeds;
        int ringSeed = -1;
        for (int y = area.y0 - 1; y <= area.y1 + 1; ++y)
        {
            for (int x = area.x0 - 1; x <= area.x1 + 1; ++x)
            {
                if (x < wx0 || y < wy0 || x > wx1 || y > wy1 || !Walkable(x, y))
                {
                    continue;
                }
                int at = (y - wy0) * ww + (x - wx0);
                seeds.push_back(at);
                if (ringSeed < 0 && (x < area.x0 || x > area.x1 || y < area.y0 || y > area.y1))
                {
                    ringSeed = at;
                }
            }
        }
        if (seeds.empty())
        {
            return true;
        }
        if (ringSeed < 0)
        {
            return false; // only changed tiles are walkable here: let the full search decide
        }
        std::vector<unsigned char> seen(size_t(ww * (wy1 - wy0 + 1)), 0);
        std::vector<int> pending{ringSeed};
        seen[ringSeed] = 1;
        while (!pending.empty())
        {
            int at = pending.back();
            pending.pop_back();
            int x = wx0 + at % ww, y = wy0 + at / ww;
            for (int k = 0; k < 4; ++k)
            {
                int nx = x + (k == 0) - (k == 1), ny = y + (k == 2) - (k == 3);
                if (nx < wx0 || ny < wy0 || nx > wx1 || ny > wy1 || !Walkable(nx, ny))
                {
                    continue;
                }
                int next = (ny - wy0) * ww + (nx - wx0);
                if (!seen[next])
                {
                    seen[next] = 1;
                    pending.push_back(next);
                }
            }
        }
        for (int at : seeds)
        {
            if (!seen[at])
            {
                return false;
            }
        }
        return true;
    }

    bool LevelMap::KeepsConnected(const ChangedArea& area)
    {
        int walkableAfter =
            walkableCount - area.walkableBefore + CountWalkable(area.x0, area.y0, area.x1, area.y1);
        if (reachableCount == walkableCount && LocalConnected(area))
        {
            walkableCount = reachableCount = walkableAfter;
            return true;
        }
        auto distance = Distances(Camp());
        int reachable = 0, walkable = 0;
        for (int y = 0; y < Height; ++y)
        {
            for (int x = 0; x < Width; ++x)
            {
                walkable += Walkable(x, y);
                reachable += distance[y * Width + x] >= 0;
            }
        }
        if (reachable != walkable)
        {
            return false;
        }
        reachableCount = reachable;
        walkableCount = walkable;
        return true;
    }

    bool LevelMap::ReserveProp(Vec2 centre, Vec2 halfSize)
    {
        return ReservePropArea(centre, halfSize, nullptr);
    }

    bool LevelMap::ReservePropArea(Vec2 centre, Vec2 halfSize, const ChangedArea* changed)
    {
        int x0 = int(std::floor(centre.x - halfSize.x)), x1 = int(std::ceil(centre.x + halfSize.x)) - 1;
        int y0 = int(std::floor(centre.y - halfSize.y)), y1 = int(std::ceil(centre.y + halfSize.y)) - 1;
        if (x0 < 1 || y0 < 1 || x1 >= Width - 1 || y1 >= Height - 1)
        {
            return false;
        }
        int land = 0;
        for (int y = y0; y <= y1; ++y)
        {
            for (int x = x0; x <= x1; ++x)
            {
                Ground tile = At(x, y);
                if (HousePlot(x, y) || propPlots[y * Width + x] ||
                    (tile != Ground::Grass && tile != Ground::Water) ||
                    (tile != Ground::Water && ProtectedRoad(x, y)))
                {
                    return false;
                }
                land += tile != Ground::Water;
            }
        }
        // A caller that already changed tiles (cleared trees) passes the larger area it touched.
        ChangedArea area = changed ? *changed : ChangedArea{x0, y0, x1, y1, CountWalkable(x0, y0, x1, y1)};
        for (int y = y0; y <= y1; ++y)
        {
            for (int x = x0; x <= x1; ++x)
            {
                propPlots[y * Width + x] = 1;
            }
        }
        if (!land && !changed)
        {
            return true; // Water remains water; no walkability changed.
        }
        if (!KeepsConnected(area))
        {
            for (int y = y0; y <= y1; ++y)
            {
                for (int x = x0; x <= x1; ++x)
                {
                    propPlots[y * Width + x] = 0;
                }
            }
            return false;
        }
        return true;
    }

    bool LevelMap::ReserveFieldProp(Vec2 centre, Vec2 halfSize, bool clearTrees, unsigned& removedTrees)
    {
        removedTrees = 0;
        if (!clearTrees)
        {
            return ReserveProp(centre, halfSize);
        }
        int x0 = int(std::floor(centre.x - halfSize.x)) - 2, x1 = int(std::ceil(centre.x + halfSize.x)) + 1;
        int y0 = int(std::floor(centre.y - halfSize.y)) - 2, y1 = int(std::ceil(centre.y + halfSize.y)) + 1;
        if (x0 < 1 || y0 < 1 || x1 >= Width - 1 || y1 >= Height - 1)
        {
            return false;
        }
        ChangedArea area{x0, y0, x1, y1, CountWalkable(x0, y0, x1, y1)};
        std::vector<int> cleared;
        for (int y = y0; y <= y1; ++y)
        {
            for (int x = x0; x <= x1; ++x)
            {
                if (At(x, y) == Ground::Water || At(x, y) == Ground::Bridge || ProtectedRoad(x, y) ||
                    HousePlot(x, y) || propPlots[y * Width + x] || VillageAt({x + .5f, y + .5f}, 32) >= 0)
                {
                    return false;
                }
                if (At(x, y) == Ground::Tree)
                {
                    cleared.push_back(y * Width + x);
                }
            }
        }
        for (int at : cleared)
        {
            cells[at] = Ground::Grass;
        }
        if (!ReservePropArea(centre, halfSize, &area))
        {
            for (int at : cleared)
            {
                cells[at] = Ground::Tree;
            }
            return false;
        }
        removedTrees = unsigned(cleared.size());
        return true;
    }

    void LevelMap::RefreshSpawnCells()
    {
        spawnCells.erase(std::remove_if(spawnCells.begin(),
                                        spawnCells.end(),
                                        [&](Vec2 point)
                                        {
                                            return !CanStand(point);
                                        }),
                         spawnCells.end());
    }

    bool LevelMap::CanStand(Vec2 position) const
    {
        PerformanceProfiler::Get().Count(PerfCounter::CollisionTests);
        // Test the player's entire footprint, not only the tile under its centre.
        constexpr float radius = .22f;
        for (float y : {-radius, radius})
        {
            for (float x : {-radius, radius})
            {
                if (!Walkable(int(std::floor(position.x + x)), int(std::floor(position.y + y))))
                {
                    return false;
                }
            }
        }

        return true;
    }

    Vec2 LevelMap::Move(Vec2 position, Vec2 delta) const
    {
        ProfileScope scope(PerfStage::CollisionMovement);
        int steps = (std::max)(1, int(std::sqrt(delta.x * delta.x + delta.y * delta.y) / .08f) + 1);
        delta = delta * (1.f / steps);

        for (int i = 0; i < steps; ++i)
        {
            Vec2 next = position + Vec2(delta.x, 0);
            if (CanStand(next))
            {
                position = next;
            }

            next = position + Vec2(0, delta.y);
            if (CanStand(next))
            {
                position = next;
            }
        }

        return position;
    }

    std::vector<int> LevelMap::Distances(Vec2 source, int limit) const
    {
        ProfileScope scope(PerfStage::Navigation);
        std::vector<int> distance(CellCount, -1);
        int sx = int(std::floor(source.x));
        int sy = int(std::floor(source.y));
        if (!Walkable(sx, sy))
        {
            return distance;
        }

        std::queue<int> pending;
        int start = sy * Width + sx;
        pending.push(start);
        distance[start] = 0;

        while (!pending.empty())
        {
            int current = pending.front();
            pending.pop();
            int x = current % Width;
            int y = current / Width;
            if (limit >= 0 && distance[current] >= limit)
            {
                continue;
            }

            for (Vec2 offset : {Vec2(1, 0), Vec2(-1, 0), Vec2(0, 1), Vec2(0, -1)})
            {
                int nx = x + int(offset.x);
                int ny = y + int(offset.y);
                if (!Walkable(nx, ny))
                {
                    continue;
                }

                int next = ny * Width + nx;
                if (distance[next] >= 0)
                {
                    continue;
                }

                distance[next] = distance[current] + 1;
                pending.push(next);
            }
        }

        return distance;
    }

    void LevelMap::Carve(int x, int y)
    {
        if (x <= 0 || y <= 0 || x >= Width - 1 || y >= Height - 1)
        {
            return;
        }

        if (FixedWater(x, y))
        {
            return;
        }
        Ground& tile = cells[y * Width + x];
        tile = tile == Ground::Water || tile == Ground::Bridge ? Ground::Bridge : Ground::Path;
    }

    std::vector<Vec2> LevelMap::FindPath(Vec2 from, Vec2 to) const
    {
        ProfileScope scope(PerfStage::Navigation);
        PerformanceProfiler::Get().Count(PerfCounter::NavigationRequests);
        unsigned expanded = 0;
        int sx = int(from.x), sy = int(from.y), tx = int(to.x), ty = int(to.y);
        if (!Walkable(sx, sy) || !Walkable(tx, ty))
        {
            return {};
        }
        if (pathStamp.size() != size_t(CellCount))
        {
            pathCost.assign(CellCount, 0);
            pathParent.assign(CellCount, -1);
            pathStamp.assign(CellCount, 0);
            pathSearch = 0;
        }
        if (++pathSearch == 0) // the stamp wrapped: forget every old search
        {
            std::fill(pathStamp.begin(), pathStamp.end(), 0u);
            pathSearch = 1;
        }
        const unsigned search = pathSearch;
        auto cost = [&](int cell)
        {
            return pathStamp[cell] == search ? pathCost[cell] : -1;
        };
        auto setCost = [&](int cell, int value, int from)
        {
            pathStamp[cell] = search;
            pathCost[cell] = value;
            pathParent[cell] = from;
        };
        using Entry = std::pair<int, int>;
        std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> pending;
        int start = sy * Width + sx, goal = ty * Width + tx;
        auto heuristic = [&](int x, int y)
        {
            return std::abs(tx - x) + std::abs(ty - y);
        };
        setCost(start, 0, -1);
        pending.push({heuristic(sx, sy), start});
        while (!pending.empty())
        {
            Entry entry = pending.top();
            pending.pop();
            int current = entry.second, x = current % Width, y = current / Width;
            if (entry.first != cost(current) + heuristic(x, y))
            {
                continue;
            }
            ++expanded;
            // A bounded search keeps one unreachable target from scanning the whole (larger) map.
            if (current == goal || expanded > MaxPathExpansion)
            {
                break;
            }
            for (Vec2 offset : {Vec2(1, 0), Vec2(-1, 0), Vec2(0, 1), Vec2(0, -1)})
            {
                int nx = x + int(offset.x), ny = y + int(offset.y);
                if (!Walkable(nx, ny))
                {
                    continue;
                }
                int next = ny * Width + nx, value = cost(current) + 1;
                if (cost(next) >= 0 && cost(next) <= value)
                {
                    continue;
                }
                setCost(next, value, current);
                pending.push({value + heuristic(nx, ny), next});
            }
        }
        PerformanceProfiler::Get().Count(PerfCounter::NavigationExpandedNodes, expanded);
        if (cost(goal) < 0)
        {
            return {};
        }
        std::vector<Vec2> path;
        for (int at = goal; at >= 0; at = pathParent[at])
        {
            path.push_back({at % Width + .5f, at / Width + .5f});
        }
        std::reverse(path.begin(), path.end());
        return path;
    }

    void LevelMap::Generate(std::uint32_t newSeed)
    {
        seed = newSeed;
        ClearHousePlots(houseCollision);
        if (roadCells.size() != size_t(CellCount))
        {
            BuildRoadCells();
        }
        std::mt19937 random(seed);
        cells.assign(CellCount, Ground::Grass);
        spawnCells.clear();
        // Lakes scale with the map area; the mist marsh gets many extra small ponds.
        const auto& marsh = RegionDefinitions()[2];
        for (int lake = 0; lake < 136; ++lake)
        {
            int cx = 20 + int(random() % (Width - 40)), cy = 8 + int(random() % (Height - 16));
            int rx = 3 + int(random() % 8), ry = 2 + int(random() % 5);
            if (lake >= 96) // marsh ponds
            {
                float angle = float(random() % 6283) / 1000.f,
                      reach = float(random() % 1000) / 1000.f * marsh.radius;
                cx = int(marsh.centre.x + std::cos(angle) * reach);
                cy = int(marsh.centre.y + std::sin(angle) * reach * .8f);
                rx = 2 + int(random() % 5);
                ry = 2 + int(random() % 3);
            }
            for (int y = (std::max)(1, cy - ry); y <= (std::min)(Height - 2, cy + ry); ++y)
            {
                for (int x = (std::max)(1, cx - rx); x <= (std::min)(Width - 2, cx + rx); ++x)
                {
                    float dx = float(x - cx) / rx, dy = float(y - cy) / ry;
                    if (dx * dx + dy * dy < 1)
                    {
                        cells[y * Width + x] = Ground::Water;
                    }
                }
            }
        }
        for (int y = 0; y < Height; ++y)
        {
            for (int x = 0; x < Width; ++x)
            {
                Ground& tile = cells[y * Width + x];
                if (x == 0 || y == 0 || x == Width - 1 || y == Height - 1)
                {
                    tile = Ground::Tree;
                }
                else if (tile == Ground::Grass)
                {
                    // Each outer region has its own ground cover: ruined fortress and highland are rocky,
                    // the seraph fall is open and stony, the marsh is wooded.
                    int region = OuterRegionAt({x + .5f, y + .5f});
                    int density = region == 1   ? 9
                                  : region == 3 ? 20
                                  : region == 0 ? 15
                                  : region == 2 ? 18
                                                : 16;
                    int rockShare = region == 1   ? 70
                                    : region == 3 ? 55
                                    : region == 0 ? 45
                                    : region == 2 ? 10
                                                  : 25;
                    if (int(random() % 100) < density)
                    {
                        tile = int(random() % 100) < rockShare ? Ground::Rock : Ground::Tree;
                    }
                }
                for (size_t villageIndex = 0; villageIndex < VillageDefinitions().size(); ++villageIndex)
                {
                    const auto& village = VillageDefinitions()[villageIndex];
                    float district = villageIndex == 0 ? 14.f : 28.f;
                    if (x > 0 && y > 0 && x < Width - 1 && y < Height - 1 &&
                        std::abs(x + .5f - village.centre.x) <= district &&
                        std::abs(y + .5f - village.centre.y) <= district)
                    {
                        tile = ProtectedRoad(x, y) ? Ground::Path : Ground::Grass;
                    }
                }
            }
        }
        // Open ground for the region landmarks (WorldSet places them on it): no rocks, trees or ponds.
        for (const auto& site : LandmarkSites())
        {
            int reach = int(LandmarkDistance + LandmarkClearing) + 1;
            for (int y = (std::max)(1, int(site.position.y) - reach);
                 y <= (std::min)(Height - 2, int(site.position.y) + reach);
                 ++y)
            {
                for (int x = (std::max)(1, int(site.position.x) - reach);
                     x <= (std::min)(Width - 2, int(site.position.x) + reach);
                     ++x)
                {
                    if (LandmarkClearingAt({x + .5f, y + .5f}))
                    {
                        cells[y * Width + x] = Ground::Grass;
                    }
                }
            }
        }
        for (int y = 0; y < Height; ++y)
        {
            for (int x = 0; x < Width; ++x)
            {
                if (FixedWater(x, y))
                {
                    cells[y * Width + x] = Ground::Water;
                }
            }
        }
        // Curved roads between the villages and out to each region (WorldLayout.h). Fixed lake/sea
        // cells cannot turn into bridges.
        for (int y = 1; y < Height - 1; ++y)
        {
            for (int x = 1; x < Width - 1; ++x)
            {
                if (roadCells[y * Width + x])
                {
                    Carve(x, y);
                }
            }
        }

        // Fixed roadside grass verges: post sites must not drift with random trees/lakes.
        for (const auto& site : RoadSignSites())
        {
            for (int y = int(site.position.y) - 1; y <= int(site.position.y) + 1; ++y)
            {
                for (int x = int(site.position.x) - 1; x <= int(site.position.x) + 1; ++x)
                {
                    if (!FixedWater(x, y) && !ProtectedRoad(x, y))
                    {
                        cells[y * Width + x] = Ground::Grass;
                    }
                }
            }
        }

        // Incremental flood fill: visit land once rather than recomputing a full BFS per island.
        std::vector<unsigned char> reached(CellCount, 0);
        std::vector<int> parent(CellCount, -1), touched; // reused by every island repair below
        std::queue<int> pending;
        auto seedCell = [&](int x, int y)
        {
            int at = y * Width + x;
            if (!reached[at] && Walkable(x, y))
            {
                reached[at] = 1;
                pending.push(at);
            }
        };
        auto flood = [&]()
        {
            while (!pending.empty())
            {
                int at = pending.front();
                pending.pop();
                int x = at % Width, y = at / Width;
                for (Vec2 d : {Vec2(1, 0), Vec2(-1, 0), Vec2(0, 1), Vec2(0, -1)})
                {
                    int nx = x + int(d.x), ny = y + int(d.y);
                    if (Walkable(nx, ny))
                    {
                        seedCell(nx, ny);
                    }
                }
            }
        };
        seedCell(int(Camp().x), int(Camp().y));
        flood();
        for (int y = 1; y < Height - 1; ++y)
        {
            for (int x = 1; x < Width - 1; ++x)
            {
                if (!Walkable(x, y) || reached[y * Width + x])
                {
                    continue;
                }
                // Connect an isolated component to reachable land without crossing identity water.
                int start = y * Width + x, goal = -1;
                for (int at : touched)
                {
                    parent[at] = -1;
                }
                touched.clear();
                std::queue<int> search;
                parent[start] = start;
                touched.push_back(start);
                search.push(start);
                while (!search.empty() && goal < 0)
                {
                    int at = search.front();
                    search.pop();
                    for (Vec2 d : {Vec2(1, 0), Vec2(-1, 0), Vec2(0, 1), Vec2(0, -1)})
                    {
                        int nx = at % Width + int(d.x), ny = at / Width + int(d.y);
                        if (nx < 1 || ny < 1 || nx >= Width - 1 || ny >= Height - 1 || FixedWater(nx, ny))
                        {
                            continue;
                        }
                        int next = ny * Width + nx;
                        if (parent[next] >= 0)
                        {
                            continue;
                        }
                        parent[next] = at;
                        touched.push_back(next);
                        if (reached[next])
                        {
                            goal = next;
                            break;
                        }
                        search.push(next);
                    }
                }
                if (goal >= 0)
                {
                    for (int at = goal; at != start; at = parent[at])
                    {
                        Carve(at % Width, at / Width);
                        seedCell(at % Width, at / Width);
                    }
                    Carve(x, y);
                    seedCell(x, y);
                }
                flood();
            }
        }
        // Thin only interior trees after navigation repair. Do not consume the map RNG or alter rocks.
        unsigned fieldTreesBefore = 0, isolatedKept = 0;
        std::vector<int> removedTrees;
        for (int y = 1; y < Height - 1; ++y)
        {
            for (int x = 1; x < Width - 1; ++x)
            {
                int at = y * Width + x;
                if (cells[at] != Ground::Tree)
                {
                    continue;
                }
                ++fieldTreesBefore;
                std::uint32_t hash = seed ^ (std::uint32_t(x) * 73856093u) ^ (std::uint32_t(y) * 19349663u);
                hash = (hash ^ (hash >> 16)) * 0x7feb352du;
                hash = (hash ^ (hash >> 15)) * 0x846ca68bu;
                hash ^= hash >> 16;
                if (hash % 3 != 0)
                {
                    cells[at] = Ground::Grass;
                    removedTrees.push_back(at);
                }
            }
        }
        // Newly opened ground must join existing land. Restore any isolated pocket, preserving all rocks.
        for (int at : removedTrees)
        {
            if (reached[at - 1] || reached[at + 1] || reached[at - Width] || reached[at + Width])
            {
                seedCell(at % Width, at / Width);
            }
        }
        flood();
        for (int at : removedTrees)
        {
            if (!reached[at])
            {
                cells[at] = Ground::Tree;
                ++isolatedKept;
            }
        }
        unsigned fieldTrees = fieldTreesBefore - unsigned(removedTrees.size()) + isolatedKept;
        unsigned borderTrees = 0, rocks = 0;
        for (int y = 0; y < Height; ++y)
        {
            for (int x = 0; x < Width; ++x)
            {
                rocks += At(x, y) == Ground::Rock;
                if (x == 0 || y == 0 || x == Width - 1 || y == Height - 1)
                {
                    borderTrees += At(x, y) == Ground::Tree;
                }
            }
        }
        PerformanceProfiler::Get().WorldEvent(
            "{\"event\":\"field_tree_tiles\",\"seed\":" + std::to_string(seed) +
            ",\"before\":" + std::to_string(fieldTreesBefore) + ",\"after\":" + std::to_string(fieldTrees) +
            ",\"removed\":" + std::to_string(fieldTreesBefore - fieldTrees) + ",\"isolated_kept\":" +
            std::to_string(isolatedKept) + ",\"border_tree_tiles\":" + std::to_string(borderTrees) +
            ",\"rock_tiles\":" + std::to_string(rocks) + "}");
        // Distance (in tiles, up to 24) from the nearest road, for choosing enemy spawn spots near roads.
        std::vector<int> roadDistanceMap(CellCount, 1000);
        {
            std::queue<int> frontier;
            for (int at = 0; at < CellCount; ++at)
            {
                if (roadCells[at])
                {
                    roadDistanceMap[at] = 0;
                    frontier.push(at);
                }
            }
            while (!frontier.empty())
            {
                int at = frontier.front();
                frontier.pop();
                if (roadDistanceMap[at] >= 24)
                {
                    continue;
                }
                int x = at % Width, y = at / Width;
                for (Vec2 d : {Vec2(1, 0), Vec2(-1, 0), Vec2(0, 1), Vec2(0, -1)})
                {
                    int nx = x + int(d.x), ny = y + int(d.y);
                    if (nx < 0 || ny < 0 || nx >= Width || ny >= Height)
                    {
                        continue;
                    }
                    int next = ny * Width + nx;
                    if (roadDistanceMap[next] > roadDistanceMap[at] + 1)
                    {
                        roadDistanceMap[next] = roadDistanceMap[at] + 1;
                        frontier.push(next);
                    }
                }
            }
        }
        reachableCount = walkableCount = 0;
        for (int y = 1; y < Height - 1; ++y)
        {
            for (int x = 1; x < Width - 1; ++x)
            {
                if (Walkable(x, y))
                {
                    ++walkableCount;
                }
                if (!reached[y * Width + x])
                {
                    continue;
                }
                ++reachableCount;
                int roadDistance = roadDistanceMap[y * Width + x];
                // Themed footprints can extend beyond the old 22-tile spawn exclusion.
                Vec2 point(x + .5f, y + .5f);
                float spawnExclusion = NearestVillage(point) == 0 ? 22.f : 42.f;
                // Landmark clearings stay free of enemy homes: a monster standing there would block
                // the landmark (field props keep clear of enemy positions).
                if (!RoadSignPad(x, y) && VillageAt(point, spawnExclusion) < 0 && roadDistance < 24 &&
                    !LandmarkClearingAt(point) && Walkable(x + 1, y) && Walkable(x, y + 1))
                {
                    spawnCells.push_back({x + .5f, y + .5f});
                }
            }
        }
        unsigned fixedWater = 0, invalidWater = 0;
        for (int y = 0; y < Height; ++y)
        {
            for (int x = 0; x < Width; ++x)
            {
                if (FixedWater(x, y))
                {
                    ++fixedWater;
                    invalidWater += At(x, y) != Ground::Water || Walkable(x, y);
                }
            }
        }
        PerformanceProfiler::Get().WorldEvent(
            "{\"event\":\"fixed_water_layout\",\"seed\":" + std::to_string(seed) + ",\"water_tiles\":" +
            std::to_string(fixedWater) + ",\"invalid_water_tiles\":" + std::to_string(invalidWater) +
            ",\"all_walkable_connected\":" + (reachableCount == walkableCount ? "true" : "false") + "}");
        std::shuffle(spawnCells.begin(), spawnCells.end(), random);
    }

    const std::vector<Vec2>& LevelMap::SpawnCells() const
    {
        return spawnCells;
    }

    std::uint32_t LevelMap::Seed() const
    {
        return seed;
    }

    int LevelMap::ReachableCount() const
    {
        return reachableCount;
    }

    int LevelMap::WalkableCount() const
    {
        return walkableCount;
    }
} // namespace tutorial
