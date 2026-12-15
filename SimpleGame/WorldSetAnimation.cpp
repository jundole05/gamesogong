#include "WorldSet.h"
#include "OpenWorldState.h"
#include <sstream>

namespace tutorial
{
    namespace
    {
        const char* EnemyKeys[EnemyKinds] = {"enemy_slime",
                                             "enemy_shadow",
                                             "enemy_brute",
                                             "boss_slime_king",
                                             "boss_shadow_lord",
                                             "boss_brute_lord"};

        std::array<float, 4> EnemyTint(const ManifestJson& kind)
        {
            const auto& values = kind.At("tint").array;
            if (values.size() != 3)
            {
                throw std::runtime_error("enemy tint size");
            }
            std::array<float, 4> tint{{1, 1, 1, 1}};
            for (int i = 0; i < 3; ++i)
            {
                tint[i] = values[i].Number();
                if (tint[i] < 0 || tint[i] > 1)
                {
                    throw std::runtime_error("enemy tint range");
                }
            }
            return tint;
        }
    } // namespace

    WorldSet::EnemyAnimation WorldSet::ReadEnemyAnimation(const Resource& resource) const
    {
        EnemyAnimation result;
        const auto& mapping = resource.config.At("clip_map");
        const char* roles[] = {"idle", "walk", "run", "attack", "hit", "death"};
        for (int i = 0; i < 6; ++i)
        {
            const auto& entry = mapping.At(roles[i]);
            std::string name =
                entry.type == ManifestJson::Type::String ? entry.String() : entry.At("clip").String();
            result.clips[i] = -1;
            for (size_t j = 0; j < resource.asset.clips.size(); ++j)
            {
                if (resource.asset.clips[j].name == name && resource.asset.clips[j].duration > 0)
                {
                    result.clips[i] = int(j);
                }
            }
            if (result.clips[i] < 0)
            {
                throw std::runtime_error("enemy clip missing");
            }
        }
        result.walk = mapping.At("walk").At("speed_mps").Number();
        result.run = mapping.At("run").At("speed_mps").Number();
        result.contact = mapping.At("attack").At("contact_seconds").Number();
        result.hold = mapping.At("death").At("hold_from_seconds").Number();
        if (result.walk <= 0 || result.run <= result.walk || result.contact < 0 ||
            result.contact > EnemyWindupSeconds ||
            result.contact > resource.asset.clips[result.clips[3]].duration || result.hold <= 0 ||
            result.hold > resource.asset.clips[result.clips[5]].duration)
        {
            throw std::runtime_error("enemy animation parameters");
        }
        return result;
    }

