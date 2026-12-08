#include "stdafx.h"
#include "PerformanceProfiler.h"
#include "BuildOptions.h"
#include <windows.h>
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <string>

namespace tutorial
{
    namespace
    {
        const char* StageNames[] = {"cpu_update",
                                    "cpu_render",
                                    "cpu_terrain",
                                    "cpu_world",
                                    "cpu_ui",
                                    "cpu_depth_sort",
                                    "cpu_navigation",
                                    "cpu_enemy_ai",
                                    "cpu_map_generation",
                                    "cpu_cache_io",
                                    "cpu_model_generation",
                                    "cpu_text_rasterize",
                                    "cpu_queue_submit",
                                    "cpu_postprocess",
                                    "cpu_present",
                                    "cpu_static_geometry",
                                    "cpu_collision_movement",
                                    "cpu_text_layout",
                                    "cpu_texture_upload",
                                    "cpu_npc_simulation",
                                    "cpu_world_events",
                                    "cpu_monitoring_publish",
                                    "cpu_skeletal_animation",
                                    "cpu_skeletal_render",
                                    "cpu_wolf_pose",
                                    "cpu_npc_pose",
                                    "cpu_occluder_test",
                                    "cpu_village_pine_buildings",
                                    "cpu_village_amber_buildings",
                                    "cpu_village_mist_buildings",
                                    "cpu_village_ember_buildings"};
        const char* CounterNames[] = {"draw_calls",
                                      "world_draw_calls",
                                      "post_draw_calls",
                                      "ui_draw_calls",
                                      "queue_batches",
                                      "texture_binds",
                                      "uploaded_bytes",
                                      "buffer_uploads",
                                      "submitted_vertices",
                                      "actor_render_attempts",
                                      "actor_culled_attempts",
                                      "actor_hidden_attempts",
                                      "text_cache_hits",
                                      "text_cache_misses",
                                      "text_cache_resets",
                                      "model_cache_hits",
                                      "model_cache_misses",
                                      "disk_cache_hits",
                                      "disk_cache_misses",
                                      "disk_cache_write_failures",
                                      "static_cache_hits",
                                      "static_cache_rebuilds",
                                      "gpu_query_skipped",
                                      "gpu_query_pending",
                                      "updates",
                                      "input_events",
                                      "collision_tests",
                                      "texture_upload_bytes",
                                      "texture_uploads",
                                      "atlas_allocation_failures",
                                      "draw_subcommands",
                                      "terrain_ranges_tested",
                                      "terrain_ranges_culled",
                                      "navigation_requests",
                                      "navigation_expanded_nodes",
                                      "news_deliveries",
                                      "resident_decisions",
                                      "world_submitted_triangles",
                                      "world_mesh_draw_calls",
                                      "world_billboard_triangles",
                                      "world_billboard_sprites",
                                      "world_wolf_instances",
                                      "world_tree_instances",
                                      "world_rock_instances",
                                      "world_grass_instances",
                                      "world_soil_instances",
                                      "world_house_instances",
                                      "world_ground_instances",
                                      "world_bridge_instances",
                                      "world_camp_instances",
                                      "world_loot_instances",
                                      "world_shore_instances",
                                      "world_markers_instances",
                                      "world_lanterns_instances",
                                      "world_conifers_instances",
                                      "world_npc_instances",
                                      "world_village_props_instances",
                                      "world_field_props_instances",
                                      "world_wolf_draws",
                                      "world_tree_draws",
                                      "world_rock_draws",
                                      "world_grass_draws",
                                      "world_soil_draws",
                                      "world_house_draws",
                                      "world_ground_draws",
                                      "world_bridge_draws",
                                      "world_camp_draws",
                                      "world_loot_draws",
                                      "world_shore_draws",
                                      "world_markers_draws",
                                      "world_lanterns_draws",
                                      "world_conifers_draws",
                                      "world_npc_draws",
                                      "world_village_props_draws",
                                      "world_field_props_draws",
                                      "world_wolf_triangles",
                                      "world_tree_triangles",
                                      "world_rock_triangles",
                                      "world_grass_triangles",
                                      "world_soil_triangles",
                                      "world_house_triangles",
                                      "world_ground_triangles",
                                      "world_bridge_triangles",
                                      "world_camp_triangles",
                                      "world_loot_triangles",
                                      "world_shore_triangles",
                                      "world_markers_triangles",
                                      "world_lanterns_triangles",
                                      "world_conifers_triangles",
                                      "world_npc_triangles",
                                      "world_village_props_triangles",
                                      "world_field_props_triangles",
                                      "occluders_faded",
                                      "world_npc_pose_updates"};

