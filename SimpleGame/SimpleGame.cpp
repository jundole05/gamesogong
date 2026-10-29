/*
Copyright 2022 Lee Taek Hee (Tech University of Korea)
This program is free software: you can redistribute it and/or modify
it under the terms of the What The Hell License. Do it plz.
This program is distributed WITHOUT ANY WARRANTY.
*/
#include "stdafx.h"
#include "Dependencies/glew.h"
#include "Dependencies/freeglut.h"
#include "TutorialRenderer.h"

#include "FirstLevel.h"
#include "WorldMonitor.h"
#include "PerformanceProfiler.h"
#include "Test3DScene.h"
#include <windows.h>
#include <chrono>
#include <algorithm>
#include <memory>

#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "gdi32.lib")

namespace
{
    tutorial::TutorialRenderer renderer;

    tutorial::FirstLevel firstLevel;
    bool legacyRendering = false;
    tutorial::WorldMonitor monitor;
    std::unique_ptr<test3d::Scene> skeletalTest;
    bool testMode = false;
    bool ready = false;
    using Clock = std::chrono::steady_clock;
    Clock::time_point previous;

    bool ParseWorldSeed(const std::string& text, std::uint32_t& seed)
    {
        if (text.empty())
        {
            return false;
        }
        seed = 0;
        for (char byte : text)
        {
            if (byte < '0' || byte > '9')
            {
                return false;
            }
            unsigned digit = unsigned(byte - '0');
            if (seed > (0xffffffffu - digit) / 10u)
            {
                return false;
            }
            seed = seed * 10u + digit;
        }
        return true;
    }

    void Display()
    {
        if (ready)
        {
            auto& profiler = tutorial::PerformanceProfiler::Get();
            profiler.BeginFrame();
            {
                tutorial::ProfileScope renderScope(tutorial::PerfStage::Render);
                if (testMode)
                {
                    skeletalTest->Draw(renderer);
                }
                else
                {
                    firstLevel.Draw(renderer);
                }
            }
            {
                tutorial::ProfileScope presentScope(tutorial::PerfStage::Present);
                glutSwapBuffers();
            }
            profiler.EndFrame();
        }
    }

    void Resize(int w, int h)
    {
        renderer.Resize(w, h);
        if (testMode)
        {
            skeletalTest->Resize(w, h);
        }
        firstLevel.PointerLeave();
    }

    void KeyDown(unsigned char k, int, int)
    {
        tutorial::PerformanceProfiler::Get().Count(tutorial::PerfCounter::InputEvents);
        if (testMode)
        {
            if (k == 27)
            {
                glutLeaveMainLoop();
            }
            else
            {
                skeletalTest->KeyDown(k);
            }
        }
        else
        {
            firstLevel.KeyDown(k);
        }
    }

    void KeyUp(unsigned char k, int, int)
    {
        tutorial::PerformanceProfiler::Get().Count(tutorial::PerfCounter::InputEvents);
        if (testMode)
        {
            skeletalTest->KeyUp(k);
        }
        else
        {
            firstLevel.KeyUp(k);
        }
    }

    void PointerMotion(int x, int y)
    {
        if (testMode)
        {
            return;
        }
        tutorial::Vec2 position;
        if (renderer.PointerToCanvas(x, y, position))
        {
            firstLevel.PointerMove(position);
        }
        else
        {
            firstLevel.PointerLeave();
        }
    }

    void PointerEntry(int state)
    {
        if (state == GLUT_LEFT)
        {
            firstLevel.PointerLeave();
        }
    }

    void Mouse(int button, int state, int x, int y)
    {
        if (testMode)
        {
            return;
        }
        tutorial::PerformanceProfiler::Get().Count(tutorial::PerfCounter::InputEvents);
        if (button == GLUT_LEFT_BUTTON)
        {
            tutorial::Vec2 position;
            if (state == GLUT_UP)
            {
                if (renderer.PointerToCanvas(x, y, position))
                {
                    firstLevel.PointerMove(position);
                }
                else
                {
                    firstLevel.PointerLeave();
                }
                firstLevel.PointerUp();
            }
            else if (renderer.PointerToCanvas(x, y, position))
            {
                firstLevel.PointerDown(position);
            }
        }
    }

    void Close()
    {
        if (ready)
        {
            renderer.DrainGPUQueries();
            if (testMode)
            {
                skeletalTest->Shutdown();
            }
            else
            {
                monitor.Publish(firstLevel, false, true, false);
                firstLevel.ShutdownRendering();
            }
            renderer.Shutdown();
            tutorial::PerformanceProfiler::Get().Shutdown();
            ready = false;
        }
    }

