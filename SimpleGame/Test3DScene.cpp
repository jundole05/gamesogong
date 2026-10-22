#include "Test3DScene.h"
#include "Test3DShaders.h"
#include "TutorialRenderer.h"
#include "PerformanceProfiler.h"
#include <windows.h>
#include <cctype>
#include <cstddef>
#include <iomanip>
#include <sstream>

namespace test3d
{
    namespace
    {
        std::wstring Wide(const std::string& text)
        {
            int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), int(text.size()), nullptr, 0);
            std::wstring result(size, L'\0');
            if (size)
            {
                MultiByteToWideChar(CP_UTF8, 0, text.data(), int(text.size()), &result[0], size);
            }
            return result;
        }

        std::string Quote(const std::string& text)
        {
            std::ostringstream out;
            out << '"';
            for (unsigned char c : text)
            {
                if (c == '"' || c == '\\')
                {
                    out << '\\' << char(c);
                }
                else if (c < 32)
                {
                    out << "\\u" << std::hex << std::setw(4) << std::setfill('0') << int(c) << std::dec;
                }
                else
                {
                    out << char(c);
                }
            }
            out << '"';
            return out.str();
        }

        std::string Utf8(const std::wstring& text)
        {
            int size =
                WideCharToMultiByte(CP_UTF8, 0, text.data(), int(text.size()), nullptr, 0, nullptr, nullptr);
            std::string result(size, '\0');
            if (size)
            {
                WideCharToMultiByte(CP_UTF8,
                                    0,
                                    text.data(),
                                    int(text.size()),
                                    &result[0],
                                    size,
                                    nullptr,
                                    nullptr);
            }
            return result;
        }

        std::wstring FindModel()
        {
            const wchar_t* relative =
                L"Resources\\Characters\\Human\\Animations\\Locomotion_v001\\hum_adult_walk_run_test_v001.glb";
            wchar_t executable[32768]{}, current[32768]{};
            DWORD length = GetModuleFileNameW(nullptr, executable, 32768);
            if (length == 0 || length >= 32768)
            {
                return relative;
            }
            std::wstring directory(executable, length);
            directory.resize(directory.find_last_of(L"\\/"));
            for (int i = 0; i < 7; ++i)
            {
                std::wstring candidate = directory + L"\\" + relative;
                DWORD attributes = GetFileAttributesW(candidate.c_str());
                if (attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY))
                {
                    return candidate;
                }
                auto slash = directory.find_last_of(L"\\/");
                if (slash == std::wstring::npos)
                {
                    break;
                }
                directory.resize(slash);
            }
            DWORD cwdLength = GetCurrentDirectoryW(32768, current);
            return cwdLength > 0 && cwdLength < 32768 ? std::wstring(current, cwdLength) + L"\\" + relative
                                                      : relative;
        }

        GLuint Compile(GLenum kind, const char* source)
        {
            GLuint shader = glCreateShader(kind);
            glShaderSource(shader, 1, &source, nullptr);
            glCompileShader(shader);
            GLint ok = 0;
            glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
            if (!ok)
            {
                char message[4096]{};
                glGetShaderInfoLog(shader, 4096, nullptr, message);
                OutputDebugStringA(message);
                glDeleteShader(shader);
                return 0;
            }
            return shader;
        }

        const char* PartIds[] = {"whole_body", "shoulder", "arm", "pelvis", "knee", "sole", "clothing"};
        const wchar_t* PartNames[] = {L"전체", L"어깨", L"팔", L"골반", L"무릎", L"발바닥", L"의복"};
#ifdef _DEBUG
        const char* BuildConfiguration = "Debug";
#else
        const char* BuildConfiguration = "Release";
#endif
#ifdef _WIN64
        const char* Architecture = "x64";
#else
        const char* Architecture = "x86";
