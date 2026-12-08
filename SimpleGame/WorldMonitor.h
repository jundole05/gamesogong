#pragma once

#include <chrono>
#include <cstdint>
#include <string>

namespace tutorial
{
    class FirstLevel;

    // Transport adapter only. Neither the simulation nor JSON schema depends on HTTP.
    class WorldMonitor
    {
    public:
        void Publish(const FirstLevel& level, bool focused, bool force = false, bool running = true);
        // Starts monitoring/serve.py next to the executable and opens it in the browser, once per run.
        // The server lives in a job object, so it closes together with the game.
        // Called every frame in the main game: the first call launches, later calls watch the launch.
        void OpenViewer();
        // True once if no Python could run the monitor server (the game then tells the player).
        bool TakeViewerFailure();
        ~WorldMonitor();

    private:
        bool viewerOpened = false;
        bool viewerFailed = false;
        void* viewerJob = nullptr;
        // A launched interpreter that may still fail at start (for example the Microsoft Store
        // "python" alias without a real Python): watched for a few seconds, then released.
        void* viewerProcess = nullptr;
        int viewerInterpreter = -1;
        std::chrono::steady_clock::time_point viewerLaunched{};
        void LaunchViewer(int firstInterpreter);
        void WatchViewer();
        std::chrono::steady_clock::time_point nextPublish{};
        std::uint64_t sequence = 0;
    };
} // namespace tutorial