    void WorldSet::LoadEnemies(std::wstring& error)
    {
        auto& wolf = *resources[Wolf];
        if (wolf.loaded)
        {
            try
            {
                wolfAnimation = ReadEnemyAnimation(wolf);
                for (int kind = 0; kind < 3; ++kind)
                {
                    const auto& variant = wolf.config.At("enemy_kinds").At(std::to_string(kind));
                    wolfScale[kind] = variant.At("scale").Number();
                    wolfTint[kind] = EnemyTint(variant);
                    if (wolfScale[kind] <= 0)
                    {
                        throw std::runtime_error("wolf fallback scale");
                    }
                }
            }
            catch (const std::exception&)
            {
                wolf.loaded = false;
                wolf.renderer.Shutdown();
                error += L"대체 늑대의 애니메이션 자료를 읽지 못했습니다.\n";
                PerformanceProfiler::Get().WorldEvent("{\"event\":\"enemy_fallback_load_failed\"}");
            }
        }
        for (int kind = 0; kind < EnemyKinds; ++kind)
        {
            enemyAssets[kind] = std::make_unique<EnemyAsset>();
            auto& model = *enemyAssets[kind];
            auto& resource = model.data;
            try
            {
                resource.config = manifest.At("resources").At(EnemyKeys[kind]);
                const auto& entry = resource.config.At("enemy_kind");
                if (entry.At("kind").Number() != kind)
                {
                    throw std::runtime_error("enemy kind mismatch");
                }
                model.scale = entry.At("scale").Number();
                model.tint = EnemyTint(entry);
                const auto& bounds = resource.config.At("bounds_m");
                resource.width = bounds.At("width_x").Number();
                resource.depth = bounds.At("depth_front_back").Number();
                resource.height = bounds.At("height").Number();
                if (model.scale <= 0 || resource.width <= 0 || resource.depth <= 0 || resource.height <= 0)
                {
                    throw std::runtime_error("enemy bounds or scale");
                }
                std::wstring issue;
                if (!resource.asset.Load(ResourcePath(resource.config), issue))
                {
                    throw std::runtime_error("enemy GLB load");
                }
                if (resource.asset.triangles != size_t(resource.config.At("triangles").Number()) ||
                    resource.asset.primitives.size() != size_t(resource.config.At("primitives").Number()) ||
                    resource.asset.skins.empty())
                {
                    throw std::runtime_error("enemy mesh counts or skin");
                }
                model.animation = ReadEnemyAnimation(resource);
                resource.asset.BindPose(resource.bind);
                if (!resource.renderer.Initialize(resource.asset, issue))
                {
                    throw std::runtime_error("enemy GPU load");
                }
                resource.loaded = true;
                PerformanceProfiler::Get().WorldEvent(
                    "{\"event\":\"enemy_asset_loaded\",\"enemy_kind\":" + std::to_string(kind) +
                    ",\"resource\":\"" + EnemyKeys[kind] + "\"}");
            }
            catch (const std::exception&)
            {
                resource.loaded = false;
                resource.renderer.Shutdown();
                error += L"일부 적 모델을 읽지 못해 대체 외형을 사용합니다.\n";
                PerformanceProfiler::Get().WorldEvent(
                    "{\"event\":\"enemy_asset_load_failed\",\"enemy_kind\":" + std::to_string(kind) +
                    ",\"resource\":\"" + EnemyKeys[kind] + "\",\"fallback\":\"" +
                    (wolf.loaded ? "wolf" : "2d") + "\"}");
            }
        }
    }

    WorldSet::EnemyVisual WorldSet::EnemyResource(int kind) const
    {
        if (!renderEnabled || kind < 0 || kind >= EnemyKinds)
        {
            return {};
        }
        if (enemyAssets[kind] && enemyAssets[kind]->data.loaded)
        {
            auto& model = *enemyAssets[kind];
            return {&model.data, &model.animation, model.scale, model.tint};
        }
        if (resources[Wolf] && resources[Wolf]->loaded)
        {
            const int family = kind % MonsterKinds;
            return {resources[Wolf].get(),
                    &wolfAnimation,
                    wolfScale[family] * (IsBoss(kind) ? 1.9f : 1.f),
                    wolfTint[family]};
        }
        return {};
    }

    bool WorldSet::EnemyMeshEnabled(int kind) const
    {
        return Enabled(Wolf) && EnemyResource(kind).resource;
    }

    bool WorldSet::EnemyUsesWolf(int kind) const
    {
        return EnemyMeshEnabled(kind) && EnemyResource(kind).resource == resources[Wolf].get();
    }

