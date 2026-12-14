#include "WorldPlayer.h"
#include "PerformanceProfiler.h"
#include <windows.h>

namespace tutorial
{
    namespace
    {
        constexpr const char* SwordNode = "prop_sword_common_v001";
    }

    bool WorldPlayer::Initialize(const std::wstring& modelPath, std::wstring& error)
    {
        if (!asset.Load(modelPath, error))
        {
            return false;
        }
        const char* names[] = {"hum_idle_relaxed",
                               "hum_walk_fwd",
                               "hum_run_fwd",
                               "hum_sprint_fwd",
                               "hum_attack_sword",
                               "hum_dodge",
                               "hum_hit_react",
                               "hum_death"};
        for (int i = 0; i < 8; ++i)
        {
            clips[i] = -1;
            for (size_t j = 0; j < asset.clips.size(); ++j)
            {
                if (asset.clips[j].name == names[i])
                {
                    clips[i] = int(j);
                }
            }
            if (clips[i] < 0)
            {
                error = L"플레이어의 필수 애니메이션이 없습니다.";
                return false;
            }
        }
        const char* fingers[] = {"index", "middle", "ring", "little", "thumb"};
        for (size_t i = 0; i < asset.nodes.size(); ++i)
        {
            for (const char* finger : fingers)
            {
                if (asset.nodes[i].name == std::string(finger) + "_01.R" ||
                    asset.nodes[i].name == std::string(finger) + "_02.R")
                {
                    gripNodes.push_back(int(i));
                }
            }
        }
        if (gripNodes.size() != 10)
        {
            error = L"검을 쥘 손가락 뼈 10개가 없습니다.";
            return false;
        }
        asset.Sample(clips[4], 0, gripPose, false);
        if (!renderer.Initialize(asset, error))
        {
            return false;
        }
        asset.BindPose(pose);
        ready = true;
        PerformanceProfiler::Get().WorldEvent(
            "{\"event\":\"world_player_asset\",\"vertices\":" + std::to_string(asset.vertices) +
            ",\"triangles\":" + std::to_string(asset.triangles) +
            ",\"primitives\":" + std::to_string(asset.primitives.size()) + "}");
        ResetPose({1, 0});
        return true;
    }

    void WorldPlayer::ResetPose(Vec2 direction)
    {
        if (!ready)
        {
            return;
        }
        state = 0;
        previous.clear();
        blendTime = .2f;
        actionTime = 0;
        wasDodging = false;
        yaw = std::atan2(-direction.x, -direction.y);
        Update(0, direction, 0, -1, false, false, false);
    }

    void WorldPlayer::Shutdown()
    {
        renderer.Shutdown();
        for (auto& piece : worn)
        {
            piece.renderer.Shutdown();
            piece.ready = false;
            piece.key.clear();
        }
        hidden.hiddenNodes.clear();
        ready = false;
    }

    void WorldPlayer::Update(float dt,
                             Vec2 direction,
                             float speed,
                             float attackPhase,
                             bool dodging,
                             bool hit,
                             bool dead)
    {
        footContact = false;
        if (!ready)
        {
            return;
        }
        ProfileScope scope(PerfStage::SkeletalAnimation);
        using namespace skeletal;
        idleTime += dt;
        actionTime += dt;
        float targetYaw = std::atan2(-direction.x, -direction.y);
        float delta = std::atan2(std::sin(targetYaw - yaw), std::cos(targetYaw - yaw));
        yaw += delta * (1 - std::exp(-dt / .033f));
        int next = 0;
        if (dead)
        {
            next = 7;
        }
        else if (dodging || (state == 5 && actionTime < asset.clips[clips[5]].duration && speed < .01f))
        {
            next = 5;
        }
        else if (attackPhase >= 0)
        {
            next = 4;
        }
        else if (hit || (state == 6 && actionTime < asset.clips[clips[6]].duration))
        {
            next = 6;
        }
        if (next != state || (dodging && !wasDodging) || (hit && next == 6))
        {
            previous = pose.local;
            blendTime = 0;
            actionTime = 0;
            state = next;
        }
        wasDodging = dodging;
        if (state == 0)
        {
            int low = 0, high = 1;
            float mix = 0;
            speed = (std::max)(0.f, (std::min)(7.5f, speed));
            if (std::abs(speed - moveTarget) > .01f)
            {
                moveSource = moveSpeed;
                moveTarget = speed;
                moveBlend = 0;
            }
            moveBlend = (std::min)(.2f, moveBlend + dt);
            moveSpeed = moveSource + (moveTarget - moveSource) * moveBlend / .2f;
            speed = moveSpeed;
            if (speed <= 1.15f)
            {
                mix = speed / 1.15f;
            }
            else if (speed <= 3)
            {
                low = 1;
                high = 2;
                mix = (speed - 1.15f) / 1.85f;
            }
            else
            {
                low = 2;
                high = 3;
                mix = (std::min)(1.f, (speed - 3) / 3);
            }
            float duration = asset.clips[clips[low == 0 ? 1 : low]].duration * (1 - mix) +
                             asset.clips[clips[high]].duration * mix;
            float oldPhase = phase;
            phase += dt / duration * (speed > 6 ? speed / 6 : 1);
            // Shared locomotion phase: alternating contacts at 0 and 0.5.
            footContact = int(oldPhase * 2) != int(phase * 2);
            phase -= std::floor(phase);
            asset.Sample(clips[low], low == 0 ? idleTime / 3 : phase, target);
            asset.Sample(clips[high], phase, second);
            for (size_t i = 0; i < target.size(); ++i)
            {
                target[i].translation = Lerp(target[i].translation, second[i].translation, mix);
                target[i].scale = Lerp(target[i].scale, second[i].scale, mix);
                target[i].rotation = Slerp(target[i].rotation, second[i].rotation, mix);
            }
        }
        else
        {
            float t = actionTime / asset.clips[clips[state]].duration;
            // Piecewise warp: preserve the game hit at 45%, align visual contact at 45.8%.
            if (state == 4)
            {
                t = attackPhase <= .45f ? attackPhase * .458f / .45f
                                        : .458f + (attackPhase - .45f) * .542f / .55f;
            }
            asset.Sample(clips[state], t, target, false);
        }
        blendTime = (std::min)(.2f, blendTime + dt);
        pose.local = target;
        if (previous.size() == target.size() && blendTime < .2f)
        {
            float t = blendTime / .2f;
            for (size_t i = 0; i < target.size(); ++i)
            {
                pose.local[i].translation = Lerp(previous[i].translation, target[i].translation, t);
                pose.local[i].scale = Lerp(previous[i].scale, target[i].scale, t);
                pose.local[i].rotation = Slerp(previous[i].rotation, target[i].rotation, t);
            }
        }
        if (grip)
        {
            for (int i : gripNodes)
            {
                pose.local[i].rotation = gripPose[i].rotation;
            }
        }
        asset.BuildGlobal(pose);
    }