        double Percentile(std::vector<double> samples, double percentile)
        {
            if (samples.empty())
            {
                return 0;
            }
            std::sort(samples.begin(), samples.end());
            return samples[static_cast<std::size_t>((samples.size() - 1) * percentile)];
        }
    } // namespace

    void PerformanceProfiler::WorldResource(int category,
                                            std::uint64_t instances,
                                            std::uint64_t draws,
                                            std::uint64_t triangles)
    {
        if (category < 0 ||
            category >= int(PerfCounter::FieldPropsInstances) - int(PerfCounter::WolfInstances) + 1)
        {
            return;
        }
        Count(static_cast<PerfCounter>(int(PerfCounter::WolfInstances) + category), instances);
        Count(static_cast<PerfCounter>(int(PerfCounter::WolfDraws) + category), draws);
        Count(static_cast<PerfCounter>(int(PerfCounter::WolfTriangles) + category), triangles);
    }

    PerformanceProfiler& PerformanceProfiler::Get()
    {
        static PerformanceProfiler profiler;
        return profiler;
    }

    void PerformanceProfiler::WorldEvent(const std::string& record)
    {
        if (enabled)
        {
            WriteLine(record);
        }
    }

    void PerformanceProfiler::Initialize(const char* mode)
    {
        static_assert(sizeof(StageNames) / sizeof(*StageNames) == StageCount, "Stage names mismatch");
        static_assert(sizeof(CounterNames) / sizeof(*CounterNames) == CounterCount, "Counter names mismatch");
        wchar_t setting[8] = {};
        GetEnvironmentVariableW(L"ERMARIN_PROFILE", setting, 8);
        // Developer builds log unless ERMARIN_PROFILE=0; the shipped game only with ERMARIN_PROFILE=1.
        enabled = build::DevTools ? setting[0] != L'0' : setting[0] == L'1';
        if (!enabled)
        {
            return;
        }
        wchar_t executable[32768] = {};
        DWORD size = GetModuleFileNameW(nullptr, executable, 32768);
        if (size > 0 && size < 32768)
        {
            std::wstring path(executable, size);
            path = path.substr(0, path.find_last_of(L"\\/")) + L"\\performance-logs";
            CreateDirectoryW(path.c_str(), nullptr);
            SYSTEMTIME now{};
            GetSystemTime(&now);
            path += L"\\profile-" + std::to_wstring(now.wYear) + L"-" + std::to_wstring(now.wMonth) + L"-" +
                    std::to_wstring(now.wDay) + L"-" + std::to_wstring(now.wHour) + L"-" +
                    std::to_wstring(now.wMinute) + L"-" + std::to_wstring(now.wSecond) + L"-" +
                    std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(now.wMilliseconds);
            logBasePath = path;
            path += L"-0.jsonl";
            output.open(path.c_str(), std::ios::out | std::ios::app);
        }
        std::ostringstream header;
        header << "{\"event\":\"profile_session\",\"schema_version\":1,\"mode\":\"" << mode
               << "\",\"build\":\""
#ifdef _DEBUG
               << "debug"
#else
               << "release"
#endif
               << "\",\"cpu_scope_semantics\":\"inclusive\",\"gpu_timing\":\""
               << (std::string(mode) == "skeletal_3d_test" ? "async_elapsed_scene_queries"
                                                           : "async_timestamp_queries")
               << "\","
               << "\"file_logging\":" << (output.is_open() ? "true" : "false") << "}";
        sessionMetadata = header.str();
        WriteLine(sessionMetadata);
        windowStart = Clock::now();
    }

    bool PerformanceProfiler::Enabled() const
    {
        return enabled;
    }

    bool PerformanceProfiler::FileLogging() const
    {
        return enabled && output.is_open() && output.good();
    }

    void PerformanceProfiler::FinishStartup()
    {
        if (!enabled)
        {
            return;
        }
        std::ostringstream line;
        line << std::fixed << std::setprecision(3)
             << "{\"event\":\"startup_cost\",\"schema_version\":1,\"cpu_ms\":{";
        for (std::size_t i = 0; i < StageCount; ++i)
        {
            if (i)
            {
                line << ',';
            }
            line << '"' << StageNames[i] << "\":" << currentTimes[i];
        }
        line << "},\"counters\":{";
        for (std::size_t i = 0; i < CounterCount; ++i)
        {
            if (i)
            {
                line << ',';
            }
            line << '"' << CounterNames[i] << "\":" << currentCounts[i];
        }
        line << "}}";
        WriteLine(line.str());
        currentTimes.fill(0);
        currentCounts.fill(0);
        windowStart = Clock::now();
    }

