/*
Copyright 2022 Lee Taek Hee (Tech University of Korea)
This program is free software: you can redistribute it and/or modify
it under the terms of the What The Hell License. Do it plz.
This program is distributed WITHOUT ANY WARRANTY.
*/
#include "stdafx.h"
#include "Dependencies/glew.h"
#include "WindowInput.h"
#include "TutorialRenderer.h"
#include "FirstLevel.h"
#include "GameAudio.h"
#include "WorldMonitor.h"
#include "PerformanceProfiler.h"
#include "Test3DScene.h"
#include <windows.h>
#include <chrono>
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "gdi32.lib")

namespace
{
    tutorial::TutorialRenderer renderer;
    tutorial::FirstLevel firstLevel;
    tutorial::WorldMonitor monitor;
    std::unique_ptr<test3d::Scene> skeletalTest;
    GLFWwindow* window = nullptr;
    bool legacyRendering = false, testMode = false, ready = false, focused = false;
    int framebufferWidth = 1280, framebufferHeight = 720;
    int swapInterval = 0;
    std::array<unsigned char, GLFW_KEY_LAST + 1> pressedKeys{};
    using Clock = std::chrono::steady_clock;
    Clock::time_point previous;
    constexpr auto WorldInterval = std::chrono::milliseconds(16);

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

    void ClearInput()
    {
        pressedKeys.fill(0);
        if (testMode && skeletalTest)
        {
            skeletalTest->ClearInput();
        }
        else
        {
            firstLevel.ClearInput();
        }
    }

    void Display()
    {
        if (!ready || framebufferWidth <= 0 || framebufferHeight <= 0)
        {
            return;
        }
        auto& profiler = tutorial::PerformanceProfiler::Get();
        profiler.BeginFrame();
        {
            tutorial::ProfileScope scope(tutorial::PerfStage::Render);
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
            tutorial::ProfileScope scope(tutorial::PerfStage::Present);
            glfwSwapBuffers(window);
        }
        profiler.EndFrame();
    }

    void Resize(GLFWwindow*, int w, int h)
    {
        framebufferWidth = w;
        framebufferHeight = h;
        if (!ready)
        {
            return;
        }
        renderer.Resize(w, h);
        if (testMode)
        {
            skeletalTest->Resize(w, h);
        }
        firstLevel.PointerLeave();
    }

    bool CanvasPointer(double x, double y, tutorial::Vec2& position)
    {
        int w = 0, h = 0;
        glfwGetWindowSize(window, &w, &h);
        if (w <= 0 || h <= 0 || framebufferWidth <= 0 || framebufferHeight <= 0)
        {
            return false;
        }
        // GLFW cursor coordinates are window units; the renderer expects framebuffer pixels.
        return renderer.PointerToCanvas(int(std::floor(x * framebufferWidth / w)),
                                        int(std::floor(y * framebufferHeight / h)),
                                        position);
    }

    void Key(GLFWwindow*, int key, int, int action, int modifiers)
    {
        if (!ready || action == GLFW_REPEAT || key < 0 || key > GLFW_KEY_LAST)
        {
            return;
        }
        tutorial::PerformanceProfiler::Get().Count(tutorial::PerfCounter::InputEvents);
        if (action == GLFW_RELEASE)
        {
            // Use the press-time byte even if Shift was released first.
            unsigned char code = pressedKeys[key];
            pressedKeys[key] = 0;
            if (!code)
            {
                return;
            }
            if (testMode)
            {
                skeletalTest->KeyUp(code);
            }
            else
            {
                firstLevel.KeyUp(code);
            }
            return;
        }
        unsigned char code = platform::GameKey(key, modifiers);
        if (!code || pressedKeys[key])
        {
            return;
        }
        pressedKeys[key] = code;
        if (testMode)
        {
            if (code == 27)
            {
                glfwSetWindowShouldClose(window, GLFW_TRUE);
            }
            else
            {
                skeletalTest->KeyDown(code);
            }
        }
        else
        {
            firstLevel.KeyDown(code);
        }
    }

    void PointerMotion(GLFWwindow*, double x, double y)
    {
        if (!ready || testMode)
        {
            return;
        }
        tutorial::Vec2 position;
        if (CanvasPointer(x, y, position))
        {
            firstLevel.PointerMove(position);
        }
        else
        {
            firstLevel.PointerLeave();
        }
    }

    void PointerEntry(GLFWwindow*, int entered)
    {
        if (!entered)
        {
            firstLevel.PointerLeave();
        }
    }

    void Mouse(GLFWwindow*, int button, int action, int)
    {
        if (!ready || testMode || button != GLFW_MOUSE_BUTTON_LEFT)
        {
            return;
        }
        tutorial::PerformanceProfiler::Get().Count(tutorial::PerfCounter::InputEvents);
        double x = 0, y = 0;
        glfwGetCursorPos(window, &x, &y);
        tutorial::Vec2 position;
        bool inside = CanvasPointer(x, y, position);
        if (action == GLFW_RELEASE)
        {
            if (inside)
            {
                firstLevel.PointerMove(position);
            }
            else
            {
                firstLevel.PointerLeave();
            }
            firstLevel.PointerUp();
        }
        else if (action == GLFW_PRESS && inside)
        {
            firstLevel.PointerDown(position);
        }
    }