    void WorldSet::UpdateWolf(ActorId id,
                              int kind,
                              Vec2 position,
                              Vec2 target,
                              float windup,
                              int health,
                              float dt,
                              bool visible)
    {
        auto visual = EnemyResource(kind);
        if (!ready || !visual.resource)
        {
            wolves.erase(id);
            return;
        }
        auto& state = wolves[id];
        const auto& asset = visual.resource->asset;
        const auto& animation = *visual.animation;
        const auto& clips = animation.clips;
        if (!state.initialized || state.source != &asset || (health > 0 && state.health <= 0))
        {
            state = WolfState();
            state.initialized = true;
            state.source = &asset;
            state.position = position;
            state.health = health;
        }
        state.age += dt;
        Vec2 delta = position - state.position;
        float distance = std::sqrt(delta.x * delta.x + delta.y * delta.y);
        float speed = dt > 0 ? distance / dt : 0;
        if (IsBoss(kind)) // longer legs: fewer steps for the same way
        {
            speed /= (std::max)(1.f, visual.scale);
        }
        if (windup > 0 && !state.windup)
        {
            state.attack = 0;
            state.hit = -1;
        }
        else if (state.attack >= 0)
        {
            state.attack += dt;
        }
        state.windup = windup > 0;
        float attackDelay = EnemyWindupSeconds - animation.contact;
        bool attacking = state.attack >= 0 && state.attack < attackDelay + asset.clips[clips[3]].duration;
        if (health > 0 && health < state.health && !attacking)
        {
            state.hit = 0;
        }
        else if (state.hit >= 0)
        {
            state.hit += dt;
        }
        if (health <= 0)
        {
            state.death = state.death < 0 ? 0 : state.death + dt;
        }
        else
        {
            state.death = -1;
        }
        Vec2 facing = distance > .001f && !attacking ? delta : target - position;
        if (health > 0 && facing.x * facing.x + facing.y * facing.y > .00001f)
        {
            float yaw = std::atan2(-facing.x, -facing.y);
            float turn = std::atan2(std::sin(yaw - state.yaw), std::cos(yaw - state.yaw));
            state.yaw += turn * (1 - std::exp(-dt / .04f));
        }
        state.health = health;
        state.position = position;
        float mix =
            (std::max)(0.f, (std::min)(1.f, (speed - animation.walk) / (animation.run - animation.walk)));
        float cycle = asset.clips[clips[1]].duration * (1 - mix) + asset.clips[clips[2]].duration * mix;
        state.phase += dt / cycle;
        state.phase -= std::floor(state.phase);
        // Advance clocks for every entity, but never calculate offscreen skeletons.
        if (!visible || !Enabled(Wolf))
        {
            state.poseReady = false;
            return;
        }
        ProfileScope scope(PerfStage::WolfPose);
        int next = health <= 0                                                                  ? 5
                   : attacking && state.attack >= attackDelay                                   ? 3
                   : state.hit >= 0 && state.hit < asset.clips[clips[4]].duration && !attacking ? 4
                   : speed > .02f                                                               ? 1
                                                                                                : 0;
        if (next != state.state || !state.poseReady)
        {
            state.previous = state.pose.local;
            state.blend = state.poseReady ? 0 : .2f;
            state.state = next;
        }
        using namespace skeletal;
        if (next == 1)
        {
            asset.Sample(clips[1], state.phase, state.target);
            asset.Sample(clips[2], state.phase, state.second);
            for (size_t i = 0; i < state.target.size(); ++i)
            {
                state.target[i].translation =
                    Lerp(state.target[i].translation, state.second[i].translation, mix);
                state.target[i].scale = Lerp(state.target[i].scale, state.second[i].scale, mix);
                state.target[i].rotation = Slerp(state.target[i].rotation, state.second[i].rotation, mix);
            }
        }
        else
        {
            float seconds = next == 5   ? (std::min)(state.death, animation.hold)
                            : next == 4 ? state.hit
                            : next == 3 ? state.attack - attackDelay
                                        : state.age;
            asset.Sample(clips[next], seconds / asset.clips[clips[next]].duration, state.target, next == 0);
        }
        state.blend = (std::min)(.2f, state.blend + dt);
        state.pose.local = state.target;
        if (state.previous.size() == state.target.size() && state.blend < .2f)
        {
            for (size_t i = 0; i < state.target.size(); ++i)
            {
                float t = state.blend / .2f;
                state.pose.local[i].translation =
                    Lerp(state.previous[i].translation, state.target[i].translation, t);
                state.pose.local[i].scale = Lerp(state.previous[i].scale, state.target[i].scale, t);
                state.pose.local[i].rotation = Slerp(state.previous[i].rotation, state.target[i].rotation, t);
            }
        }
        asset.BuildGlobal(state.pose);
        state.poseReady = true;
    }

    bool WorldSet::WolfDraw(ActorId id,
                            Vec2 position,
                            int kind,
                            float size,
                            float flash,
                            skeletal::MeshDraw& draw) const
    {
        if (!EnemyMeshEnabled(kind))
        {
            return false;
        }
        auto found = wolves.find(id);
        if (found == wolves.end() || !found->second.poseReady)
        {
            return false;
        }
        const auto& state = found->second;
        auto visual = EnemyResource(kind);
        auto& resource = *visual.resource;
        if (state.source != &resource.asset)
        {
            return false;
        }
        float scale = visual.scale * size;
        draw = {&resource.renderer,
                &resource.asset,
                &state.pose,
                skeletal::TRS({position.x, 0, position.y},
                              {0, std::sin(state.yaw / 2), 0, std::cos(state.yaw / 2)},
                              {scale, scale, scale})};
        draw.tint = visual.tint;
        draw.category = Wolf;
        if (state.death < 0)
        {
            draw.silhouette =
                skeletal::NpcWolfSilhouetteEnabled ? WolfSilhouette : std::array<float, 4>{{0, 0, 0, 0}};
        }
        draw.flash = flash;
        return true;
    }
} // namespace tutorial

