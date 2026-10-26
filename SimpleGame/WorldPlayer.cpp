#include "WorldPlayer.h"
#include "PerformanceProfiler.h"
#include <windows.h>

namespace tutorial
{
    bool WorldPlayer::Initialize(std::wstring& error)
    {
        wchar_t executable[32768] = {};
        DWORD length = GetModuleFileNameW(nullptr, executable, 32768);
        if (!length || length >= 32768)
        {
            error = L"실행 파일 경로를 찾지 못했습니다.";
            return false;
        }
        std::wstring path(executable, length);
        path.resize(path.find_last_of(L"\\/"));
        path += L"\\Resources\\Characters\\Human\\GameLODW_v010\\Exports\\hum_adult_lodw_worn_sword_v010.glb";
        if (!asset.Load(path, error))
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
            phase += dt / duration * (speed > 6 ? speed / 6 : 1);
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

    skeletal::MeshDraw WorldPlayer::DrawItem(Vec2 position)
    {
        return {&renderer,
                &asset,
                &pose,
                skeletal::TRS({position.x, 0, position.y}, {0, std::sin(yaw / 2), 0, std::cos(yaw / 2)})};
    }
} // namespace tutorial