    void Focus(GLFWwindow*, int active)
    {
        focused = active == GLFW_TRUE;
        ClearInput();
        previous = Clock::now();
    }

    void Close()
    {
        if (!ready)
        {
            return;
        }
        // The GLFW context is still current during all GL and GDI resource cleanup.
        renderer.DrainGPUQueries();
        if (testMode)
        {
            skeletalTest->Shutdown();
        }
        else
        {
            firstLevel.SaveOnExit();
            monitor.Publish(firstLevel, false, true, false);
            tutorial::GameAudio().Shutdown();
            firstLevel.ShutdownRendering();
        }
        renderer.Shutdown();
        tutorial::PerformanceProfiler::Get().Shutdown();
        ready = false;
    }

    void DestroyWindow()
    {
        if (window)
        {
            glfwDestroyWindow(window);
        }
        window = nullptr;
        glfwTerminate();
    }

    void Tick()
    {
        auto now = Clock::now();
        float dt = std::chrono::duration<float>(now - previous).count();
        previous = now;
        // The game world keeps running when another window has focus (the world monitor shows it
        // live); only the 3D test scene stops. Keys held at focus loss are cleared in Focus().
        if (focused || !testMode)
        {
            tutorial::PerformanceProfiler::Get().Count(tutorial::PerfCounter::Updates);
            if (testMode)
            {
                skeletalTest->Update(dt);
            }
            else
            {
                firstLevel.Update((std::min)(dt, .05f));
                firstLevel.UpdateAudioMusic((std::min)(dt, .05f));
            }
        }
        else
        {
            ClearInput();
        }
        if (!testMode)
        {
            monitor.Publish(firstLevel, focused);
            if (!testMode && firstLevel.InSession())
            {
                monitor.OpenViewer();
                if (monitor.TakeViewerFailure())
                {
                    firstLevel.ShowNotice(
                        L"월드 모니터를 열지 못했습니다. 모니터 화면은 Python 3이 설치된 PC에서 열립니다.");
                }
            }
        }
    }
} // namespace

