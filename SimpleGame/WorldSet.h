#pragma once
#include "ManifestJson.h"
#include "LevelMap.h"
#include "SkinnedRenderer.h"
#include <memory>

namespace tutorial
{
    constexpr bool HouseCollisionEnabled = true;
    constexpr float MonsterRespawnSeconds = 10.f;
    constexpr float MonsterDeathSeconds = 1.8f; // 0 restores immediate hiding.
    // Faint warning silhouette where houses or trees hide a living wolf. Alpha 0 disables it.
    constexpr std::array<float, 4> WolfSilhouette{{1.f, .48f, .36f, .3f}};

    class WorldSet
    {
    public:
        enum Kind
        {
            Wolf,
            Tree,
            Rock,
            Grass,
            Soil,
            House,
            GroundMaterial,
            Bridge,
            Camp,
            Loot,
            CategoryCount
        };

        enum ResourceIndex
        {
            GroundMesh = 7,
            BridgeDeck,
            BridgeRail,
            Tent,
            Fire,
            Coin,
            Potion,
            Armour,
            Weapon,
            ResourceCount
        };

        static int Category(int resource);
        void AddDynamic(int resource,
                        const Actor& actor,
                        float height = 0,
                        float yaw = 0,
                        Color tint = Color(0xffffff));
        skeletal::Vec3 FlameAnchor() const;
        bool Initialize(std::wstring& error);
        void Shutdown();
        std::wstring PlayerPath() const;
        bool Enabled(int category) const;
        bool Toggle(unsigned char key);
        void Build(LevelMap& map,
                   std::vector<Actor>& buildings,
                   const std::vector<Vec2>& protectedPoints,
                   const std::vector<const Actor*>& scenery);
        void Prepare(Vec2 camera, Vec2 player);
        void GroundPass();
        void OpaquePass();
        void AppendTransparent(std::vector<WorldTransparentDraw>& draws);
        void UpdateWolf(ActorId id,
                        Vec2 position,
                        Vec2 target,
                        float windup,
                        int health,
                        float dt,
                        bool visible);
        bool WolfDraw(ActorId id, Vec2 position, int kind, float flash, skeletal::MeshDraw& draw) const;
        float WolfHeight(int kind) const;
        bool HousePlaced(size_t index) const;
        bool HouseEntrance(size_t index, Vec2& point) const;
        float RoofHeight() const;
        std::uint64_t BufferBytes() const;
        void VisitDecorationActors(const ActorVisitor& visitor);
        bool ready = false;

    private:
        struct Resource
        {
            ManifestJson config;
            skeletal::Asset asset;
            skeletal::Pose bind;
            skeletal::MeshRenderer renderer;
            float width = 0, depth = 0, height = 0;
            bool loaded = false;
        };

        std::array<std::unique_ptr<Resource>, ResourceCount> resources;
        ManifestJson manifest;
        std::wstring root;
        bool enabled[CategoryCount] = {true, true, true, true, true, true, true, true, true, true};

        struct Placement
        {
            const Actor* owner = nullptr;
            Vec2 centre, jitter;
            int resource = 0;
            float scale = 1, yaw = 0;
            std::array<float, 4> tint{{1, 1, 1, 1}}, edges{{0, 0, 0, 0}};
        };

        std::vector<Placement> placements;
        std::vector<Actor> decorations;
        std::vector<std::vector<size_t>> chunks;
        std::vector<bool> housePlaced;
        std::vector<Vec2> houseEntrances;
        std::vector<bool> entranceValid;
        std::array<std::vector<skeletal::MeshInstance>, ResourceCount> visible;

        struct Faded
        {
            skeletal::MeshInstance instance;
            float depth;
        };

        std::vector<Faded> faded;
        skeletal::Mat4 cameraMatrix;
        skeletal::Vec3 eye;

        struct WolfState
        {
            Vec2 position;
            int health = -1, state = -1;
            float phase = 0, age = 0, attack = -1, hit = -1, death = -1, yaw = 0, blend = .2f;
            bool windup = false, initialized = false, poseReady = false;
            skeletal::Pose pose;
            std::vector<skeletal::Transform> previous, target, second;
        };

        std::map<ActorId, WolfState> wolves;
        int wolfClips[6] = {};
        float walkSpeed = .65f, runSpeed = 2, contact = .4333f;
        std::array<float, 3> wolfScale{{1, 1, 1}};
        std::array<std::array<float, 4>, 3> wolfTint;
        std::wstring ResourcePath(const ManifestJson& config) const;
        void DrawBatch(int resource,
                       int primitive,
                       const std::vector<skeletal::MeshInstance>& list,
                       bool alpha,
                       bool soil = false);
    };
} // namespace tutorial