namespace tutorial
{
    namespace
    {
        struct ResidentProfession
        {
            Profession job;
            const char* name;
            const char* key;
        };

        const ResidentProfession ResidentProfessions[] = {
            {Profession::Mayor, "Mayor", "mayor"},
            {Profession::Investigator, "Investigator", "investigator"},
            {Profession::Hunter, "Hunter", "hunter"},
            {Profession::Healer, "Healer", "healer"},
            {Profession::Merchant, "Merchant", "merchant"},
            {Profession::Child, "Child", "child"},
            {Profession::Artisan, "Artisan", "artisan"},
            {Profession::Raider, "Raider", "raider"}};

        // fnv1a32-fmix32-v1: explicit little-endian seed bytes and UTF-8 ID bytes.
        // Do not replace this with std::hash: saved world appearances must be portable.
        unsigned ResidentVariant(std::uint32_t seed, const std::string& story)
        {
            std::uint32_t hash = 2166136261u;
            for (unsigned shift = 0; shift < 32; shift += 8)
            {
                hash ^= (seed >> shift) & 0xffu;
                hash *= 16777619u;
            }
            for (unsigned char byte : story)
            {
                hash ^= byte;
                hash *= 16777619u;
            }
            hash ^= hash >> 16;
            hash *= 0x85ebca6bu;
            hash ^= hash >> 13;
            hash *= 0xc2b2ae35u;
            hash ^= hash >> 16;
            return hash % 2;
        }

        const std::pair<const char*, const char*> NpcBindings[] = {{"NPC_MIRA", "npc_mira"},
                                                                   {"NPC_YENA", "npc_yena"},
                                                                   {"NPC_LEON", "npc_leon"},
                                                                   {"NPC_DORAN", "npc_doran"},
                                                                   {"NPC_OREN", "npc_oren"},
                                                                   {"NPC_SAHA", "npc_saha"},
                                                                   {"NPC_HUNTER_A", "npc_danwoo"},
                                                                   {"NPC_TRADER_A", "npc_hamin"},
                                                                   {"NPC_RAIDER_A", "npc_rak"},
                                                                   {"NPC_NARI", "npc_nari"}};
    } // namespace

    bool WorldSet::NamedNpc(const std::string& story)
    {
        for (const auto& binding : NpcBindings)
        {
            if (story == binding.first)
            {
                return true;
            }
        }
        return false;
    }

    void WorldSet::LoadNpcs(std::wstring& error)
    {
        for (const auto& binding : NpcBindings)
        {
            LoadNpcAsset(binding.second, error);
        }
        // The keeper is a separate Actor, not a resident or a story binding.
        LoadNpcAsset("npc_keeper", error);
        for (const auto& profession : ResidentProfessions)
        {
            for (const char* variant : {"a", "b"})
            {
                std::string key = "res_" + std::string(profession.key) + "_" + variant;
                LoadNpcAsset(key.c_str(), error, profession.name, variant);
            }
        }
    }