#endif
    } // namespace

    Scene::GpuPrimitive Scene::Upload(const std::vector<SkinVertex>& vertices,
                                      const std::vector<std::uint32_t>& indices)
    {
        GpuPrimitive gpu;
        gpuBufferBytes += vertices.size() * sizeof(SkinVertex) + indices.size() * sizeof(std::uint32_t);
        gpu.count = GLsizei(indices.size());
        glGenVertexArrays(1, &gpu.vao);
        glGenBuffers(1, &gpu.vbo);
        glGenBuffers(1, &gpu.ebo);
        glBindVertexArray(gpu.vao);
        glBindBuffer(GL_ARRAY_BUFFER, gpu.vbo);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(SkinVertex), vertices.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu.ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                     indices.size() * sizeof(std::uint32_t),
                     indices.data(),
                     GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        glEnableVertexAttribArray(2);
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(0,
                              3,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(SkinVertex),
                              reinterpret_cast<void*>(offsetof(SkinVertex, position)));
        glVertexAttribPointer(1,
                              3,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(SkinVertex),
                              reinterpret_cast<void*>(offsetof(SkinVertex, normal)));
        glVertexAttribIPointer(2,
                               4,
                               GL_UNSIGNED_INT,
                               sizeof(SkinVertex),
                               reinterpret_cast<void*>(offsetof(SkinVertex, joints)));
        glVertexAttribPointer(3,
                              4,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(SkinVertex),
                              reinterpret_cast<void*>(offsetof(SkinVertex, weights)));
        return gpu;
    }

    bool Scene::Initialize(std::wstring& error)
    {
        modelPath = FindModel();
        if (!asset.Load(modelPath, error))
        {
            return false;
        }
        GLint uniformBudget = 0, depthBits = 0;
        glGetIntegerv(GL_MAX_VERTEX_UNIFORM_COMPONENTS, &uniformBudget);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER,
                                              GL_DEPTH,
                                              GL_FRAMEBUFFER_ATTACHMENT_DEPTH_SIZE,
                                              &depthBits);
        if (uniformBudget < MaxJoints * 16 + 49 || depthBits < 16)
        {
            error = L"3D 시험에 필요한 관절 유니폼 공간 또는 깊이 버퍼가 부족합니다.";
            return false;
        }
        gpuRaw = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
        gpuName = Wide(gpuRaw);
        GLuint vertex = Compile(GL_VERTEX_SHADER, VertexShader),
               fragment = Compile(GL_FRAGMENT_SHADER, FragmentShader);
        if (!vertex || !fragment)
        {
            if (vertex)
            {
                glDeleteShader(vertex);
            }
            if (fragment)
            {
                glDeleteShader(fragment);
            }
            error = L"3D 시험 셰이더 컴파일에 실패했습니다. Visual Studio 출력 창을 확인하세요.";
            return false;
        }
        program = glCreateProgram();
        glAttachShader(program, vertex);
        glAttachShader(program, fragment);
        glLinkProgram(program);
        glDeleteShader(vertex);
        glDeleteShader(fragment);
        GLint linked = 0;
        glGetProgramiv(program, GL_LINK_STATUS, &linked);
        if (!linked)
        {
            char message[4096]{};
            glGetProgramInfoLog(program, 4096, nullptr, message);
            OutputDebugStringA(message);
            error = L"3D 시험 셰이더 연결에 실패했습니다. Visual Studio 출력 창을 확인하세요.";
            return false;
        }
        uniforms.vp = glGetUniformLocation(program, "viewProjection");
        uniforms.instance = glGetUniformLocation(program, "instanceTransform");
        uniforms.mesh = glGetUniformLocation(program, "meshTransform");
        uniforms.joints = glGetUniformLocation(program, "jointMatrices[0]");
        uniforms.skinned = glGetUniformLocation(program, "skinned");
        uniforms.color = glGetUniformLocation(program, "baseColor");
        uniforms.roughness = glGetUniformLocation(program, "roughness");
        uniforms.metallic = glGetUniformLocation(program, "metallic");
        uniforms.eye = glGetUniformLocation(program, "eye");
        uniforms.floor = glGetUniformLocation(program, "ground");
        for (const auto& primitive : asset.primitives)
        {
            geometry.push_back(Upload(primitive.vertices, primitive.indices));
        }
        std::vector<SkinVertex> floorVertices(4);
        floorVertices[0].position = {-100, 0, -100};
        floorVertices[1].position = {-100, 0, 100};
        floorVertices[2].position = {100, 0, 100};
        floorVertices[3].position = {100, 0, -100};
        for (auto& vertexData : floorVertices)
        {
            vertexData.normal = {0, 1, 0};
        }
        ground = Upload(floorVertices, {0, 1, 2, 0, 2, 3});
        if (glGetError() != GL_NO_ERROR)
        {
            error = L"3D 시험 지오메트리의 GPU 업로드에 실패했습니다.";
            return false;
        }
        GLint bits = 0;
        glGetQueryiv(GL_TIME_ELAPSED, GL_QUERY_COUNTER_BITS, &bits);
        if (bits > 0)
        {
            for (auto& query : queries)
            {
                glGenQueries(1, &query.id);
            }
        }
        from = to = asset.walk;
        for (auto& actor : characters)
        {
            actor.SetName(L"3D 시험 캐릭터");
        }
        SetCount(1);
        RecordSettings("test3d_initialized");
        return true;
    }

    void Scene::Delete(GpuPrimitive& gpu)
    {
        glDeleteBuffers(1, &gpu.vbo);
        glDeleteBuffers(1, &gpu.ebo);
        glDeleteVertexArrays(1, &gpu.vao);
        gpu = {};
    }

    void Scene::Shutdown()
    {
        for (auto& gpu : geometry)
        {
            Delete(gpu);
        }
        geometry.clear();
        Delete(ground);
        gpuBufferBytes = 0;
        for (auto& query : queries)
        {
            if (query.id)
            {
                glDeleteQueries(1, &query.id);
            }
            query = {};
        }
        if (program)
        {
            glDeleteProgram(program);
        }
        program = 0;
    }

    void Scene::Resize(int width, int height)
    {
        float scale = (std::min)((std::max)(width, 1) / 1280.f, (std::max)(height, 1) / 720.f);
        viewW = (std::max)(1, int(1280 * scale));
        viewH = (std::max)(1, int(720 * scale));
        viewX = (width - viewW) / 2;
        viewY = (height - viewH) / 2;
        if (from >= 0)
        {
            ResetMeasurement();
        }
    }

    void Scene::ClearInput()
    {
        for (bool& key : keys)
        {
            key = false;
        }
        if (focused)
        {
            focused = false;
            ResetMeasurement();
        }
        movementSpeed = 0;
    }

    void Scene::SetCount(int number)
    {
        count = number;
        qcActor = (std::min)(qcActor, count - 1);
        zoom = count == 1 ? 4.5f : count == 20 ? 5.5f : 7.f;
        for (int i = 0; i < 40; ++i)
        {
            characters[i].SetVisible(i < count);
            characters[i].SetActive(i < count);
        }
        ResetMeasurement();
    }

    void Scene::SelectClip(int clip)
    {
        if (clip == to)
        {
            return;
        }
        // Ignore a repeated transition until its 0.2s blend finishes; never reset cycle phase.
        bool frozen = paused || bind || (!inPlace && !keys['w'] && !keys['a'] && !keys['s'] && !keys['d']);
        if (blend < 1 && !frozen)
        {
            return;
        }
        from = frozen ? clip : to;
        to = clip;
        blend = frozen ? 1.f : 0.f;
        ResetMeasurement();
    }

    void Scene::KeyDown(unsigned char key)
    {
        key = static_cast<unsigned char>(std::tolower(key));
        keys[key] = true;
        switch (key)
        {
        case '1':
            SelectClip(asset.walk);
            return;
        case '2':
            SelectClip(asset.run);
            return;
        case '3':
            SetCount(1);
            return;
        case '4':
            SetCount(20);
            return;
        case '5':
            SetCount(40);
            return;
        case 't':
            inPlace = !inPlace;
            break;
        case ' ':
            paused = !paused;
            break;
        case 'b':
            bind = !bind;
            break;
        case '+':
        case '=':
            multiplier = (std::min)(2.f, multiplier + .25f);
            break;
        case '-':
            multiplier = (std::max)(.25f, multiplier - .25f);
            break;
        case '0':
            multiplier = 1;
            break;
        case 'z':
            zoom = (std::max)(1.5f, zoom - .5f);
            break;
        case 'x':
            zoom = (std::min)(18.f, zoom + .5f);
            break;
        case 'q':
            cameraAngle -= Pi / 12;
            break;
        case 'e':
            cameraAngle += Pi / 12;
            break;
        case 'r':
            phase = 0;
            position = {};
            yaw = Pi;
            cameraAngle = Pi / 4;
            break;
        case ',':
        case '.':
        case '<':
        case '>':
            if (paused)
            {
                float fps = key == '<' || key == '>' ? 60.f : 30.f;
                phase = std::fmod(
                    phase + (key == '.' || key == '>' ? 1.f : -1.f) / (fps * asset.clips[to].duration) + 1,
                    1.f);
            }
            return;
        case 'k':
            qcPart = (qcPart + 1) % 7;
            return;
        case 'c':
            qcActor = (qcActor + 1) % count;
            return;
        case 'f':
            RecordQC();
            return;
        default:
            return;
        }
        ResetMeasurement();
    }

    void Scene::KeyUp(unsigned char key)
    {
        keys[static_cast<unsigned char>(std::tolower(key))] = false;
    }

    void Scene::Update(float dt)
    {
        if (!focused)
        {
            focused = true;
            ResetMeasurement();
        }
        noticeTime = (std::max)(0.f, noticeTime - dt);
        float sx = float(keys['d']) - float(keys['a']), forward = float(keys['w']) - float(keys['s']);
        Vec3 right{std::cos(cameraAngle), 0, -std::sin(cameraAngle)};
        Vec3 ahead{-std::sin(cameraAngle), 0, -std::cos(cameraAngle)};
        Vec3 direction = Normalize(right * sx + ahead * forward);
        bool input = Dot(direction, direction) > .1f;
        if (input && !paused && !bind)
        {
            float goal = std::atan2(-direction.x, -direction.z);
            float difference = std::remainder(goal - yaw, 2 * Pi);
            yaw += difference * (1 - std::exp(-12 * dt));
        }
        movementSpeed = 0;
        if (paused || bind || (!inPlace && !input))
        {
            return;
        }
        if (blend < 1)
        {
            blend = (std::min)(1.f, blend + dt / .2f);
        }
        float a = from == asset.walk ? 1.15f : 3.f, b = to == asset.walk ? 1.15f : 3.f;
        float speed = (a * (1 - blend) + b * blend) * multiplier;
        float stride = (1 - blend) * a * asset.clips[from].duration + blend * b * asset.clips[to].duration;
        float cycleRate = speed / stride;
        phase = std::fmod(phase + dt * cycleRate, 1.f);
        if (!inPlace)
        {
            position = position + direction * (speed * dt);
            movementSpeed = speed;
        }
    }

    void Scene::ResetMeasurement()
    {
        ++generation;
        warmup = 30;
        intervals.clear();
        lastFrame = {};
        windowStart = Clock::now();
        animationSum = submissionSum = gpuSum = 0;
        gpuSamples = 0;
        lastGpuMs = -1;
        stats = L"설정 변경 · 30프레임 준비 후 측정";
        if (from >= 0)
        {
            RecordSettings("test3d_case_changed");
        }
    }

    void Scene::RecordSettings(const char* event)
    {
        std::ostringstream record;
        record.imbue(std::locale::classic());
        record << "{\"event\":" << Quote(event) << ",\"case_id\":" << generation
               << ",\"gpu_renderer\":" << Quote(gpuRaw) << ",\"asset_path\":" << Quote(Utf8(modelPath))
               << ",\"asset_bytes\":" << asset.sourceBytes
               << ",\"clip_start_seconds\":" << asset.clips[to].startTime
               << ",\"build_configuration\":" << Quote(BuildConfiguration)
               << ",\"architecture\":" << Quote(Architecture)
               << ",\"gpu_timer_available\":" << (queries[0].id ? "true" : "false")
               << ",\"character_count\":" << count << ",\"triangles_per_character\":" << asset.triangles
               << ",\"primitive_count\":" << asset.primitives.size() << ",\"render_width\":" << viewW
               << ",\"render_height\":" << viewH << ",\"clip\":" << Quote(asset.clips[to].name)
               << ",\"in_place\":" << (inPlace ? "true" : "false")
               << ",\"focused\":" << (focused ? "true" : "false")
               << ",\"paused\":" << (paused ? "true" : "false")
               << ",\"bind_pose\":" << (bind ? "true" : "false") << ",\"speed_multiplier\":" << multiplier
               << ",\"meters_per_world_unit\":1,\"blend_seconds\":0.2,\"camera_half_height\":" << zoom
               << ",\"camera_yaw_radians\":" << cameraAngle << ",\"phase_offsets\":true,\"frame_cap\":null}";
        tutorial::PerformanceProfiler::Get().WorldEvent(record.str());
    }

    void Scene::RecordQC()
    {
        if (!tutorial::PerformanceProfiler::Get().FileLogging())
        {
            notice =
                L"로그 기록이 꺼져 있거나 파일을 열 수 없습니다. 환경 변수와 실행 폴더 권한을 확인하세요.";
            noticeTime = 5;
            return;
        }
        float actorPhase = std::fmod(phase + qcActor * .618033989f, 1.f);
        std::ostringstream record;
        record.imbue(std::locale::classic());
        record << "{\"event\":\"test3d_qc_marker\",\"case_id\":" << generation
               << ",\"part\":" << Quote(PartIds[qcPart])
               << ",\"source_clip\":" << Quote(asset.clips[from].name)
               << ",\"target_clip\":" << Quote(asset.clips[to].name) << ",\"character_index\":" << qcActor
               << ",\"phase\":" << actorPhase
               << ",\"source_time_seconds\":" << actorPhase * asset.clips[from].duration
               << ",\"target_time_seconds\":" << actorPhase * asset.clips[to].duration
               << ",\"blend\":" << blend << ",\"source_glb_time_seconds\":"
               << asset.clips[from].startTime + actorPhase * asset.clips[from].duration
               << ",\"target_glb_time_seconds\":"
               << asset.clips[to].startTime + actorPhase * asset.clips[to].duration
               << ",\"source_blender_frame_30fps\":" << 1 + actorPhase * asset.clips[from].duration * 30
               << ",\"target_blender_frame_30fps\":" << 1 + actorPhase * asset.clips[to].duration * 30
               << ",\"bind_pose\":" << (bind ? "true" : "false") << '}';
        tutorial::PerformanceProfiler::Get().WorldEvent(record.str());
        notice = std::to_wstring(qcActor + 1) + L"번 " + PartNames[qcPart] +
                 L" · 관측 시점을 성능 로그에 기록했습니다.";
        noticeTime = 3;
    }

    void Scene::RecordFrame(Clock::time_point now)
    {
        if (warmup)
        {
            --warmup;
            lastFrame = now;
            windowStart = now;
            return;
        }
        if (lastFrame.time_since_epoch().count())
        {
            intervals.push_back(std::chrono::duration<double, std::milli>(now - lastFrame).count());
        }
        lastFrame = now;
        animationSum += animationMs;
        submissionSum += submissionMs;
        double seconds = std::chrono::duration<double>(now - windowStart).count();
        if (seconds < 1 || intervals.empty())
        {
            return;
        }
        std::vector<double> sorted = intervals;
        std::sort(sorted.begin(), sorted.end());
        double fps = intervals.size() / seconds, average = seconds * 1000 / intervals.size();
        double p95 = sorted[std::size_t((sorted.size() - 1) * .95)];
        double gpuMs = gpuSamples ? gpuSum / gpuSamples : -1;
        std::wostringstream label;
        label << std::fixed << std::setprecision(1) << L"FPS " << fps << L" · 프레임 " << average
              << L"ms · 95% " << p95 << L"ms";
        label << L" · GPU "
              << (gpuMs >= 0 ? std::to_wstring(int(gpuMs * 100) / 100.f) + L"ms" : L"측정 대기");
        stats = label.str();
        std::ostringstream record;
        record.imbue(std::locale::classic());
        record << "{\"event\":\"test3d_performance_window\",\"case_id\":" << generation << ",\"fps\":" << fps
               << ",\"frame_ms_mean\":" << average << ",\"frame_ms_p95\":" << p95
               << ",\"cpu_animation_ms\":" << animationSum / intervals.size()
               << ",\"cpu_submit_ms\":" << submissionSum / intervals.size()
               << ",\"gpu_scene_ms\":" << (gpuMs >= 0 ? std::to_string(gpuMs) : "null")
               << ",\"character_count\":" << count << ",\"visible_characters\":" << visibleCount
               << ",\"character_triangles\":" << visibleCount * asset.triangles
               << ",\"scene_draw_calls\":" << visibleCount * geometry.size() + 1
               << ",\"render_width\":" << viewW << ",\"render_height\":" << viewH
               << ",\"focused\":" << (focused ? "true" : "false") << '}';
        tutorial::PerformanceProfiler::Get().WorldEvent(record.str());
        intervals.clear();
        windowStart = now;
        animationSum = submissionSum = gpuSum = 0;
        gpuSamples = 0;
    }

    void Scene::Draw(tutorial::TutorialRenderer& overlay)
    {
        auto frameStart = Clock::now();
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glClearColor(.025f, .04f, .055f, 1);
        glClearDepth(1);
        glDepthMask(GL_TRUE);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glViewport(viewX, viewY, viewW, viewH);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDisable(GL_BLEND);
        glDisable(GL_FRAMEBUFFER_SRGB);
        Vec3 focus = position + Vec3(0, .8f, 0);
        Vec3 eye = focus + Vec3(std::sin(cameraAngle) * 18, 10, std::cos(cameraAngle) * 18);
        float aspect = float(viewW) / viewH;
        Mat4 vp = Orthographic(zoom, aspect, .1f, 160) * LookAt(eye, focus);
        visibleCount = 0;
        std::array<bool, 40> visible{};
        auto animationStart = Clock::now();
        {
            tutorial::ProfileScope scope(tutorial::PerfStage::SkeletalAnimation);
            int columns = count == 1 ? 1 : count == 20 ? 5 : 8;
            int rows = (count + columns - 1) / columns;
            for (int i = 0; i < count; ++i)
            {
                auto& actor = characters[i];
                actor.SetPosition({position.x + (i % columns - (columns - 1) * .5f) * 1.5f,
                                   position.z + (i / columns - (rows - 1) * .5f) * 1.5f});
                actor.SetRotation(yaw);
                if (!actor.IsVisible() || !actor.IsActive())
                {
                    continue;
                }
                Vec3 centre{actor.GetPosition().x, .9f, actor.GetPosition().y};
                float x = vp.m[0] * centre.x + vp.m[4] * centre.y + vp.m[8] * centre.z + vp.m[12];
                float y = vp.m[1] * centre.x + vp.m[5] * centre.y + vp.m[9] * centre.z + vp.m[13];
                if (std::abs(x) > 1 + 1.2f / (zoom * aspect) || std::abs(y) > 1 + 1.2f / zoom)
                {
                    continue;
                }
                visible[i] = true;
                ++visibleCount;
                if (bind)
                {
                    asset.BindPose(poses[i]);
                }
                else
                {
                    asset.Evaluate(std::fmod(phase + i * .618033989f, 1.f), from, to, blend, poses[i]);
                }
            }
        }
        animationMs = std::chrono::duration<double, std::milli>(Clock::now() - animationStart).count();
        for (auto& query : queries)
        {
            if (!query.pending)
            {
                continue;
            }
            GLint available = 0;
            glGetQueryObjectiv(query.id, GL_QUERY_RESULT_AVAILABLE, &available);
            if (!available)
            {
                continue;
            }
            GLuint64 elapsed = 0;
            glGetQueryObjectui64v(query.id, GL_QUERY_RESULT, &elapsed);
            query.pending = false;
            if (query.generation == generation && query.measured && warmup == 0)
            {
                lastGpuMs = elapsed / 1000000.0;
                gpuSum += lastGpuMs;
                ++gpuSamples;
            }
        }
        Query* activeQuery = nullptr;
        for (auto& query : queries)
        {
            if (query.id && !query.pending)
            {
                activeQuery = &query;
                break;
            }
        }
        if (activeQuery)
        {
            glBeginQuery(GL_TIME_ELAPSED, activeQuery->id);
        }
        auto submissionStart = Clock::now();
        {
            tutorial::ProfileScope scope(tutorial::PerfStage::SkeletalRender);
            glUseProgram(program);
            glUniformMatrix4fv(uniforms.vp, 1, GL_FALSE, vp.m);
            glUniform3f(uniforms.eye, eye.x, eye.y, eye.z);
            Mat4 identity, groundModel = TRS({position.x, 0, position.z}, {});
            glUniformMatrix4fv(uniforms.mesh, 1, GL_FALSE, identity.m);
            glUniformMatrix4fv(uniforms.instance, 1, GL_FALSE, groundModel.m);
            glUniform1i(uniforms.skinned, GL_FALSE);
            glUniform1i(uniforms.floor, GL_TRUE);
            glUniform4f(uniforms.color, .085f, .12f, .13f, 1);
            glUniform1f(uniforms.roughness, .95f);
            glUniform1f(uniforms.metallic, 0);
            glDisable(GL_CULL_FACE);
            auto draw = [&](const GpuPrimitive& gpu)
            {
                glBindVertexArray(gpu.vao);
                glDrawElements(GL_TRIANGLES, gpu.count, GL_UNSIGNED_INT, nullptr);
                auto& profiler = tutorial::PerformanceProfiler::Get();
                profiler.Count(tutorial::PerfCounter::DrawCalls);
                profiler.Count(tutorial::PerfCounter::WorldDrawCalls);
                profiler.Count(tutorial::PerfCounter::DrawSubcommands);
                profiler.Count(tutorial::PerfCounter::SubmittedVertices, gpu.count);
            };
            floorActor.SetPosition({position.x, position.z});
            if (floorActor.IsVisible() && floorActor.IsActive())
            {
                draw(ground);
            }
            glUniform1i(uniforms.skinned, GL_TRUE);
            glUniform1i(uniforms.floor, GL_FALSE);
            for (int i = 0; i < count; ++i)
            {
                if (!visible[i])
                {
                    continue;
                }
                const auto& actor = characters[i];
                Vec3 location{actor.GetPosition().x, 0, actor.GetPosition().y};
                Quat rotation{0, std::sin(actor.GetRotation() * .5f), 0, std::cos(actor.GetRotation() * .5f)};
                Mat4 instance = TRS(location, rotation, {actor.GetScale().x, 1, actor.GetScale().y});
                glUniformMatrix4fv(uniforms.instance, 1, GL_FALSE, instance.m);
                for (std::size_t p = 0; p < geometry.size(); ++p)
                {
                    const auto& primitive = asset.primitives[p];
                    const auto& skin = asset.skins[primitive.skin];
                    Mat4 inverseMesh;
                    const auto& global = poses[i].global;
                    if (!Inverse(global[primitive.node], inverseMesh))
                    {
                        continue;
                    }
                    std::array<Mat4, MaxJoints> matrices;
                    for (std::size_t j = 0; j < skin.joints.size(); ++j)
                    {
                        matrices[j] = inverseMesh * global[skin.joints[j]] * skin.inverseBind[j];
                    }
                    glUniformMatrix4fv(uniforms.mesh, 1, GL_FALSE, global[primitive.node].m);
                    glUniformMatrix4fv(uniforms.joints, GLsizei(skin.joints.size()), GL_FALSE, matrices[0].m);
                    glUniform4fv(uniforms.color, 1, primitive.color.data());
                    glUniform1f(uniforms.roughness, primitive.roughness);
                    glUniform1f(uniforms.metallic, primitive.metallic);
                    if (primitive.doubleSided)
                    {
                        glDisable(GL_CULL_FACE);
                    }
                    else
                    {
                        glEnable(GL_CULL_FACE);
                        glCullFace(GL_BACK);
                        glFrontFace(GL_CCW);
                    }
                    draw(geometry[p]);
                }
            }
        }
        submissionMs = std::chrono::duration<double, std::milli>(Clock::now() - submissionStart).count();
        if (activeQuery)
        {
            glEndQuery(GL_TIME_ELAPSED);
            activeQuery->pending = true;
            activeQuery->generation = generation;
            activeQuery->measured = warmup == 0;
        }
        glDisable(GL_CULL_FACE);
        glDisable(GL_DEPTH_TEST);
        RecordFrame(frameStart);
        overlay.BeginOverlay();
        Vec3 marker{characters[qcActor].GetPosition().x, 2.05f, characters[qcActor].GetPosition().y};
        float markerX = vp.m[0] * marker.x + vp.m[4] * marker.y + vp.m[8] * marker.z + vp.m[12];
        float markerY = vp.m[1] * marker.x + vp.m[5] * marker.y + vp.m[9] * marker.z + vp.m[13];
        if (visible[qcActor])
        {
            overlay.Text((markerX + 1) * 640,
                         (1 - markerY) * 360,
                         L"관측 " + std::to_wstring(qcActor + 1),
                         13,
                         tutorial::Color(0xffdf8b),
                         true);
        }
        overlay.Rect(16, 16, 1248, 137, tutorial::Color(0x0a1824, .92f));
        overlay.Text(30, 22, L"실시간 3D 스켈레탈 시험 · 기존 게임과 분리", 23, tutorial::Color(0xf0d89e));
        overlay.Text(30, 55, L"실제 GPU: " + gpuName, 17);
        overlay.Text(30, 81, stats, 17);
        std::wstring build =
#ifdef _DEBUG
            L"Debug";
#else
            L"Release";
#endif
        overlay.Text(30,
                     111,
                     build + L" · 렌더 " + std::to_wstring(viewW) + L"×" + std::to_wstring(viewH) +
                         L" · 가시 " + std::to_wstring(visibleCount) + L" / " + std::to_wstring(count) +
                         L"명 · 캐릭터 삼각형 " + std::to_wstring(visibleCount * asset.triangles) +
                         L" · 장면 드로우콜 " + std::to_wstring(visibleCount * geometry.size() + 1),
                     15);
        overlay.Rect(16, 512, 1248, 192, tutorial::Color(0x0a1824, .92f));
        overlay.Text(30,
                     521,
                     L"클립 " + Wide(asset.clips[to].name) + L" · 주기 " + std::to_wstring(int(phase * 100)) +
                         L"% · " +
                         (bind      ? L"바인드 자세"
                          : paused  ? L"일시정지"
                          : inPlace ? L"제자리 재생"
                                    : L"입력 이동 / 정지 시 자세 유지"),
                     19);
        overlay.Text(30,
                     553,
                     L"재생 배율 " + std::to_wstring(multiplier) + L" · 실제 이동 " +
                         std::to_wstring(movementSpeed) +
                         L"m/s · 바닥 격자 1m · 걷기 1.15m/s / 달리기 3.0m/s",
                     15);
        overlay.Text(30,
                     581,
                     L"1 걷기   2 달리기   3 한 명   4 스무 명   5 마흔 명   T 제자리/이동   WASD 이동·방향",
                     17);
        overlay.Text(
            30,
            610,
            L"Space 정지   ,/. 한 칸   </> 반 칸   +/- 배율   0 기본 배율   B 바인드   Z/X 확대·축소   Q/E 카메라",
            16);
        overlay.Text(30,
                     640,
                     L"R 위치·주기 초기화   K 관측 부위: " + std::wstring(PartNames[qcPart]) +
                         L"   C 관측 대상 " + std::to_wstring(qcActor + 1) + L"번   F 시점 기록   Esc 종료",
                     16,
                     tutorial::Color(0xf0d89e));
        if (noticeTime > 0)
        {
            overlay.Text(30, 671, notice, 15, tutorial::Color(0xa8d9bc));
        }
        overlay.End(gpuBufferBytes);
    }
} // namespace test3d
