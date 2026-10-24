#pragma once

#include "Test3DAsset.h"
#include "Test3DTextures.h"
#include "Dependencies/glew.h"
#include "Actor.h"
#include <chrono>

namespace tutorial
{
    class TutorialRenderer;
}

namespace test3d
{
    class Scene
    {
    public:
        bool Initialize(std::wstring& error);
        void Shutdown();
        void Resize(int width, int height);
        void Update(float dt);
        void Draw(tutorial::TutorialRenderer& overlay);
        void KeyDown(unsigned char key);
        void KeyUp(unsigned char key);
        void ClearInput();

    private:
        using Clock = std::chrono::steady_clock;

        struct GpuPrimitive
        {
            GLuint vao = 0, vbo = 0, ebo = 0;
            GLsizei count = 0;
            std::uint64_t vertices = 0;
        };

        struct Query
        {
            GLuint id = 0;
            bool pending = false, measured = false;
            unsigned generation = 0;
        };

        struct Uniforms
        {
            GLint vp = -1, instance = -1, mesh = -1, joints = -1, skinned = -1;
            GLint color = -1, roughness = -1, metallic = -1, eye = -1, floor = -1;
            GLint hasBase = -1, hasNormal = -1, hasMR = -1, normalScale = -1;
        } uniforms;

        struct Playback
        {
            int from = 0, to = 0; // Semantic clip IDs: idle, walk, run; not GLB array indices.
            float gaitPhase = 0, idlePhase = 0, blend = 1;
        };

        Asset asset;
        TextureSet textures;
        std::vector<GpuPrimitive> geometry;
        GpuPrimitive ground;
        GLuint program = 0;
        std::uint64_t gpuBufferBytes = 0;
        std::array<Pose, 100> poses;
        std::array<Playback, 100> playback;
        std::array<tutorial::Actor, 100> characters;
        tutorial::Actor floorActor{tutorial::ActorKind::Terrain, {}, L"3D 시험 바닥"};
        std::array<Query, 8> queries{};
        int viewX = 0, viewY = 0, viewW = 1280, viewH = 720;
        int count = 1, visibleCount = 0, selectedClip = 0, modelVersion = 7, qcPart = 0, qcActor = 0;
        bool bodyVariant = false;
        int cameraPreset = 0;
        int qcClass = 0;
        bool loaded = false, skipNextUpdate = false;
        bool keys[256] = {}, paused = false, inPlace = true, bind = false, focused = true;
        float multiplier = 1, strideMultiplier = 1, yaw = Pi, cameraAngle = Pi / 4, zoom = 2.4f;
        float noticeTime = 0;
        Vec3 position;
        float movementSpeed = 0;
        Vec3 cameraLocalTarget{0, .85f, 0};
        std::uint64_t submittedVertices = 0, submittedTriangles = 0, sceneDrawCalls = 0;
        std::wstring modelPath, gpuName, stats = L"지표 측정 대기", notice;
        std::string gpuRaw;
        double lastGpuMs = -1, animationMs = 0, submissionMs = 0;
        unsigned generation = 0, warmup = 30;
        Clock::time_point lastFrame{}, windowStart{};
        std::vector<double> intervals;
        double animationSum = 0, submissionSum = 0, gpuSum = 0;
        unsigned gpuSamples = 0;
        bool memoryMeasured = false;
        std::uint64_t workingSetBytes = 0, privateBytes = 0;
        void SelectClip(int clip);
        int ClipIndex(int kind) const;
        float ClipPhase(const Playback& state, int kind) const;
        bool LoadModel(int version, bool body, std::wstring& error);
        void ChangeModel(int version, bool body);
        void BindMaterial(const Primitive& primitive);
        void CameraPreset(int preset);
        void ResetPlayback();
        void SetCount(int number);
        void ResetMeasurement();
        void RecordFrame(Clock::time_point now);
        void RecordQC();
        void RecordSettings(const char* event);
        GpuPrimitive Upload(const std::vector<SkinVertex>& vertices,
                            const std::vector<std::uint32_t>& indices,
                            std::size_t referencedVertices);
        void Delete(GpuPrimitive& primitive);
    };
} // namespace test3d