    void WorldSet::LoadNpcAsset(const char* key,
                                std::wstring& error,
                                const char* profession,
                                const char* variant)
    {
        if (npcAssets.count(key))
        {
            return;
        }
        auto asset = std::make_unique<NpcAsset>();
        auto& r = asset->data;
        try
        {
            r.config = manifest.At("resources").At(key);
            if (profession && (r.config.At("profession").String() != profession ||
                               r.config.At("variant").String() != variant))
            {
                throw std::runtime_error("resident profession or variant mismatch");
            }
            asset->canAttack = !profession || std::string(profession) != "Child";
            std::wstring issue;
            if (!r.asset.Load(ResourcePath(r.config), issue))
            {
                throw std::runtime_error("NPC GLB load");
            }
            if (r.asset.triangles != size_t(r.config.At("triangles").Number()) ||
                r.asset.primitives.size() != size_t(r.config.At("primitives").Number()))
            {
                throw std::runtime_error("NPC mesh counts");
            }
            const char* roles[] = {"idle", "walk", "run", "attack", "hit", "death"};
            for (int i = 0; i < 6; ++i)
            {
                if (i == 3 && !asset->canAttack)
                {
                    asset->clips[i] = -1;
                    continue;
                }
                const auto& entry = r.config.At("clip_map").At(roles[i]);
                std::string name =
                    entry.type == ManifestJson::Type::String ? entry.String() : entry.At("clip").String();
                asset->clips[i] = -1;
                for (size_t j = 0; j < r.asset.clips.size(); ++j)
                {
                    if (r.asset.clips[j].name == name)
                    {
                        asset->clips[i] = int(j);
                    }
                }
                if (asset->clips[i] < 0)
                {
                    throw std::runtime_error("NPC clip missing");
                }
            }
            asset->walk = r.config.At("clip_map").At("walk").At("speed_mps").Number();
            asset->run = r.config.At("clip_map").At("run").At("speed_mps").Number();
            asset->hold = r.config.At("clip_map").At("death").At("hold_from_seconds").Number();
            r.height = r.config.At("bounds_m").At("height").Number();
            if (r.config.Has("weapon_nodes"))
            {
                auto node = [&](const char* role)
                {
                    std::string name = r.config.At("weapon_nodes").At(role).String();
                    int found = -1;
                    for (size_t i = 0; i < r.asset.nodes.size(); ++i)
                    {
                        if (r.asset.nodes[i].name == name)
                        {
                            if (found >= 0)
                            {
                                throw std::runtime_error("NPC duplicate weapon node");
                            }
                            found = int(i);
                        }
                    }
                    if (found < 0)
                    {
                        throw std::runtime_error("NPC weapon node missing");
                    }
                    return found;
                };
                asset->handNode = node("hand");
                asset->wornNode = node("worn");
                if (asset->handNode == asset->wornNode)
                {
                    throw std::runtime_error("NPC weapon nodes must differ");
                }
                asset->restingVisibility.hiddenNodes.push_back(asset->handNode);
                asset->attackingVisibility.hiddenNodes.push_back(asset->wornNode);
            }
            // v004 expresses the optional RGBA in the silhouette description.
            std::string silhouette = r.config.At("silhouette").String();
            size_t begin = silhouette.find_last_of('('), end = silhouette.find(')', begin);
            if (begin == std::string::npos || end == std::string::npos)
            {
                throw std::runtime_error("NPC silhouette metadata");
            }
            silhouette = silhouette.substr(begin + 1, end - begin - 1);
            std::replace(silhouette.begin(), silhouette.end(), ',', ' ');
            std::istringstream values(silhouette);
            for (float& value : asset->silhouette)
            {
                if (!(values >> value) || value < 0 || value > 1)
                {
                    throw std::runtime_error("NPC silhouette RGBA");
                }
            }
            if (asset->walk <= 0 || asset->run <= asset->walk || asset->hold <= 0)
            {
                throw std::runtime_error("NPC animation parameters");
            }
            if (!r.renderer.Initialize(r.asset, issue))
            {
                throw std::runtime_error("NPC GPU load");
            }
            r.loaded = true;
            PerformanceProfiler::Get().WorldEvent(
                "{\"event\":\"npc_asset_loaded\",\"resource\":\"" + std::string(key) +
                "\",\"primitives\":" + std::to_string(r.asset.primitives.size()) + "}");
        }
        catch (const std::exception&)
        {
            r.renderer.Shutdown();
            error += L"NPC 3D 로딩 실패: 기존 주민 외형을 사용합니다.\n";
            PerformanceProfiler::Get().WorldEvent("{\"event\":\"npc_asset_load_failed\",\"resource\":\"" +
                                                  std::string(key) + "\"}");
        }
        npcAssets.emplace(key, std::move(asset));
    }

