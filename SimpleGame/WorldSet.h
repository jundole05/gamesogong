#pragma once
#include "MonsterGrowth.h"
#include "ManifestJson.h"
#include "LevelMap.h"
#include "SkinnedRenderer.h"
#include <memory>
#include <set>

namespace tutorial
{
    enum class Profession;
    enum class ItemKind;
    struct EquipmentItem;
    constexpr float OccluderFadeAlpha = .35f, OccluderFadeOutSeconds = .15f, OccluderFadeInSeconds = .3f;
    // Ground displacement per unit of height: 47.76505 / (19.5 * sqrt(2)).
    constexpr float OccluderRayMetresPerHeight = 1.7320508f;
    constexpr float OccluderBodyMargin = .22f;
    constexpr float ResidentDeathSeconds = 2.f;
    constexpr bool HouseCollisionEnabled = true;
    constexpr float MonsterRespawnSeconds = 10.f;
    constexpr float MonsterDeathSeconds = 1.8f; // 0 restores immediate hiding.
    constexpr float EnemyWindupSeconds = .72f;
    // Faint warning silhouette where houses or trees hide a living enemy. Alpha 0 disables it.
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
            Shore,
            Markers,
            Lanterns,
            Conifers,
            Npcs,
            VillageProps,
            FieldProps,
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
            Herb,
            Relic,
            Lantern,
            ShoreA,
            ShoreB,
            ShoreOut,
            ShoreIn,
            Reed,
            Conifer,
            PineHouseA,
            PineHouseB,
            PineLandmark,
            AmberHouseA,
            AmberHouseB,
            AmberLandmark,
            MistHouseA,
            MistHouseB,
            MistLandmark,
            EmberHouseA,
            EmberHouseB,
            EmberLandmark,
            PineMushrooms,
            PineLogBench,
            PineVineLantern,
            PineBirdhouse,
            PineFirewood,
            AmberReeds,
            AmberRowboat,
            AmberSteppingStones,
            AmberFishRack,
            AmberHayBales,
            MistSailboat,
            MistNetRack,
            MistRopeCoils,
            MistBuoys,
            MistMooringPost,
            EmberWell,
            EmberForge,
            EmberBanner,
            EmberStoneWall,
            EmberCart,
            SignPost,
            SignArrow,
            Cairn,
            RestStop,
            RuinedTower,
            StoneCircle,
            AbandonedCart,
            Shrine,
            LandmarkFortress,
            LandmarkSeraph,
            LandmarkMarsh,
            LandmarkEmber,
            RegionFortressWall,
            RegionFortressCatapult,
            RegionSeraphCrystal,
            RegionSeraphShard,
            RegionMarshTree,
            RegionMarshHut,
            RegionEmberVent,
            RegionEmberPillars,
            ChestClosed,
            ChestOpen,
            Waystone,
            QuestBoard,
            VillageTreasury,
            LootWeaponGuardianT1,
            LootWeaponGuardianT2,
            LootWeaponGuardianT3,
            LootWeaponGuardianT4,
            LootWeaponTrackerT1,
            LootWeaponTrackerT2,
            LootWeaponTrackerT3,
            LootWeaponTrackerT4,
            LootWeaponVanguardT1,
            LootWeaponVanguardT2,
            LootWeaponVanguardT3,
            LootWeaponVanguardT4,
            LootArmorGuardianT1,
            LootArmorGuardianT2,
            LootArmorGuardianT3,
            LootArmorGuardianT4,
            LootArmorTrackerT1,
            LootArmorTrackerT2,
            LootArmorTrackerT3,
            LootArmorTrackerT4,
            LootArmorVanguardT1,
            LootArmorVanguardT2,
            LootArmorVanguardT3,
            LootArmorVanguardT4,
            ResourceCount
        };

        void UpdateNpc(const std::string& story,
                       Profession profession,
                       std::uint32_t seed,
                       ActorId id,
                       Vec2 position,
                       Vec2 heading,
                       int health,
                       float attackPhase,
                       float dt,
                       bool visible);
        void UpdateKeeper(ActorId id, Vec2 position, Vec2 heading, float dt, bool visible);
        static bool NamedNpc(const std::string& story);
        bool NpcDraw(ActorId id, Vec2 position, skeletal::MeshDraw& draw);
        bool NpcMesh(ActorId id) const;
        bool NpcWeaponAttack(ActorId id) const;
        bool NpcCorpse(ActorId id) const;
        float NpcLabelHeight(ActorId id, float fallback) const;
        static int Category(int resource);
        void AddDynamic(int resource,
                        const Actor& actor,
                        float height = 0,
                        float yaw = 0,
                        Color tint = Color(0xffffff),
                        Vec2 offset = {});
        bool TreeMeshEnabled(ActorId id) const;
        Vec2 GlowOffset(int resource) const;
        void PrepareFestival(bool held);
        bool LanternOffsets(size_t house, std::vector<Vec2>& offsets) const;
        skeletal::Vec3 FlameAnchor() const;
        bool Initialize(std::wstring& error, bool layoutOnly = false);
        void Shutdown();
        std::wstring PlayerPath() const;
        bool Enabled(int category) const;
        void Build(LevelMap& map,
                   std::vector<Actor>& buildings,
                   const std::vector<Vec2>& protectedPoints,
                   const std::vector<const Actor*>& scenery,
                   Vec2 herb,
                   Vec2 relic);

        void BuildVillageProps(LevelMap& map,
                               const std::vector<Vec2>& standingNpcs,
                               const std::vector<Vec2>& protectedPoints);

        void BuildFieldProps(LevelMap& map, const std::vector<Vec2>& protectedPoints);

        struct SignLabel
        {
            const Actor* owner;
            Vec2 position;
            float height;
            int village;
            bool left;
        };

        std::vector<SignLabel> SignLabels(Vec2 player) const;

        // Reward chests in the outer regions, chosen with the field props (stable for a map seed).
        struct ChestSite
        {
            Vec2 position;
            float yaw;
            int region;
        };

        const std::vector<ChestSite>& ChestSites() const
        {
            return chestSites;
        }

        // Fast-travel waystones (one per village, then one per outer region) and the region quest boards
        // (index = outer region, in the village its road starts from). `placed` is false if no spot was free.
        struct TravelSite
        {
            Vec2 position;
            int village = -1, region = -1;
            bool placed = false;
        };

        const std::vector<TravelSite>& WaystoneSites() const
        {
            return waystoneSites;
        }

        const std::vector<TravelSite>& QuestBoardSites() const
        {
            return questBoardSites;
        }

        const std::vector<TravelSite>& TreasurySites() const // one per village
        {
            return treasurySites;
        }

        struct OcclusionTarget
        {
            Vec2 position;
            float height;
            float halfWidth = 22;
        };

        void SetOcclusionTargets(std::vector<OcclusionTarget> targets, float time);
        void Prepare(Vec2 camera, Vec2 player);
        void GroundPass();
        void OpaquePass();
        void AppendTransparent(std::vector<WorldTransparentDraw>& draws);
        void UpdateWolf(ActorId id,
                        int kind,
                        Vec2 position,
                        Vec2 target,
                        float windup,
                        int health,
                        float dt,
                        bool visible);
        bool WolfDraw(ActorId id, Vec2 position, int kind, float size, float flash, skeletal::MeshDraw& draw)
            const;
        bool EnemyMeshEnabled(int kind) const;
        bool EnemyUsesWolf(int kind) const;
        float WolfHeight(int kind) const;
        int LootResource(ItemKind kind, const EquipmentItem& item) const;
        bool HousePlaced(size_t index) const;
        bool HouseEntrance(size_t index, Vec2& point) const;
        bool IsDockLanding(Vec2 position) const;
        float RoofHeight(size_t house) const;
        static bool BuildingResource(int resource);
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

        struct NpcAsset
        {
            Resource data;
            int clips[6] = {};
            float walk = 1.1f, run = 2.87f, hold = 1.6f;
            int handNode = -1, wornNode = -1;
            bool canAttack = true;
            skeletal::NodeVisibility restingVisibility, attackingVisibility;
            std::array<float, 4> silhouette{{0, 0, 0, 0}};
        };

        struct NpcState
        {
            std::string key;
            Vec2 position;
            int health = -1, state = -1;
            float phase = 0, age = 0, hit = -1, death = -1, yaw = 0, blend = .2f;
            bool initialized = false, poseReady = false, weaponAttack = false;
            skeletal::Pose pose;
            std::vector<skeletal::Transform> previous, target, second;
        };

        std::map<std::string, std::unique_ptr<NpcAsset>> npcAssets;
        std::map<ActorId, NpcState> npcStates;
        void LoadNpcs(std::wstring& error);
        void LoadNpcAsset(const char* key,
                          std::wstring& error,
                          const char* profession = nullptr,
                          const char* variant = nullptr);
        void UpdateNpcInstance(const char* key,
                               ActorId id,
                               Vec2 position,
                               Vec2 heading,
                               int health,
                               float attackPhase,
                               float dt,
                               bool visible,
                               bool idleOnly = false);
        std::array<std::unique_ptr<Resource>, ResourceCount> resources;
        bool renderEnabled = true;
        ManifestJson manifest;
        std::wstring root;
        bool enabled[CategoryCount] = {true,
                                       true,
                                       true,
                                       true,
                                       true,
                                       true,
                                       true,
                                       true,
                                       true,
                                       true,
                                       true,
                                       true,
                                       true,
                                       true,
                                       true,
                                       true,
                                       true};

        struct Placement
        {
            const Actor* owner = nullptr;
            Vec2 centre, jitter;
            int resource = 0, villageSlot = -1;
            float scale = 1, yaw = 0, elevation = 0;
            std::array<float, 4> tint{{1, 1, 1, 1}}, edges{{0, 0, 0, 0}};
        };

        std::map<ActorId, int> treeCategories;
        std::vector<Placement> placements;
        std::vector<Actor> decorations;
        std::vector<Actor> villageProps;
        std::vector<Actor> fieldProps;
        std::vector<SignLabel> signLabels;
        std::vector<std::vector<size_t>> chunks;
        std::vector<bool> housePlaced;
        std::vector<int> houseResources;
        std::vector<Vec2> houseEntrances;
        std::vector<bool> entranceValid;
        std::array<std::vector<skeletal::MeshInstance>, ResourceCount> visible;

        struct Faded
        {
            skeletal::MeshInstance instance;
            float depth;
            int resource;
        };

        struct Festival
        {
            size_t house;
            const Actor* owner;
            Vec2 offset;
            float yaw;
        };

        std::vector<Festival> festival;
        std::vector<ChestSite> chestSites;
        std::vector<TravelSite> waystoneSites, questBoardSites, treasurySites;
        std::vector<Faded> faded;
        std::vector<OcclusionTarget> occlusionTargets;
        std::map<std::uint64_t, float> occluderAlphas;
        std::set<std::uint64_t> occlusionUpdated;
        bool occluderFadeEnabled = true;
        float occlusionTime = 0, occlusionDelta = 0;
        Vec2 occlusionCamera;
        bool FadeInstance(int resource,
                          std::uint64_t key,
                          Vec2 centre,
                          float scale,
                          float yaw,
                          skeletal::MeshInstance& instance);
        skeletal::Mat4 cameraMatrix;
        skeletal::Vec3 eye;

        struct WolfState
        {
            const skeletal::Asset* source = nullptr;
            Vec2 position;
            int health = -1, state = -1;
            float phase = 0, age = 0, attack = -1, hit = -1, death = -1, yaw = 0, blend = .2f;
            bool windup = false, initialized = false, poseReady = false;
            skeletal::Pose pose;
            std::vector<skeletal::Transform> previous, target, second;
        };

        std::map<ActorId, WolfState> wolves;

        struct EnemyAnimation
        {
            int clips[6] = {};
            float walk = .65f, run = 2, contact = .4333f, hold = 1.4f;
        };

        struct EnemyAsset
        {
            Resource data;
            EnemyAnimation animation;
            float scale = 1;
            std::array<float, 4> tint{{1, 1, 1, 1}};
        };

        struct EnemyVisual
        {
            Resource* resource = nullptr;
            const EnemyAnimation* animation = nullptr;
            float scale = 1;
            std::array<float, 4> tint{{1, 1, 1, 1}};
        };

        std::array<std::unique_ptr<EnemyAsset>, EnemyKinds> enemyAssets;
        EnemyAnimation wolfAnimation;
        void LoadEnemies(std::wstring& error);
        EnemyAnimation ReadEnemyAnimation(const Resource& resource) const;
        EnemyVisual EnemyResource(int kind) const;
        std::array<float, 3> wolfScale{{1, 1, 1}};
        std::array<std::array<float, 4>, 3> wolfTint{};
        std::wstring ResourcePath(const ManifestJson& config) const;
        static const char* ResourceKey(int resource);
        void RebuildChunks();
        void DrawBatch(int resource,
                       int primitive,
                       const std::vector<skeletal::MeshInstance>& list,
                       bool alpha,
                       bool soil = false);
    };
} // namespace tutorial