    int WorldPlayer::FindNode(const std::string& name) const
    {
        for (size_t i = 0; i < asset.nodes.size(); ++i)
        {
            if (asset.nodes[i].name == name)
            {
                return int(i);
            }
        }
        return -1;
    }

    bool WorldPlayer::Load(Piece& piece, const std::string& key, const std::wstring& folder)
    {
        piece.renderer.Shutdown();
        piece.asset = {};
        piece.pose = {};
        piece.bones.clear();
        piece.ready = false;
        piece.key = key;
        if (key.empty())
        {
            return false;
        }
        std::wstring error;
        const std::wstring path = folder + L"worn_" + std::wstring(key.begin(), key.end()) + L"_v001.glb";
        // A piece that cannot be read leaves the hero in the plain clothes; it is not tried again.
        if (!piece.asset.Load(path, error) || !piece.renderer.Initialize(piece.asset, error))
        {
            piece.renderer.Shutdown();
            PerformanceProfiler::Get().WorldEvent("{\"event\":\"equipment_model_failed\",\"key\":\"" + key +
                                                  "\"}");
            return false;
        }
        piece.asset.BindPose(piece.pose);
        for (const auto& node : piece.asset.nodes)
        {
            piece.bones.push_back(FindNode(node.name));
        }
        piece.ready = true;
        PerformanceProfiler::Get().WorldEvent("{\"event\":\"equipment_model\",\"key\":\"" + key +
                                              "\",\"triangles\":" + std::to_string(piece.asset.triangles) +
                                              "}");
        return true;
    }

    void WorldPlayer::Wear(const std::string& weapon, const std::string& armor, const std::wstring& folder)
    {
        if (!ready || (worn[0].key == weapon && worn[1].key == armor))
        {
            return;
        }
        const std::string* keys[] = {&weapon, &armor};
        for (int i = 0; i < 2; ++i)
        {
            if (worn[i].key != *keys[i])
            {
                Load(worn[i], *keys[i], folder);
            }
        }
        // The equipment replaces these parts of the plain model.
        hidden.hiddenNodes.clear();
        auto hide = [&](const char* name)
        {
            int node = FindNode(name);
            if (node >= 0)
            {
                hidden.hiddenNodes.push_back(node);
            }
        };
        if (worn[0].ready)
        {
            hide(SwordNode);
        }
        if (worn[1].ready)
        {
            hide("hum_adult_top_work_lodw_v010");
            hide("hum_adult_bottom_lodw_v010");
            hide("hum_adult_shoe_L_lodw_v010");
            hide("hum_adult_shoe_R_lodw_v010");
            for (const auto& node : worn[1].asset.nodes)
            {
                if (node.name.find("_helmet") != std::string::npos)
                {
                    hide("hum_adult_hair_low_tied_lodw_v010");
                }
            }
        }
    }

    std::uint64_t WorldPlayer::BufferBytes() const
    {
        return renderer.BufferBytes() + worn[0].renderer.BufferBytes() + worn[1].renderer.BufferBytes();
    }

    void WorldPlayer::Draw(Vec2 position, float flash, std::vector<skeletal::MeshDraw>& meshes)
    {
        const skeletal::Mat4 place =
            skeletal::TRS({position.x, 0, position.y}, {0, std::sin(yaw / 2), 0, std::cos(yaw / 2)});
        auto add =
            [&](skeletal::MeshRenderer& mesh, const skeletal::Asset& model, const skeletal::Pose& modelPose)
        {
            skeletal::MeshDraw draw{&mesh, &model, &modelPose, place};
            draw.silhouette =
                skeletal::PlayerSilhouetteEnabled ? PlayerSilhouette : std::array<float, 4>{{0, 0, 0, 0}};
            draw.flash = flash;
            meshes.push_back(draw);
        };
        add(renderer, asset, pose);
        meshes.back().visibility = &hidden;
        const int hand = FindNode(SwordNode);
        for (int i = 0; i < 2; ++i)
        {
            auto& piece = worn[i];
            if (!piece.ready)
            {
                continue;
            }
            for (size_t n = 0; n < piece.bones.size(); ++n)
            {
                if (i == 0)
                {
                    // Weapon models are built in the space of the plain sword.
                    if (hand >= 0)
                    {
                        piece.pose.global[n] = pose.global[hand];
                    }
                }
                else if (piece.bones[n] >= 0)
                {
                    piece.pose.global[n] = pose.global[piece.bones[n]];
                }
            }
            add(piece.renderer, piece.asset, piece.pose);
        }
    }
} // namespace tutorial
