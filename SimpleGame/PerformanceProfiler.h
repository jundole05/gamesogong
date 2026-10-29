#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

namespace tutorial
{
    enum class PerfStage
    {
        Update,
        Render,
        Terrain,
        World,
        UI,
        Sort,
        Navigation,
        EnemyAI,
        MapGeneration,
        CacheIO,
        ModelGeneration,
        TextRasterize,
        QueueSubmit,
        Postprocess,
        Present,
        StaticGeometry,
        CollisionMovement,
        TextLayout,
        TextureUpload,
        NPCSimulation,
        WorldEvents,
        Monitoring,
        SkeletalAnimation,
        SkeletalRender,
        WolfPose,
        NpcPose,
        Occlusion,
        PineBuildings,
        AmberBuildings,
        MistBuildings,
        EmberBuildings,
        Count
    };

    enum class PerfCounter
    {
        DrawCalls,
        WorldDrawCalls,
        PostDrawCalls,
        UIDrawCalls,
        QueueBatches,
        TextureBinds,
        UploadedBytes,
        BufferUploads,
        SubmittedVertices,
        ActorsTested,
        ActorsCulled,
        ActorsHidden,
        TextCacheHits,
        TextCacheMisses,
        TextCacheResets,
        ModelCacheHits,
        ModelCacheMisses,
        DiskCacheHits,
        DiskCacheMisses,
        DiskCacheWriteFailures,
        StaticCacheHits,
        StaticCacheRebuilds,
        GPUQuerySkipped,
        GPUQueryPending,
        Updates,
        InputEvents,
        CollisionTests,
        TextureUploadBytes,
        TextureUploads,
        AtlasAllocationFailures,
        DrawSubcommands,
        TerrainRangesTested,
        TerrainRangesCulled,
        NavigationRequests,
        NavigationExpandedNodes,
        NewsDeliveries,
        ResidentDecisions,
        WorldTriangles,
        MeshDrawCalls,
        BillboardTriangles,
        Billboards,
        WolfInstances,
        TreeInstances,
        RockInstances,
        GrassInstances,
        SoilInstances,
        HouseInstances,
        GroundMaterialInstances,
        BridgeInstances,
        CampInstances,
        LootInstances,
        ShoreInstances,
        MarkersInstances,
        LanternsInstances,
        ConifersInstances,
        NpcsInstances,
        VillagePropsInstances,
        FieldPropsInstances,
        WolfDraws,
        TreeDraws,
        RockDraws,
        GrassDraws,
        SoilDraws,
        HouseDraws,
        GroundMaterialDraws,
        BridgeDraws,
        CampDraws,
        LootDraws,
        ShoreDraws,
        MarkersDraws,
        LanternsDraws,
        ConifersDraws,
        NpcsDraws,
        VillagePropsDraws,
        FieldPropsDraws,
        WolfTriangles,
        TreeTriangles,
        RockTriangles,
        GrassTriangles,
        SoilTriangles,
        HouseTriangles,
        GroundMaterialTriangles,
        BridgeTriangles,
        CampTriangles,
        LootTriangles,
        ShoreTriangles,
        MarkersTriangles,
        LanternsTriangles,
        ConifersTriangles,
        NpcsTriangles,
        VillagePropsTriangles,
        FieldPropsTriangles,
        OccludersFaded,
        NpcPoseUpdates,

        Count
    };

    // Main-thread profiler. Stable JSON field names are intended for automated comparisons.
    class PerformanceProfiler
    {
    public:
        using Clock = std::chrono::steady_clock;
        static PerformanceProfiler& Get();
        void Initialize(const char* mode);
        void FinishStartup();
        void Shutdown();
        void RendererInfo(const char* vendor,
                          const char* renderer,
                          const char* version,
                          bool bloom,
                          int bloomIterations,
                          bool gpuTimestamps);
        bool Enabled() const;
        bool FileLogging() const;
        void WorldEvent(const std::string& record);
        void BeginFrame();
        void EndFrame();
        void AddTime(PerfStage stage, double milliseconds);
        void Count(PerfCounter counter, std::uint64_t amount = 1);
        void WorldResource(int category,
                           std::uint64_t instances,
                           std::uint64_t draws,
                           std::uint64_t triangles);
        void GPUResult(std::uint64_t frame, double world, double post, double ui);
        void SetResources(std::uint64_t textureBytes, std::uint64_t bufferBytes, std::size_t textEntries);
        std::uint64_t FrameId() const;

    private:
        static constexpr std::size_t StageCount = static_cast<std::size_t>(PerfStage::Count);
        static constexpr std::size_t CounterCount = static_cast<std::size_t>(PerfCounter::Count);
        bool enabled = false;
        std::ofstream output;
        std::wstring logBasePath;
        std::string sessionMetadata;
        std::string rendererMetadata;
        unsigned logPart = 0;
        void WriteLine(const std::string& line);
        Clock::time_point frameStart{}, previousStart{}, windowStart{};
        std::uint64_t frameId = 0;
        std::uint64_t frames = 0;
        std::uint64_t textureBytes = 0, bufferBytes = 0;
        std::size_t textEntries = 0;
        double previousLogWriteMs = 0;
        std::array<double, StageCount> currentTimes{};
        std::array<double, StageCount> timeSums{};
        std::array<std::vector<double>, StageCount> timeSamples;
        std::array<std::uint64_t, CounterCount> currentCounts{};
        std::array<std::uint64_t, CounterCount> countSums{};
        std::array<std::uint64_t, CounterCount> countMax{};
        std::vector<double> frameTimes;
        std::array<double, 3> gpuSums{};
        std::vector<double> gpuTotals;
        std::uint64_t gpuLastFrame = 0, gpuMaxLag = 0;
        std::uint64_t worstFrame = 0;
        double worstFrameMs = 0;
        std::array<double, StageCount> worstTimes{};
        std::array<std::uint64_t, CounterCount> worstCounts{};
        void Report(double seconds);
    };

    class ProfileScope
    {
    public:
        explicit ProfileScope(PerfStage stage);
        ~ProfileScope();
        ProfileScope(const ProfileScope&) = delete;
        ProfileScope& operator=(const ProfileScope&) = delete;

    private:
        PerfStage stage;
        bool enabled;
        PerformanceProfiler::Clock::time_point start;
    };
} // namespace tutorial