    void PerformanceProfiler::BeginFrame()
    {
        if (!enabled)
        {
            return;
        }
        frameStart = Clock::now();
        ++frameId;
    }

    void PerformanceProfiler::EndFrame()
    {
        if (!enabled)
        {
            return;
        }
        auto now = Clock::now();
        // First interval has no preceding presentation; exclude startup/loading from FPS.
        double interval = previousStart == Clock::time_point{}
                              ? std::chrono::duration<double, std::milli>(now - frameStart).count()
                              : std::chrono::duration<double, std::milli>(now - previousStart).count();
        previousStart = now;
        if (frames == 0)
        {
            windowStart = frameStart;
        }
        ++frames;
        frameTimes.push_back(interval);
        for (std::size_t i = 0; i < StageCount; ++i)
        {
            timeSums[i] += currentTimes[i];
            timeSamples[i].push_back(currentTimes[i]);
        }
        for (std::size_t i = 0; i < CounterCount; ++i)
        {
            countSums[i] += currentCounts[i];
            countMax[i] = (std::max)(countMax[i], currentCounts[i]);
        }
        if (interval >= worstFrameMs)
        {
            worstFrameMs = interval;
            worstFrame = frameId;
            worstTimes = currentTimes;
            worstCounts = currentCounts;
        }
        currentTimes.fill(0);
        currentCounts.fill(0);
        double seconds = std::chrono::duration<double>(now - windowStart).count();
        if (seconds >= 1 || frames >= 4096)
        {
            Report(seconds);
        }
    }

    void PerformanceProfiler::AddTime(PerfStage stage, double milliseconds)
    {
        if (enabled)
        {
            currentTimes[static_cast<std::size_t>(stage)] += milliseconds;
        }
    }

    void PerformanceProfiler::Count(PerfCounter counter, std::uint64_t amount)
    {
        if (enabled)
        {
            currentCounts[static_cast<std::size_t>(counter)] += amount;
        }
    }

    void PerformanceProfiler::GPUResult(std::uint64_t frame, double world, double post, double ui)
    {
        if (!enabled)
        {
            return;
        }
        gpuSums[0] += world;
        gpuSums[1] += post;
        gpuSums[2] += ui;
        gpuTotals.push_back(world + post + ui);
        gpuLastFrame = frame;
        gpuMaxLag = (std::max)(gpuMaxLag, frameId - frame);
    }

    void PerformanceProfiler::SetResources(std::uint64_t textures, std::uint64_t buffers, std::size_t labels)
    {
        textureBytes = textures;
        bufferBytes = buffers;
        textEntries = labels;
    }

    std::uint64_t PerformanceProfiler::FrameId() const
    {
        return frameId;
    }

