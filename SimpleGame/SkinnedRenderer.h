#pragma once
#include "SkinnedTextures.h"

namespace skeletal
{
    // Occluders must be at least this far in front (along the view) before a silhouette shows.
    // Keeps grass clumps and the ground under the feet from triggering it.
    constexpr bool PlayerSilhouetteEnabled = false;
    constexpr bool NpcWolfSilhouetteEnabled = true;
    constexpr float SilhouetteGapMetres = .45f;

    struct MeshInstance
    {
        Mat4 transform;
        std::array<float, 4> tint{{1, 1, 1, 1}};
        std::array<float, 4> edges{{0, 0, 0, 0}};
    };

    // A draw may hide a node and its descendants without changing the shared asset or pose.
    struct NodeVisibility
    {
        std::vector<int> hiddenNodes;

        bool Allows(const Asset& asset, int node) const
        {
            for (int hidden : hiddenNodes)
            {
                for (int current = node; current >= 0; current = asset.nodes[current].parent)
                {
                    if (current == hidden)
                    {
                        return false;
                    }
                }
            }
            return true;
        }
    };

    // Mesh data is shared; each draw supplies an independent pose and instance transform.
    class MeshRenderer
    {
    public:
        bool Initialize(const Asset& source, std::wstring& error);
        void Shutdown();
        void Draw(const Asset& asset,
                  const Pose& pose,
                  const Mat4& instance,
                  const Mat4& camera,
                  Vec3 eye,
                  float brightness = 1,
                  std::array<float, 4> tint = {{1, 1, 1, 1}},
                  std::array<float, 4> silhouette = {{0, 0, 0, 0}},
                  const NodeVisibility* visibility = nullptr,
                  float flash = 0);
        void DrawInstances(const Asset& asset,
                           const Pose& bind,
                           int primitive,
                           const std::vector<MeshInstance>& instances,
                           const Mat4& camera,
                           Vec3 eye,
                           bool tintMaterial,
                           bool transparent,
                           bool soil = false);

        std::uint64_t BufferBytes() const
        {
            return bufferBytes + instanceBytes;
        }

        std::uint64_t TextureBytes() const
        {
            return textures.PayloadBytes();
        }

    private:
        struct Geometry
        {
            GLuint vao = 0, vbo = 0, ebo = 0;
            GLsizei count = 0;
        };

        std::vector<Geometry> geometry;
        TextureSet textures;
        GLuint program = 0;
        GLint hitOverlay = -1;
        GLuint instanceBuffer = 0;
        std::uint64_t bufferBytes = 0, instanceBytes = 0;
    };

    struct MeshDraw
    {
        MeshRenderer* renderer;
        const Asset* asset;
        const Pose* pose;
        Mat4 transform;
        std::array<float, 4> tint{{1, 1, 1, 1}};
        int category = -1;
        std::array<float, 4> silhouette{{0, 0, 0, 0}}; // Display-space colour where hidden; alpha 0 disables.
        const NodeVisibility* visibility = nullptr;
        float flash = 0;
    };

    // Draws silhouettes of hidden parts first (needs occluders already in depth), then the meshes.
    // CODE-002 can submit more shared meshes with independent transforms/poses here.
    void DrawMeshes(std::vector<MeshDraw>& items, const Mat4& camera, Vec3 eye, float brightness);
} // namespace skeletal
