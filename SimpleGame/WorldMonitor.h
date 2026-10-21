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

    private:
        std::chrono::steady_clock::time_point nextPublish{};
        std::uint64_t sequence = 0;
    };
} // namespace tutorial
