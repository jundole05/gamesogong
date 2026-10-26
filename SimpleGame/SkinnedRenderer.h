#pragma once
#include "SkinnedTextures.h"

namespace skeletal
{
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
                  float brightness = 1);

        std::uint64_t BufferBytes() const
        {
            return bufferBytes;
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
        std::uint64_t bufferBytes = 0;
    };

    struct MeshDraw
    {
        MeshRenderer* renderer;
        const Asset* asset;
        const Pose* pose;
        Mat4 transform;
    };

    // CODE-002 can submit more shared meshes with independent transforms/poses here.
    void DrawMeshes(std::vector<MeshDraw>& items, const Mat4& camera, Vec3 eye, float brightness);
} // namespace skeletal