int main(int argc, char** argv)
{
    for (int i = 1; i < argc; ++i)
    {
        std::string argument = argv[i];
        bool seedArgument = argument.compare(0, 13, "--world-seed=") == 0;
        bool swapArgument = argument.compare(0, 16, "--swap-interval=") == 0;
        if (seedArgument || swapArgument || argument == "--tutorial" || argument == "--test-3d" ||
            argument == "--render-2d")
        {
            if (swapArgument)
            {
                auto value = argument.substr(16);
                if (value != "0" && value != "1")
                {
                    MessageBoxW(nullptr,
                                L"수직 동기화 간격은 0 또는 1로 입력해 주세요.",
                                L"실행 인수 오류",
                                MB_OK | MB_ICONERROR);
                    return 1;
                }
                swapInterval = value[0] - '0';
            }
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

    auto& profiler = tutorial::PerformanceProfiler::Get();
    profiler.Initialize(testMode ? "skeletal_3d_test" : "open_world");
    // Keep the existing Windows DPI policy and GDI font rasterization scale.
    SetProcessDPIAware();
    glfwSetErrorCallback(
        [](int code, const char* description)
        {
            tutorial::PerformanceProfiler::Get().WorldEvent(
                "{\"event\":\"glfw_error\",\"code\":" + std::to_string(code) + "}");
            OutputDebugStringA(description);
            OutputDebugStringA("\n");
        });
    if (!glfwInit())
    {
        MessageBoxW(nullptr,
                    L"GLFW를 초기화하지 못했습니다. 그래픽 드라이버와 실행 환경을 확인해 주세요.",
                    L"창 초기화 실패",
                    MB_OK | MB_ICONERROR);
        profiler.Shutdown();
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_DOUBLEBUFFER, GLFW_TRUE);
    glfwWindowHint(GLFW_RED_BITS, 8);
    glfwWindowHint(GLFW_GREEN_BITS, 8);
    glfwWindowHint(GLFW_BLUE_BITS, 8);
    glfwWindowHint(GLFW_ALPHA_BITS, 0);
    glfwWindowHint(GLFW_DEPTH_BITS, testMode ? 24 : 0);
    glfwWindowHint(GLFW_STENCIL_BITS, 0);
    glfwWindowHint(GLFW_SAMPLES, 0);
    glfwWindowHint(GLFW_SRGB_CAPABLE, GLFW_FALSE);
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_FALSE);
    window =
        glfwCreateWindow(1280,
                         720,
                         testMode ? u8"에르마린 — 3D 스켈레탈 시험" : u8"에르마린의 잔광 — 여울목 열린 세계",
                         nullptr,
                         nullptr);
    if (!window)
    {
        MessageBoxW(nullptr,
                    L"OpenGL 3.3 코어 창을 생성하지 못했습니다. 그래픽 드라이버를 확인해 주세요.",
                    L"그래픽 초기화 실패",
                    MB_OK | MB_ICONERROR);
        profiler.Shutdown();
        DestroyWindow();
        return 1;
    }
    glfwSetWindowPos(window, 70, 50);
    glfwMakeContextCurrent(window);
    // Keep the 16ms world scheduler; do not add a second VSync frame cap to the 3D benchmark.
    glfwSwapInterval(swapInterval);
    glewExperimental = GL_TRUE;
    GLenum status = glewInit();
    if (status != GLEW_OK || !GLEW_VERSION_3_3)
    {
        MessageBoxW(nullptr,
                    L"이 프로토타입은 OpenGL 3.3 이상을 지원하는 그래픽 드라이버가 필요합니다.",
                    L"그래픽 초기화 실패",
                    MB_OK | MB_ICONERROR);
        profiler.Shutdown();
        DestroyWindow();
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
        renderer.Shutdown();
        profiler.Shutdown();
        DestroyWindow();
        return 1;
    }
    focused = glfwGetWindowAttrib(window, GLFW_FOCUSED) == GLFW_TRUE;
    if (testMode)
    {
        std::wstring error;
        skeletalTest = std::make_unique<test3d::Scene>();
        if (!skeletalTest->Initialize(error))
        {
            skeletalTest->Shutdown();
            renderer.Shutdown();
            profiler.Shutdown();
            MessageBoxW(nullptr, error.c_str(), L"3D 시험 초기화 실패", MB_OK | MB_ICONERROR);
            DestroyWindow();
            return 1;
        }
    }
    else
    {
        renderer.PrepareLevelAssets();
        firstLevel.Reset();
        if (!testMode)
        {
            firstLevel.PlayOpening();
        }
        firstLevel.InitializeRendering(legacyRendering, renderer);
        tutorial::GameAudio().Initialize();
        firstLevel.UpdateAudioMusic(0);
        monitor.Publish(firstLevel, focused, true);
    }
    ready = true;
    glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
    Resize(window, framebufferWidth, framebufferHeight);
    glfwSetFramebufferSizeCallback(window, Resize);
    glfwSetWindowRefreshCallback(window,
                                 [](GLFWwindow*)
                                 {
                                     Display();
                                 });
    glfwSetKeyCallback(window, Key);
    glfwSetCursorPosCallback(window, PointerMotion);
    glfwSetCursorEnterCallback(window, PointerEntry);
    glfwSetMouseButtonCallback(window, Mouse);
    glfwSetWindowFocusCallback(window, Focus);
    glfwSetInputMode(window, GLFW_LOCK_KEY_MODS, GLFW_TRUE);
    int major = 0, minor = 0, revision = 0;
    glfwGetVersion(&major, &minor, &revision);
    profiler.WorldEvent(
        "{\"event\":\"window_backend\",\"backend\":\"glfw\",\"version\":\"" + std::to_string(major) + "." +
        std::to_string(minor) + "." + std::to_string(revision) +
        "\",\"requested_swap_interval\":" + std::to_string(swapInterval) +
        ",\"world_interval_ms\":16,\"test_uncapped\":" + (testMode && swapInterval == 0 ? "true" : "false") +
        ",\"framebuffer_width\":" + std::to_string(framebufferWidth) +
        ",\"framebuffer_height\":" + std::to_string(framebufferHeight) + "}");
    profiler.FinishStartup();
    previous = Clock::now();
    auto nextFrame = previous + WorldInterval;
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        if (!testMode && firstLevel.WantsExit())
        {
            glfwSetWindowShouldClose(window, GLFW_TRUE);
        }
        if (glfwWindowShouldClose(window))
        {
            break;
        }
        bool hidden =
            framebufferWidth <= 0 || framebufferHeight <= 0 || glfwGetWindowAttrib(window, GLFW_ICONIFIED);
        if (hidden && testMode)
        {
            ClearInput();
            previous = Clock::now();
            glfwWaitEventsTimeout(.05);
            continue;
        }
        auto now = Clock::now();
        if (!testMode && now < nextFrame)
        {
            glfwWaitEventsTimeout(std::chrono::duration<double>(nextFrame - now).count());
            continue;
        }
        Tick();
        if (!testMode)
        {
            tutorial::GameAudio().EndFrame();
        }
        // The old timer scheduled 16ms after Update, before Present; retain that ordering.
        nextFrame = Clock::now() + WorldInterval;
        if (hidden)
        {
            continue; // minimized: the world keeps simulating, nothing to draw
        }
        Display();
        if (testMode && !focused)
        {
            glfwWaitEventsTimeout(.016);
        }
    }
    Close();
    DestroyWindow();
    return 0;
}
