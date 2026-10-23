#pragma once

#include "Test3DMath.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace test3d
{
    constexpr int MaxJoints = 56; // Fits the minimum GL 3.3 vertex-uniform budget with other matrices.

    struct SkinVertex
    {
        Vec3 position, normal;
        std::uint32_t joints[4] = {};
        float weights[4] = {};
    };

    struct Primitive
    {
        std::vector<SkinVertex> vertices;
        std::vector<std::uint32_t> indices;
        int node = -1, skin = -1;
        std::size_t referencedVertices = 0;
        std::array<float, 4> color{{.7f, .7f, .7f, 1}};
        float roughness = .8f, metallic = 0;
        bool doubleSided = false;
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
        int idle = -1, walk = -1, run = -1;
        std::size_t vertices = 0, triangles = 0, meshCount = 0, sourceBytes = 0;

    private:
        std::vector<int> order;
        void BuildGlobal(Pose& pose) const;
        void Sample(int clip, float phase, std::vector<Transform>& output) const;
    };
} // namespace test3d
