#pragma once

namespace tutorial::build
{
    // Developer tools: debug teleport keys (1-5 villages, Shift+1-4 regions), the browser world
    // monitor (world-state.json + auto-opened viewer) and performance logs written by default.
    // main keeps them on; the release branch only flips this to false for the shipped game.
    // With it off, performance logs can still be turned on with ERMARIN_PROFILE=1.
    constexpr bool DevTools = false;
} // namespace tutorial::build
