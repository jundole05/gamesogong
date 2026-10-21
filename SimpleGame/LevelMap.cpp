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
        return {8.5f, 18.5f};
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
        return tile == Ground::Grass || tile == Ground::Path || tile == Ground::Bridge;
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

    std::array<int, LevelMap::CellCount> LevelMap::Distances(Vec2 source) const
    {
        ProfileScope scope(PerfStage::Navigation);
        std::array<int, CellCount> distance;
        distance.fill(-1);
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

        Ground& tile = cells[y * Width + x];
        tile = tile == Ground::Water || tile == Ground::Bridge ? Ground::Bridge : Ground::Path;
    }

    void LevelMap::Generate(std::uint32_t newSeed)
    {
        seed = newSeed;
        std::mt19937 random(seed);
        cells.fill(Ground::Grass);
        spawnCells.clear();

        // Lakes are obstacles; any crossing carved later becomes a walkable bridge.
        for (int lake = 0; lake < 6; ++lake)
        {
            int cx = 17 + int(random() % 33);
            int cy = 5 + int(random() % 26);
            int rx = 2 + int(random() % 5);
            int ry = 2 + int(random() % 3);
            for (int y = 1; y < Height - 1; ++y)
            {
                for (int x = 1; x < Width - 1; ++x)
                {
                    float dx = float(x - cx) / rx;
                    float dy = float(y - cy) / ry;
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
                else if (tile == Ground::Grass && random() % 100 < 16)
                {
                    tile = random() % 4 == 0 ? Ground::Rock : Ground::Tree;
                }

                if (x >= 2 && x <= 13 && y >= 5 && y <= 30)
                {
                    tile = Ground::Path;
                }
            }
        }

        // Wide main trails keep travel readable and protect the camp exits.
        for (int x = 1; x < Width - 1; ++x)
        {
            Carve(x, 17);
            Carve(x, 18);
        }
        for (int y = 1; y < Height - 1; ++y)
        {
            Carve(27, y);
            Carve(28, y);
        }

        auto distance = Distances(Camp());
        for (int y = 1; y < Height - 1; ++y)
        {
            for (int x = 1; x < Width - 1; ++x)
            {
                if (!Walkable(x, y) || distance[y * Width + x] >= 0)
                {
                    continue;
                }

                // Join every disconnected land component to the main trail.
                // Four-neighbour connectivity guarantees clearance for a .22 radius actor.
                int cy = y;
                while (cy != 18)
                {
                    Carve(x, cy);
                    cy += cy < 18 ? 1 : -1;
                }

                distance = Distances(Camp());
            }
        }

        reachableCount = 0;
        walkableCount = 0;
        for (int y = 1; y < Height - 1; ++y)
        {
            for (int x = 1; x < Width - 1; ++x)
            {
                int index = y * Width + x;
                if (Walkable(x, y))
                {
                    ++walkableCount;
                }
                if (distance[index] >= 0)
                {
                    ++reachableCount;
                    if (distance[index] > 9 && x > 13 && Walkable(x + 1, y) && Walkable(x, y + 1))
                    {
                        spawnCells.push_back({x + .5f, y + .5f});
                    }
                }
            }
        }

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
