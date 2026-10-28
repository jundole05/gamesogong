#include "WorldSet.h"

namespace tutorial
{
    void WorldSet::UpdateWolf(ActorId id,
                              Vec2 position,
                              Vec2 target,
                              float windup,
                              int health,
                              float dt,
                              bool visible)
    {
        if (!ready || !resources[Wolf]->loaded)
        {
            return;
        }
        auto& state = wolves[id];
        const auto& asset = resources[Wolf]->asset;
        if (!state.initialized || (health > 0 && state.health <= 0))
        {
            state = WolfState();
            state.initialized = true;
            state.position = position;
            state.health = health;
        }
        state.age += dt;
        Vec2 delta = position - state.position;
        float distance = std::sqrt(delta.x * delta.x + delta.y * delta.y);
        float speed = dt > 0 ? distance / dt : 0;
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
        float attackDelay = .72f - contact;
        bool attacking = state.attack >= 0 && state.attack < attackDelay + asset.clips[wolfClips[3]].duration;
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
        float mix = (std::max)(0.f, (std::min)(1.f, (speed - walkSpeed) / (runSpeed - walkSpeed)));
        float cycle =
            asset.clips[wolfClips[1]].duration * (1 - mix) + asset.clips[wolfClips[2]].duration * mix;
        state.phase += dt / cycle;
        state.phase -= std::floor(state.phase);
        // Advance clocks for every entity, but never calculate offscreen skeletons.
        if (!visible || !Enabled(Wolf))
        {
            state.poseReady = false;
            return;
        }
        ProfileScope scope(PerfStage::WolfPose);
        int next = health <= 0                                                                      ? 5
                   : attacking && state.attack >= attackDelay                                       ? 3
                   : state.hit >= 0 && state.hit < asset.clips[wolfClips[4]].duration && !attacking ? 4
                   : speed > .02f                                                                   ? 1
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
            asset.Sample(wolfClips[1], state.phase, state.target);
            asset.Sample(wolfClips[2], state.phase, state.second);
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
            float seconds = next == 5   ? state.death
                            : next == 4 ? state.hit
                            : next == 3 ? state.attack - attackDelay
                                        : state.age;
            asset.Sample(wolfClips[next],
                         seconds / asset.clips[wolfClips[next]].duration,
                         state.target,
                         next == 0);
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

    bool WorldSet::WolfDraw(ActorId id, Vec2 position, int kind, float flash, skeletal::MeshDraw& draw) const
    {
        if (!Enabled(Wolf) || kind < 0 || kind > 2)
        {
            return false;
        }
        auto found = wolves.find(id);
        if (found == wolves.end() || !found->second.poseReady)
        {
            return false;
        }
        const auto& state = found->second;
        auto& resource = *resources[Wolf];
        float scale = wolfScale[kind];
        draw = {&resource.renderer,
                &resource.asset,
                &state.pose,
                skeletal::TRS({position.x, 0, position.y},
                              {0, std::sin(state.yaw / 2), 0, std::cos(state.yaw / 2)},
                              {scale, scale, scale})};
        draw.tint = wolfTint[kind];
        draw.category = Wolf;
        if (state.death < 0)
        {
            draw.silhouette = WolfSilhouette;
        }
        if (flash > 0)
        {
            for (int c = 0; c < 3; ++c)
            {
                draw.tint[c] = draw.tint[c] * .45f + .55f;
            }
        }
        return true;
    }
} // namespace tutorial
