#pragma once

#include "SkinnedMath.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace skeletal
{
    constexpr int MaxJoints = 56; // Fits the minimum GL 3.3 vertex-uniform budget with other matrices.

    struct SkinVertex
    {
        Vec3 position, normal;
        std::uint32_t joints[4] = {};
        float weights[4] = {};
        float uv[2] = {};
        float tangent[4] = {1, 0, 0, 1};
    };

    struct EmbeddedImage
    {
        std::vector<unsigned char> png;
    };

    struct Texture
    {
        int image = -1;
        int minFilter = 9987, magFilter = 9729, wrapS = 10497, wrapT = 10497;
    };

    struct Primitive
    {
        std::vector<SkinVertex> vertices;
        std::vector<std::uint32_t> indices;
        int node = -1, skin = -1;
        std::size_t referencedVertices = 0;
        std::array<float, 4> color{{.7f, .7f, .7f, 1}};
        float roughness = .8f, metallic = 0;
        int baseTexture = -1, normalTexture = -1, mrTexture = -1;
        float normalScale = 1;
        bool doubleSided = false;
        std::string materialName;
    };

    struct Node
    {
        std::string name;
        int parent = -1;
        Transform bind;
        Mat4 matrix;
        bool hasMatrix = false;
    };

    struct Skin
    {
        std::vector<int> joints;
        std::vector<Mat4> inverseBind;
    };

    struct AnimationTrack
    {
        enum class Path
        {
            Translation,
            Rotation,
            Scale
        };
        int node = -1;
        Path path = Path::Translation;
        bool step = false;
        std::vector<float> times;
        std::vector<std::array<float, 4>> values;
    };

    struct Clip
    {
        std::string name;
        float startTime = 0, duration = 0;
        std::vector<AnimationTrack> tracks;
    };

    struct Pose
    {
        std::vector<Transform> local, target;
        std::vector<Mat4> global;
    };

    class Asset
    {
    public:
        bool Load(const std::wstring& path, std::wstring& error);
        void Evaluate(float sourcePhase, float targetPhase, int from, int to, float blend, Pose& pose) const;
        void BindPose(Pose& pose) const;
        std::vector<Primitive> primitives;
        std::vector<Node> nodes;
        std::vector<Skin> skins;
        std::vector<Clip> clips;
        std::vector<EmbeddedImage> images;
        std::vector<Texture> textures;
        int idle = -1, walk = -1, run = -1;
        std::size_t vertices = 0, triangles = 0, meshCount = 0, sourceBytes = 0;

        void BuildGlobal(Pose& pose) const;
        void Sample(int clip, float phase, std::vector<Transform>& output, bool loop = true) const;

    private:
        std::vector<int> order;
    };
} // namespace skeletal