    void PerformanceProfiler::Report(double seconds)
    {
        if (!frames)
        {
            return;
        }
        auto writeStart = Clock::now();
        double totalMs = 0;
        for (double value : frameTimes)
        {
            totalMs += value;
        }
        std::ostringstream line;
        line << std::fixed << std::setprecision(3)
             << "{\"event\":\"performance_window\",\"schema_version\":1,\"frame_end\":" << frameId
             << ",\"frames\":" << frames << ",\"window_seconds\":" << seconds
             << ",\"fps\":" << (totalMs > 0 ? frames * 1000.0 / totalMs : 0)
             << ",\"frame_ms\":{\"mean\":" << totalMs / frames << ",\"p95\":" << Percentile(frameTimes, .95)
             << ",\"max\":" << worstFrameMs << "}"
             << ",\"cpu_ms_per_frame\":{";
        for (std::size_t i = 0; i < StageCount; ++i)
        {
            if (i)
            {
                line << ',';
            }
            line << '"' << StageNames[i] << "\":{\"mean\":" << timeSums[i] / frames
                 << ",\"p95\":" << Percentile(timeSamples[i], .95) << '}';
        }
        line << "},\"counters_per_frame\":{";
        for (std::size_t i = 0; i < CounterCount; ++i)
        {
            if (i)
            {
                line << ',';
            }
            line << '"' << CounterNames[i] << "\":{\"mean\":" << double(countSums[i]) / frames
                 << ",\"max\":" << countMax[i] << '}';
        }
        line << "},\"gpu\":{\"samples\":" << gpuTotals.size() << ",\"last_sample_frame\":" << gpuLastFrame
             << ",\"max_lag_frames\":" << gpuMaxLag << ",\"world_ms_mean\":";
        if (gpuTotals.empty())
        {
            line << "null,\"post_ms_mean\":null,\"ui_ms_mean\":null,\"total_ms_p95\":null";
        }
        else
        {
            line << gpuSums[0] / gpuTotals.size() << ",\"post_ms_mean\":" << gpuSums[1] / gpuTotals.size()
                 << ",\"ui_ms_mean\":" << gpuSums[2] / gpuTotals.size()
                 << ",\"total_ms_p95\":" << Percentile(gpuTotals, .95);
        }
        line << "},\"resources\":{\"estimated_owned_texture_bytes\":" << textureBytes
             << ",\"owned_vertex_buffer_bytes\":" << bufferBytes << ",\"text_cache_entries\":" << textEntries
             << "},\"worst_interval_frame\":{\"frame_id\":" << worstFrame
             << ",\"interval_ms\":" << worstFrameMs << ",\"cpu_ms\":{";
        for (std::size_t i = 0; i < StageCount; ++i)
        {
            if (i)
            {
                line << ',';
            }
            line << '"' << StageNames[i] << "\":" << worstTimes[i];
        }
        line << "},\"draw_calls\":" << worstCounts[static_cast<std::size_t>(PerfCounter::DrawCalls)]
             << "},\"previous_log_write_ms\":" << previousLogWriteMs << '}';
        WriteLine(line.str());
        frames = 0;
        worstFrameMs = 0;
        timeSums.fill(0);
        countSums.fill(0);
        countMax.fill(0);
        frameTimes.clear();
        for (auto& samples : timeSamples)
        {
            samples.clear();
        }
        gpuSums.fill(0);
        gpuTotals.clear();
        gpuMaxLag = 0;
        previousLogWriteMs = std::chrono::duration<double, std::milli>(Clock::now() - writeStart).count();
    }

    void PerformanceProfiler::WriteLine(const std::string& line)
    {
        // Bound disk use to four 16 MiB files for this session. Earlier windows are overwritten on rotation.
        if (output && output.tellp() >= std::streamoff(16 * 1024 * 1024))
        {
            output.close();
            logPart = (logPart + 1) % 4;
            output.open((logBasePath + L"-" + std::to_wstring(logPart) + L".jsonl").c_str(),
                        std::ios::out | std::ios::trunc);
            if (output)
            {
                output << sessionMetadata << '\n';
                if (!rendererMetadata.empty())
                {
                    output << rendererMetadata << '\n';
                }
            }
        }
        if (output)
        {
            output << line << '\n';
            output.flush();
        }
    }

    void PerformanceProfiler::RendererInfo(const char* vendor,
                                           const char* renderer,
                                           const char* version,
                                           bool bloom,
                                           int iterations,
                                           bool gpuTimestamps)
    {
        if (!enabled)
        {
            return;
        }
        std::ostringstream line;
        line << "{\"event\":\"renderer_configuration\",\"schema_version\":1,\"vendor\":"
             << std::quoted(vendor ? vendor : "unknown")
             << ",\"renderer\":" << std::quoted(renderer ? renderer : "unknown")
             << ",\"opengl_version\":" << std::quoted(version ? version : "unknown")
             << ",\"logical_resolution\":[1280,720],\"bloom_resolution\":[640,360],\"bloom_enabled\":"
             << (bloom ? "true" : "false") << ",\"bloom_iterations\":" << iterations
             << ",\"gpu_timestamp_supported\":" << (gpuTimestamps ? "true" : "false")
             << ",\"queue_order\":\"stable\",\"atlas_enabled\":true,\"static_terrain_enabled\":true}";
        rendererMetadata = line.str();
        WriteLine(rendererMetadata);
    }

    void PerformanceProfiler::Shutdown()
    {
        if (!enabled)
        {
            return;
        }
        Report(std::chrono::duration<double>(Clock::now() - windowStart).count());
        output.close();
        enabled = false;
    }

    ProfileScope::ProfileScope(PerfStage stage) : stage(stage), enabled(PerformanceProfiler::Get().Enabled())
    {
        if (enabled)
        {
            start = PerformanceProfiler::Clock::now();
        }
    }

    ProfileScope::~ProfileScope()
    {
        if (enabled)
        {
            PerformanceProfiler::Get().AddTime(
                stage,
                std::chrono::duration<double, std::milli>(PerformanceProfiler::Clock::now() - start).count());
        }
    }
} // namespace tutorial
