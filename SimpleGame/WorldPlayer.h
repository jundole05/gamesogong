#pragma once
#include "SkinnedRenderer.h"
#include "GameMath.h"

namespace tutorial
{
    constexpr float PlayerDeathSeconds = 2.f; // 0 restores immediate revival.
    constexpr float Player3DBrightness = 1.f;
    // Shown where houses or trees hide the player (display-space RGBA). Alpha 0 disables it.
    constexpr std::array<float, 4> PlayerSilhouette{{.62f, .9f, 1.f, .55f}};

    class WorldPlayer
    {
    public:
        bool Initialize(const std::wstring& modelPath, std::wstring& error);
        void Shutdown();
        void ResetPose(Vec2 direction);
        void Update(float dt,
                    Vec2 direction,
                    float speed,
                    float attackPhase,
                    bool dodging,
                    bool hit,
                    bool dead);
        skeletal::MeshDraw DrawItem(Vec2 position);

        bool FootContact() const
        {
            return footContact;
        }

        bool ready = false, visible = true, grip = true, debugProjection = false;
        skeletal::MeshRenderer renderer;

    private:
        skeletal::Asset asset;
        skeletal::Pose pose;
        std::vector<skeletal::Transform> previous, target, second, gripPose;
        std::vector<int> gripNodes;
        int clips[8] = {};
        int state = 0;
        float phase = 0, idleTime = 0, actionTime = 0, blendTime = .2f, yaw = 0;
        bool wasDodging = false, footContact = false;
        float moveSpeed = 0, moveSource = 0, moveTarget = 0, moveBlend = .2f;
    };
} // namespace tutorial