    void Tick(int)
    {
        if (!ready)
        {
            return;
        }
        auto now = Clock::now();
        float dt = std::chrono::duration<float>(now - previous).count();
        previous = now;
        DWORD process = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &process);
        if (process == GetCurrentProcessId())
        {
            tutorial::PerformanceProfiler::Get().Count(tutorial::PerfCounter::Updates);
            if (testMode)
            {
                skeletalTest->Update(dt);
            }
            else
            {
                firstLevel.Update((std::min)(dt, .05f));
            }
        }
        else
        {
            if (testMode)
            {
                skeletalTest->ClearInput();
            }
            else
            {
                firstLevel.ClearInput();
            }
        }
        glutPostRedisplay();
        if (!testMode)
        {
            monitor.Publish(firstLevel, process == GetCurrentProcessId());
            glutTimerFunc(16, Tick, 0);
        }
    }

    void TestIdle()
    {
        Tick(0);
    }
} // namespace

int main(int argc, char** argv)
{
    for (int i = 1; i < argc; ++i)
    {
        std::string argument = argv[i];
        bool seedArgument = argument.compare(0, 13, "--world-seed=") == 0;
        if (seedArgument || argument == "--tutorial" || argument == "--test-3d" || argument == "--render-2d")
        {
            if (seedArgument)
            {
                std::uint32_t seed = 0;
                if (!ParseWorldSeed(argument.substr(13), seed))
                {
                    MessageBoxW(nullptr,
                                L"맵 시드는 0부터 4294967295까지의 정수로 입력해 주세요.",
                                L"맵 시드 입력 오류",
                                MB_OK | MB_ICONERROR);
                    return 1;
                }
                firstLevel.SetWorldSeed(seed);
            }
            if (std::string(argv[i]) == "--test-3d")
            {
                testMode = true;
            }
            if (std::string(argv[i]) == "--render-2d")
            {
                legacyRendering = true;
            }
            // Legacy option now enters the same connected world.
            for (int j = i; j < argc - 1; ++j)
            {
                argv[j] = argv[j + 1];
            }
            argv[--argc] = nullptr;
            --i;
        }
    }

    tutorial::PerformanceProfiler::Get().Initialize(testMode ? "skeletal_3d_test" : "open_world");
    SetProcessDPIAware();
    glutInit(&argc, argv);
    glutInitContextVersion(3, 3);
    glutInitContextProfile(GLUT_CORE_PROFILE);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | (testMode ? GLUT_DEPTH : 0));
    glutInitWindowSize(1280, 720);
    glutInitWindowPosition(70, 50);
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
    glutCreateWindow("Ermarin");
    // FreeGLUT's title API is ANSI; replace it via Win32 to preserve Korean text.
    SetWindowTextW(GetActiveWindow(),
                   testMode ? L"에르마린 — 3D 스켈레탈 시험" : L"에르마린의 잔광 — 여울목 열린 세계");
    glewExperimental = GL_TRUE;
    GLenum status = glewInit();
    if (status != GLEW_OK || !GLEW_VERSION_3_3)
    {
        MessageBoxW(nullptr,
                    L"이 프로토타입은 OpenGL 3.3 이상을 지원하는 그래픽 드라이버가 필요합니다.",
                    L"그래픽 초기화 실패",
                    MB_OK | MB_ICONERROR);
        return 1;
    }
    while (glGetError() != GL_NO_ERROR)
    {
    }
    if (!renderer.Initialize(testMode))
    {
        MessageBoxW(nullptr,
                    L"셰이더를 초기화하지 못했습니다. Visual Studio 출력 창의 그래픽 오류를 확인해 주세요.",
                    L"렌더러 초기화 실패",
                    MB_OK | MB_ICONERROR);
        return 1;
    }
    if (testMode)
    {
        std::wstring error;
        skeletalTest = std::make_unique<test3d::Scene>();
        if (!skeletalTest->Initialize(error))
        {
            skeletalTest->Shutdown();
            renderer.Shutdown();
            tutorial::PerformanceProfiler::Get().Shutdown();
            MessageBoxW(nullptr, error.c_str(), L"3D 시험 초기화 실패", MB_OK | MB_ICONERROR);
            return 1;
        }
        skeletalTest->Resize(1280, 720);
    }
    else
    {
        renderer.PrepareLevelAssets();
        firstLevel.Reset();
        firstLevel.InitializeRendering(legacyRendering);
        monitor.Publish(firstLevel, true, true);
    }
    ready = true;
    renderer.Resize(1280, 720);
    tutorial::PerformanceProfiler::Get().FinishStartup();
    previous = Clock::now();
    glutIgnoreKeyRepeat(1);
    glutDisplayFunc(Display);
    glutReshapeFunc(Resize);
    glutKeyboardFunc(KeyDown);
    glutKeyboardUpFunc(KeyUp);
    glutMouseFunc(Mouse);
    glutPassiveMotionFunc(PointerMotion);
    glutMotionFunc(PointerMotion);
    glutEntryFunc(PointerEntry);
    glutCloseFunc(Close);
    if (testMode)
    {
        glutIdleFunc(TestIdle);
    }
    else
    {
        glutTimerFunc(16, Tick, 0);
    }
    glutMainLoop();
    Close();
    return 0;
}