    void WorldSet::UpdateNpc(const std::string& story,
                             Profession profession,
                             std::uint32_t seed,
                             ActorId id,
                             Vec2 position,
                             Vec2 heading,
                             int health,
                             float attackPhase,
                             float dt,
                             bool visible)
    {
        std::string key;
        for (const auto& b : NpcBindings)
        {
            if (story == b.first)
            {
                key = b.second;
            }
        }
        if (!ready)
        {
            return;
        }
        const char* variant = nullptr;
        if (key.empty())
        {
            for (const auto& role : ResidentProfessions)
            {
                if (profession == role.job)
                {
                    variant = ResidentVariant(seed, story) ? "b" : "a";
                    key = "res_" + std::string(role.key) + "_" + variant;
                    break;
                }
            }
        }
        if (key.empty())
        {
            return;
        }
        auto previous = npcStates.find(id);
        bool assigned = previous == npcStates.end() || previous->second.key != key;
        UpdateNpcInstance(key.c_str(),
                          id,
                          position,
                          heading,
                          health,
                          profession == Profession::Child ? -1 : attackPhase,
                          dt,
                          visible);
        if (variant && assigned && npcStates.count(id))
        {
            PerformanceProfiler::Get().WorldEvent("{\"event\":\"npc_variant_assigned\",\"story_id\":\"" +
                                                  story + "\",\"map_seed\":" + std::to_string(seed) +
                                                  ",\"resource\":\"" + key + "\",\"variant\":\"" + variant +
                                                  "\",\"hash_algorithm\":\"fnv1a32-fmix32-v1\"}");
        }
    }

    void WorldSet::UpdateKeeper(ActorId id, Vec2 position, Vec2 heading, float dt, bool visible)
    {
        UpdateNpcInstance("npc_keeper", id, position, heading, 100, -1, dt, visible, true);
    }

    void WorldSet::UpdateNpcInstance(const char* key,
                                     ActorId id,
                                     Vec2 position,
                                     Vec2 heading,
                                     int health,
                                     float attackPhase,
                                     float dt,
                                     bool visible,
                                     bool idleOnly)
    {
        if (!ready)
        {
            return;
        }
        auto found = npcAssets.find(key);
        if (found == npcAssets.end() || !found->second->data.loaded)
        {
            npcStates.erase(id);
            return;
        }
        auto& a = *found->second;
        if (!a.canAttack)
        {
            attackPhase = -1;
        }
        auto& asset = a.data.asset;
        auto& s = npcStates[id];
        if (!s.initialized || s.key != key || (health > 0 && s.health <= 0))
        {
            s = NpcState();
            s.key = key;
            s.initialized = true;
            s.position = position;
            s.health = health;
            s.yaw = std::atan2(-heading.x, -heading.y);
        }
        Vec2 delta = position - s.position;
        float distance = std::sqrt(delta.x * delta.x + delta.y * delta.y), speed = dt > 0 ? distance / dt : 0;
        s.age += dt;
        if (health > 0 && health < s.health && attackPhase < 0)
        {
            s.hit = 0;
        }
        else if (s.hit >= 0)
        {
            s.hit += dt;
        }
        if (health <= 0)
        {
            s.death = s.death < 0 ? 0 : s.death + dt;
        }
        else
        {
            s.death = -1;
        }
        if (attackPhase >= 0)
        {
            s.hit = -1;
        }
        Vec2 facing = distance > .0001f ? delta : heading;
        if (health > 0)
        {
            float yaw = std::atan2(-facing.x, -facing.y);
            s.yaw += std::atan2(std::sin(yaw - s.yaw), std::cos(yaw - s.yaw)) * (1 - std::exp(-dt / .06f));
        }
        s.position = position;
        s.health = health;
        s.weaponAttack = !idleOnly && health > 0 && attackPhase >= 0 && a.handNode >= 0;
        float mix = (std::max)(0.f, (std::min)(1.f, (speed - a.walk) / (a.run - a.walk)));
        float cycle = asset.clips[a.clips[1]].duration * (1 - mix) + asset.clips[a.clips[2]].duration * mix;
        s.phase += dt / cycle;
        s.phase -= std::floor(s.phase);
        if (!visible || !Enabled(Npcs) ||
            (health <= 0 && (ResidentDeathSeconds <= 0 || s.death >= ResidentDeathSeconds)))
        {
            s.poseReady = false;
            return;
        }
        ProfileScope scope(PerfStage::NpcPose);
        PerformanceProfiler::Get().Count(PerfCounter::NpcPoseUpdates);
        int next = idleOnly                                                 ? 0
                   : health <= 0                                            ? 5
                   : attackPhase >= 0                                       ? 3
                   : s.hit >= 0 && s.hit < asset.clips[a.clips[4]].duration ? 4
                   : speed > .02f                                           ? 1
                                                                            : 0;
        if (next != s.state || !s.poseReady)
        {
            s.previous = s.pose.local;
            s.blend = s.poseReady ? 0 : .2f;
            s.state = next;
        }
        using namespace skeletal;
        if (next == 1)
        {
            asset.Sample(a.clips[1], s.phase, s.target);
            asset.Sample(a.clips[2], s.phase, s.second);
            for (size_t i = 0; i < s.target.size(); ++i)
            {
                s.target[i].translation = Lerp(s.target[i].translation, s.second[i].translation, mix);
                s.target[i].scale = Lerp(s.target[i].scale, s.second[i].scale, mix);
                s.target[i].rotation = Slerp(s.target[i].rotation, s.second[i].rotation, mix);
            }
        }
        else
        {
            float t = next == 3   ? attackPhase
                      : next == 5 ? s.death / a.hold
                      : next == 4 ? s.hit / asset.clips[a.clips[4]].duration
                                  : s.age / asset.clips[a.clips[0]].duration;
            asset.Sample(a.clips[next], t, s.target, next == 0);
        }
        s.blend = (std::min)(.2f, s.blend + dt);
        s.pose.local = s.target;
        if (s.previous.size() == s.target.size() && s.blend < .2f)
        {
            for (size_t i = 0; i < s.target.size(); ++i)
            {
                float t = s.blend / .2f;
                s.pose.local[i].translation = Lerp(s.previous[i].translation, s.target[i].translation, t);
                s.pose.local[i].scale = Lerp(s.previous[i].scale, s.target[i].scale, t);
                s.pose.local[i].rotation = Slerp(s.previous[i].rotation, s.target[i].rotation, t);
            }
        }
        asset.BuildGlobal(s.pose);
        s.poseReady = true;
    }

