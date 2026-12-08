#pragma once

#include "TutorialRenderer.h"
#include "WorldLayout.h"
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
        // About four times the area of the first 328 x 194 map: five villages in the middle,
        // four outer regions around them (see WorldLayout.h).
        static constexpr int Width = 656;
        static constexpr int Height = 388;
        static constexpr int CellCount = Width * Height;
        // Upper bound on cells one FindPath may expand (several village-to-village routes' worth).
        static constexpr unsigned MaxPathExpansion = 120000;

        void Generate(std::uint32_t seed);
        Ground At(int x, int y) const;
        bool Walkable(int x, int y) const;
        bool CanStand(Vec2 position) const;
        Vec2 Move(Vec2 position, Vec2 delta) const;
        std::vector<int> Distances(Vec2 source, int limit = -1) const;
        std::vector<Vec2> FindPath(Vec2 from, Vec2 to) const;
        const std::vector<Vec2>& SpawnCells() const;
        std::uint32_t Seed() const;
        int ReachableCount() const;
        int WalkableCount() const;
        static Vec2 Camp();
        void ClearHousePlots(bool collision);
        bool HousePlot(int x, int y) const;
        bool ReserveHouse(Vec2 centre,
                          Vec2 halfSize,
                          const std::vector<Vec2>& protectedPoints,
                          bool allowWater = false);
        bool ReserveProp(Vec2 centre, Vec2 halfSize);
        bool ReserveFieldProp(Vec2 centre, Vec2 halfSize, bool clearTrees, unsigned& removedTrees);
        void RefreshSpawnCells();
        bool ProtectedRoad(int x, int y) const;
        bool FixedWater(int x, int y) const;

        static Vec2 AmberLake()
        {
            return {468.5f, 165.5f}; // just south-east of Amberfield
        }

        // The sea south of Mistharbor (292.5, 284.5).
        static constexpr int SeaLeft = 264, SeaRight = 320, SeaStart = 302;

    private:
        std::vector<Ground> cells = std::vector<Ground>(CellCount);
        std::vector<Vec2> spawnCells;
        std::uint32_t seed = 0;
        int reachableCount = 0;
        int walkableCount = 0;
        std::vector<unsigned char> housePlots = std::vector<unsigned char>(CellCount, 0);
        std::vector<unsigned char> propPlots = std::vector<unsigned char>(CellCount, 0);
        bool houseCollision = true;

        // Tiles [x0,x1]x[y0,y1] whose walkability a reservation changes, with their walkable count before.
        struct ChangedArea
        {
            int x0, y0, x1, y1, walkableBefore;
        };

        int CountWalkable(int x0, int y0, int x1, int y1) const;
        bool LocalConnected(const ChangedArea& area) const;
        // After `area` changed: true if every walkable tile is still connected (counts updated).
        bool KeepsConnected(const ChangedArea& area);
        bool ReservePropArea(Vec2 centre, Vec2 halfSize, const ChangedArea* changed);
        std::vector<unsigned char> roadCells; // tiles of the carved roads (fixed layout, not random)
        void BuildRoadCells();
        // Path search scratch reused between calls: a cell's cost/parent is valid only when its stamp
        // matches the current search, so nothing proportional to the map is cleared or allocated per path.
        mutable std::vector<int> pathCost, pathParent;
        mutable std::vector<unsigned> pathStamp;
        mutable unsigned pathSearch = 0;

        void Carve(int x, int y);
    };
} // namespace tutorial
