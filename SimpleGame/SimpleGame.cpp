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
#include <windows.h>
#include <chrono>
#include <algorithm>

#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "gdi32.lib")

namespace
{
    tutorial::TutorialRenderer renderer;

    tutorial::FirstLevel firstLevel;
    tutorial::WorldMonitor monitor;
    bool ready = false;
    using Clock = std::chrono::steady_clock;
    Clock::time_point previous;

    void Display()
    {
        if (ready)
        {
            auto& profiler = tutorial::PerformanceProfiler::Get();
            profiler.BeginFrame();
            {
                tutorial::ProfileScope renderScope(tutorial::PerfStage::Render);
                firstLevel.Draw(renderer);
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
        firstLevel.PointerLeave();
    }

    void KeyDown(unsigned char k, int, int)
    {
        tutorial::PerformanceProfiler::Get().Count(tutorial::PerfCounter::InputEvents);
        firstLevel.KeyDown(k);
    }

    void KeyUp(unsigned char k, int, int)
    {
        tutorial::PerformanceProfiler::Get().Count(tutorial::PerfCounter::InputEvents);
        firstLevel.KeyUp(k);
    }

    void PointerMotion(int x, int y)
    {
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
            monitor.Publish(firstLevel, false, true, false);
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
            firstLevel.Update((std::min)(dt, .05f));
        }
        else
        {
            firstLevel.ClearInput();
        }
        glutPostRedisplay();
        monitor.Publish(firstLevel, process == GetCurrentProcessId());
        glutTimerFunc(16, Tick, 0);
    }
} // namespace

int main(int argc, char** argv)
{
    for (int i = 1; i < argc; ++i)
    {
        if (std::string(argv[i]) == "--tutorial")
        {
            // Legacy option now enters the same connected world.
            for (int j = i; j < argc - 1; ++j)
            {
                argv[j] = argv[j + 1];
            }
            argv[--argc] = nullptr;
            --i;
        }
    }

    tutorial::PerformanceProfiler::Get().Initialize("open_world");
    SetProcessDPIAware();
    glutInit(&argc, argv);
    glutInitContextVersion(3, 3);
    glutInitContextProfile(GLUT_CORE_PROFILE);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowSize(1280, 720);
    glutInitWindowPosition(70, 50);
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
    glutCreateWindow("Ermarin");
    // FreeGLUT's title API is ANSI; replace it via Win32 to preserve Korean text.
    SetWindowTextW(GetActiveWindow(), L"에르마린의 잔광 — 여울목 열린 세계");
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
    if (!renderer.Initialize())
    {
        MessageBoxW(nullptr,
                    L"셰이더를 초기화하지 못했습니다. Visual Studio 출력 창의 그래픽 오류를 확인해 주세요.",
                    L"렌더러 초기화 실패",
                    MB_OK | MB_ICONERROR);
        return 1;
    }
    ready = true;
    renderer.PrepareLevelAssets();
    firstLevel.Reset();
    monitor.Publish(firstLevel, true, true);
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
    glutTimerFunc(16, Tick, 0);
    glutMainLoop();
    Close();
    return 0;
}
