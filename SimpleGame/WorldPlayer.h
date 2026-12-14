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
        // Puts on the models of these equipment keys (EquipmentItem::IconKey, empty for none). Only the two
        // pieces in use stay loaded.
        void Wear(const std::string& weapon, const std::string& armor, const std::wstring& folder);
        void Draw(Vec2 position, float flash, std::vector<skeletal::MeshDraw>& meshes);
        std::uint64_t BufferBytes() const;

        bool FootContact() const
        {
            return footContact;
        }

        bool ready = false, visible = true, grip = true;
        skeletal::MeshRenderer renderer;

    private:
        struct Piece
        {
            std::string key;
            bool ready = false;
            skeletal::Asset asset;
            skeletal::Pose pose;
            skeletal::MeshRenderer renderer;
            std::vector<int> bones; // the hero's node that moves each node of the piece, or -1
        };

        bool Load(Piece& piece, const std::string& key, const std::wstring& folder);
        int FindNode(const std::string& name) const;

        std::array<Piece, 2> worn; // weapon, armour
        skeletal::NodeVisibility hidden;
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