    bool WorldSet::NpcMesh(ActorId id) const
    {
        auto s = npcStates.find(id);
        return Enabled(Npcs) && s != npcStates.end() && npcAssets.at(s->second.key)->data.loaded;
    }

    bool WorldSet::NpcCorpse(ActorId id) const
    {
        auto s = npcStates.find(id);
        return NpcMesh(id) && s->second.health <= 0 && s->second.death >= 0 &&
               s->second.death < ResidentDeathSeconds;
    }

    bool WorldSet::NpcWeaponAttack(ActorId id) const
    {
        return NpcMesh(id) && npcStates.at(id).weaponAttack;
    }

    float WorldSet::NpcLabelHeight(ActorId id, float fallback) const
    {
        auto s = npcStates.find(id);
        return NpcMesh(id) ? npcAssets.at(s->second.key)->data.height * 47.76505f + 12 : fallback;
    }

    bool WorldSet::NpcDraw(ActorId id, Vec2 position, skeletal::MeshDraw& draw)
    {
        if (!NpcMesh(id))
        {
            return false;
        }
        auto& s = npcStates.at(id);
        if (!s.poseReady || (s.health <= 0 && !NpcCorpse(id)))
        {
            return false;
        }
        auto& r = npcAssets.at(s.key)->data;
        draw = {&r.renderer,
                &r.asset,
                &s.pose,
                skeletal::TRS({position.x, 0, position.y}, {0, std::sin(s.yaw / 2), 0, std::cos(s.yaw / 2)})};
        draw.category = Npcs;
        const auto& npcAsset = *npcAssets.at(s.key);
        draw.visibility = npcAsset.handNode < 0 ? nullptr
                          : s.weaponAttack      ? &npcAsset.attackingVisibility
                                                : &npcAsset.restingVisibility;
        draw.silhouette = skeletal::NpcWolfSilhouetteEnabled && s.health > 0
                              ? npcAssets.at(s.key)->silhouette
                              : std::array<float, 4>{{0, 0, 0, 0}};
        return true;
    }
} // namespace tutorial
