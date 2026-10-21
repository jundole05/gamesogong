#pragma once

#include "TutorialRenderer.h"
#include <array>
#include <cstdint>
#include <vector>

namespace tutorial
{
    enum class Ground
    {
        Grass,
        Path,
        Water,
        Tree,
        Rock,
        Bridge
    };

    class LevelMap
    {
    public:
        static constexpr int Width = 56;
        static constexpr int Height = 36;
        static constexpr int CellCount = Width * Height;

        void Generate(std::uint32_t seed);
        Ground At(int x, int y) const;
        bool Walkable(int x, int y) const;
        bool CanStand(Vec2 position) const;
        Vec2 Move(Vec2 position, Vec2 delta) const;
        std::array<int, CellCount> Distances(Vec2 source) const;
        const std::vector<Vec2>& SpawnCells() const;
        std::uint32_t Seed() const;
        int ReachableCount() const;
        int WalkableCount() const;
        static Vec2 Camp();

    private:
        std::array<Ground, CellCount> cells{};
        std::vector<Vec2> spawnCells;
        std::uint32_t seed = 0;
        int reachableCount = 0;
        int walkableCount = 0;

        void Carve(int x, int y);
    };
} // namespace tutorial
