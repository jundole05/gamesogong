#pragma once

#include "Test3DAsset.h"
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
        } uniforms;

        Asset asset;
        std::vector<GpuPrimitive> geometry;
        GpuPrimitive ground;
        GLuint program = 0;
        std::uint64_t gpuBufferBytes = 0;
        std::array<Pose, 40> poses;
        std::array<tutorial::Actor, 40> characters;
        tutorial::Actor floorActor{tutorial::ActorKind::Terrain, {}, L"3D 시험 바닥"};
        std::array<Query, 8> queries{};
        int viewX = 0, viewY = 0, viewW = 1280, viewH = 720;
        int count = 1, visibleCount = 0, from = -1, to = -1, qcPart = 0, qcActor = 0;
        bool keys[256] = {}, paused = false, inPlace = true, bind = false, focused = true;
        float phase = 0, blend = 1, multiplier = 1, yaw = Pi, cameraAngle = Pi / 4, zoom = 4.5f;
        float noticeTime = 0;
        Vec3 position;
        float movementSpeed = 0;
        std::wstring modelPath, gpuName, stats = L"지표 측정 대기", notice;
        std::string gpuRaw;
        double lastGpuMs = -1, animationMs = 0, submissionMs = 0;
        unsigned generation = 0, warmup = 30;
        Clock::time_point lastFrame{}, windowStart{};
        std::vector<double> intervals;
        double animationSum = 0, submissionSum = 0, gpuSum = 0;
        unsigned gpuSamples = 0;
        void SelectClip(int clip);
        void SetCount(int number);
        void ResetMeasurement();
        void RecordFrame(Clock::time_point now);
        void RecordQC();
        void RecordSettings(const char* event);
        GpuPrimitive Upload(const std::vector<SkinVertex>& vertices,
                            const std::vector<std::uint32_t>& indices);
        void Delete(GpuPrimitive& primitive);
    };
} // namespace test3d
