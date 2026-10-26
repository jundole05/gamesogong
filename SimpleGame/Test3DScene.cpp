#include "Test3DScene.h"
#include "Test3DShaders.h"
#include "TutorialRenderer.h"
#include "PerformanceProfiler.h"
#include <windows.h>
#include <psapi.h>
#include <cctype>
#include <cstddef>
#include <iomanip>
#include <sstream>

#pragma comment(lib, "psapi.lib")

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

        std::wstring FindModel(int version, bool body)
        {
            const wchar_t* relative =
                version == 7
                    ? (body
                           ? L"Resources\\Characters\\Human\\GameParts_v007\\Exports\\hum_adult_game_body_test_v007.glb"
                           : L"Resources\\Characters\\Human\\GameParts_v007\\Exports\\hum_adult_game_worn_test_v007.glb")
                : version == 6
                    ? L"Resources\\Characters\\Human\\GameParts_v006\\Exports\\hum_adult_game_hands_test_v006.glb"
                : version == 3
                    ? L"Resources\\Characters\\Human\\ProductionHigh_v003\\TestExports\\hum_adult_production_preview_test_v003.glb"
                    : L"Resources\\Characters\\Human\\Accessories\\HighDetailHairShoes_v002\\Exports\\hum_adult_hd_accessories_test_v002.glb";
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

        const char* PartIds[] = {"whole_body",
                                 "head",
                                 "hand",
                                 "shoulder",
                                 "arm",
                                 "pelvis",
                                 "knee",
                                 "sole",
                                 "clothing",
                                 "neck",
                                 "wrist",
                                 "ankle"};
        const wchar_t* PartNames[] = {L"전체",
                                      L"머리",
                                      L"손",
                                      L"어깨",
                                      L"팔",
                                      L"골반",
                                      L"무릎",
                                      L"발바닥",
                                      L"의복",
                                      L"목",
                                      L"손목",
                                      L"발목"};
        const wchar_t* ClipNames[] = {L"대기", L"걷기", L"달리기"};
        const char* QCClasses[] = {"unclassified", "known_reference", "suspected_new"};
        const wchar_t* QCClassNames[] = {L"미분류", L"기존 QC 확인", L"신규 의심"};

        int Columns(int number)
        {
            return number == 1 ? 1 : number == 100 ? 10 : number == 40 ? 8 : 5;
        }

        float OverviewZoom(int number)
        {
            return number == 1 ? 2.4f : number == 10 ? 5.f : number == 20 ? 6.5f : number == 40 ? 8.5f : 12.f;
        }

        std::wstring ModelLabel(int version, bool body)
        {
            return L"v00" + std::to_wstring(version) + (body ? L" 신체·맨발" : L" 착용");
        }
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
                                      const std::vector<std::uint32_t>& indices,
                                      std::size_t referencedVertices)
    {
        GpuPrimitive gpu;
        gpu.vertices = referencedVertices;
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
        glEnableVertexAttribArray(4);
        glEnableVertexAttribArray(5);
        glVertexAttribPointer(4,
                              2,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(SkinVertex),
                              reinterpret_cast<void*>(offsetof(SkinVertex, uv)));
        glVertexAttribPointer(5,
                              4,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(SkinVertex),
                              reinterpret_cast<void*>(offsetof(SkinVertex, tangent)));
        return gpu;
    }

    bool Scene::Initialize(std::wstring& error)
    {
        modelPath = FindModel(modelVersion, bodyVariant);
        if (!asset.Load(modelPath, error))
        {
            return false;
        }
        if (asset.idle < 0 || asset.walk < 0 || asset.run < 0)
        {
            error = L"비교용 GLB에 대기 애니메이션이 없습니다.";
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
        uniforms.hasBase = glGetUniformLocation(program, "hasBase");
        uniforms.hasNormal = glGetUniformLocation(program, "hasNormal");
        uniforms.hasMR = glGetUniformLocation(program, "hasMR");
        uniforms.normalScale = glGetUniformLocation(program, "normalScale");
        glUseProgram(program);
        glUniform1i(glGetUniformLocation(program, "baseMap"), 0);
        glUniform1i(glGetUniformLocation(program, "normalMap"), 1);
        glUniform1i(glGetUniformLocation(program, "mrMap"), 2);
        for (const auto& primitive : asset.primitives)
        {
            geometry.push_back(Upload(primitive.vertices, primitive.indices, primitive.referencedVertices));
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
        ground = Upload(floorVertices, {0, 1, 2, 0, 2, 3}, 4);
        if (glGetError() != GL_NO_ERROR)
        {
            error = L"3D 시험 지오메트리의 GPU 업로드에 실패했습니다.";
            return false;
        }
        if (!textures.Initialize(asset, error))
        {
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
        loaded = true;
        ResetPlayback();
        for (auto& actor : characters)
        {
            actor.SetName(L"3D 시험 캐릭터");
        }
        SetCount(1);
        RecordSettings("test3d_initialized");
        return true;
    }

    int Scene::ClipIndex(int kind) const
    {
        return kind == 0 ? asset.idle : kind == 1 ? asset.walk : asset.run;
    }

    float Scene::ClipPhase(const Playback& state, int kind) const
    {
        return kind == 0 ? state.idlePhase : state.gaitPhase;
    }

    void Scene::ResetPlayback()
    {
        for (std::size_t i = 0; i < playback.size(); ++i)
        {
            playback[i] = {selectedClip,
                           selectedClip,
                           std::fmod(float(i) * .618033989f, 1.f),
                           std::fmod(float(i) * .381966011f, 1.f),
                           1};
        }
    }

    bool Scene::LoadModel(int version, bool body, std::wstring& error)
    {
        // Load once per switch, never once per character. Keep the current model on failure.
        Asset replacement;
        std::wstring path = FindModel(version, body);
        if (!replacement.Load(path, error) || replacement.idle < 0 || replacement.walk < 0 ||
            replacement.run < 0)
        {
            if (error.empty())
            {
                error = L"대기 클립이 없는 비교 자산입니다.";
            }
            return false;
        }
        auto previousBytes = gpuBufferBytes;
        std::vector<GpuPrimitive> uploaded;
        while (glGetError() != GL_NO_ERROR)
        {
        }
        for (const auto& primitive : replacement.primitives)
        {
            uploaded.push_back(Upload(primitive.vertices, primitive.indices, primitive.referencedVertices));
            if (glGetError() != GL_NO_ERROR)
            {
                for (auto& gpu : uploaded)
                {
                    Delete(gpu);
                }
                gpuBufferBytes = previousBytes;
                error = L"고밀도 모델 GPU 업로드에 실패했습니다. 현재 모델을 유지합니다.";
                return false;
            }
        }
        TextureSet uploadedTextures;
        if (!uploadedTextures.Initialize(replacement, error))
        {
            for (auto& gpu : uploaded)
            {
                Delete(gpu);
            }
            gpuBufferBytes = previousBytes;
            return false;
        }
        std::uint64_t oldBytes = 0;
        for (const auto& primitive : asset.primitives)
        {
            oldBytes += primitive.vertices.size() * sizeof(SkinVertex) +
                        primitive.indices.size() * sizeof(std::uint32_t);
        }
        for (auto& gpu : geometry)
        {
            Delete(gpu);
        }
        geometry = std::move(uploaded);
        textures.Shutdown();
        textures = std::move(uploadedTextures);
        asset = std::move(replacement);
        gpuBufferBytes -= oldBytes;
        modelVersion = version;
        bodyVariant = body;
        modelPath = std::move(path);
        skipNextUpdate = true;
        // Preserve exact camera, resolution, independent clocks, count, blend and movement state.
        ResetMeasurement();
        RecordSettings("test3d_model_changed");
        return true;
    }

    void Scene::ChangeModel(int version, bool body)
    {
        std::wstring error;
        skipNextUpdate = true;
        if (!LoadModel(version, body, error))
        {
            ResetMeasurement();
            notice = error;
            noticeTime = 8;
        }
    }

    void Scene::BindMaterial(const Primitive& primitive)
    {
        textures.Bind(primitive);
        glUniform1i(uniforms.hasBase, primitive.baseTexture >= 0);
        glUniform1i(uniforms.hasNormal, primitive.normalTexture >= 0);
        glUniform1i(uniforms.hasMR, primitive.mrTexture >= 0);
        glUniform1f(uniforms.normalScale, primitive.normalScale);
        tutorial::PerformanceProfiler::Get().Count(tutorial::PerfCounter::TextureBinds, 3);
    }

    void Scene::CameraPreset(int preset)
    {
        cameraPreset = preset;
        cameraLocalTarget = {0, .85f, 0};
        zoom = OverviewZoom(count);
        cameraAngle = yaw + Pi; // Front relative to the character's -Z facing.
        if (preset == 1)
        {
            cameraAngle += Pi / 2;
        }
        if (preset == 2)
        {
            cameraAngle += Pi;
        }
        if (preset == 3)
        {
            cameraLocalTarget = {0, 1.62f, 0};
            zoom = .38f;
        }
        if (preset == 4)
        {
            cameraLocalTarget = {.4f, .99f, 0};
            zoom = .32f;
        }
        if (preset == 5)
        {
            cameraLocalTarget = {.10f, .10f, -.08f};
            zoom = .30f;
            cameraAngle += Pi / 2;
        }
        if (preset == 6)
        {
            const Vec3 targets[] = {{0, .85f, 0},
                                    {0, 1.62f, 0},
                                    {.4f, .99f, 0},
                                    {.2f, 1.34f, 0},
                                    {.35f, 1.15f, 0},
                                    {0, .88f, 0},
                                    {.1f, .48f, 0},
                                    {.1f, .05f, -.08f},
                                    {0, 1.1f, 0},
                                    {0, 1.48f, 0},
                                    {.45f, 1.f, 0},
                                    {.1f, .22f, 0}};
            const float zooms[] = {2.4f, .38f, .32f, .35f, .4f, .4f, .32f, .30f, .8f, .28f, .25f, .24f};
            cameraLocalTarget = targets[qcPart];
            zoom = zooms[qcPart];
        }
        ResetMeasurement();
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
        textures.Shutdown();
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
        if (loaded)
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
        zoom = OverviewZoom(count);
        cameraLocalTarget = {0, .85f, 0};
        cameraPreset = 0;
        for (int i = 0; i < int(characters.size()); ++i)
        {
            characters[i].SetVisible(i < count);
            characters[i].SetActive(i < count);
        }
        ResetMeasurement();
    }

    void Scene::SelectClip(int clip)
    {
        if (clip == selectedClip)
        {
            return;
        }
        if (playback[0].blend < 1 && !paused && !bind)
        {
            return;
        }
        for (auto& state : playback)
        {
            state.from = paused || bind ? clip : state.to;
            state.to = clip;
            state.blend = paused || bind ? 1.f : 0.f;
        }
        selectedClip = clip;
        ResetMeasurement();
    }

    void Scene::KeyDown(unsigned char key)
    {
        key = static_cast<unsigned char>(std::tolower(key));
        keys[key] = true;
        switch (key)
        {
        case '1':
            SelectClip(1);
            return;
        case '2':
            SelectClip(2);
            return;
        case 'i':
            SelectClip(0);
            return;
        case '3':
            SetCount(1);
            return;
        case '4':
            SetCount(10);
            return;
        case '5':
            SetCount(20);
            return;
        case '6':
            SetCount(40);
            return;
        case 'n':
            SetCount(100);
            return;
        case 'v':
            ChangeModel(modelVersion == 6 ? 7 : 6, false);
            return;
        case 'o':
            ChangeModel(7, modelVersion != 7 || !bodyVariant);
            return;
        case 'l':
            ChangeModel(modelVersion == 3 ? 2 : 3, false);
            return;
        case '7':
            CameraPreset(0);
            return;
        case '8':
            CameraPreset(1);
            return;
        case '9':
            CameraPreset(2);
            return;
        case 'h':
            CameraPreset(3);
            return;
        case 'j':
            CameraPreset(4);
            return;
        case 'u':
            CameraPreset(5);
            return;
        case 'y':
            CameraPreset(6);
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
            strideMultiplier = 1;
            break;
        case '[':
            strideMultiplier = (std::max)(.5f, strideMultiplier - .05f);
            break;
        case ']':
            strideMultiplier = (std::min)(1.5f, strideMultiplier + .05f);
            break;
        case 'z':
            zoom = (std::max)(.15f, zoom * .85f);
            break;
        case 'x':
            zoom = (std::min)(18.f, zoom / .85f);
            break;
        case 'q':
            cameraAngle -= Pi / 12;
            break;
        case 'e':
            cameraAngle += Pi / 12;
            break;
        case 'r':
            ResetPlayback();
            position = {};
            yaw = Pi;
            cameraAngle = Pi / 4;
            cameraLocalTarget = {0, .85f, 0};
            cameraPreset = 0;
            zoom = OverviewZoom(count);
            break;
        case ',':
        case '.':
        case '<':
        case '>':
            if (paused)
            {
                float fps = key == '<' || key == '>' ? 60.f : 30.f;
                float seconds = (key == '.' || key == '>' ? 1.f : -1.f) / fps;
                for (auto& state : playback)
                {
                    state.idlePhase =
                        std::fmod(state.idlePhase + seconds / asset.clips[asset.idle].duration + 1, 1.f);
                    int gait = state.to == 0 ? (state.from == 0 ? 1 : state.from) : state.to;
                    state.gaitPhase =
                        std::fmod(state.gaitPhase + seconds / asset.clips[ClipIndex(gait)].duration + 1, 1.f);
                }
            }
            return;
        case 'k':
            qcPart = (qcPart + 1) % 12;
            if (cameraPreset == 6)
            {
                CameraPreset(6);
            }
            return;
        case 'c':
            qcActor = (qcActor + 1) % count;
            if (cameraPreset >= 3)
            {
                ResetMeasurement();
            }
            return;
        case 'g':
            qcClass = (qcClass + 1) % 3;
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
        if (skipNextUpdate)
        {
            dt = 0;
            skipNextUpdate = false;
        }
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
        if (paused || bind || (!inPlace && !input && selectedClip != 0 && playback[0].blend >= 1))
        {
            return;
        }
        float speed = 0;
        for (int i = 0; i < count; ++i)
        {
            auto& state = playback[i];
            state.blend = (std::min)(1.f, state.blend + dt / .2f);
            auto baseSpeed = [](int clip)
            {
                return clip == 0 ? 0.f : clip == 1 ? 1.15f : 3.f;
            };
            float a = baseSpeed(state.from), b = baseSpeed(state.to);
            float animatedSpeed = (a * (1 - state.blend) + b * state.blend) * multiplier;
            if (state.from != 0 && state.to != 0)
            {
                // Locomotion clips share the foot-contact phase, including during the blend.
                float stride = (1 - state.blend) * a * asset.clips[ClipIndex(state.from)].duration +
                               state.blend * b * asset.clips[ClipIndex(state.to)].duration;
                state.gaitPhase = std::fmod(state.gaitPhase + dt * animatedSpeed / stride, 1.f);
            }
            else if (state.from != 0 || state.to != 0)
            {
                int gait = state.to != 0 ? state.to : state.from;
                // Idle breathing has its own clock; never force its 3s cycle onto a foot phase.
                state.gaitPhase =
                    std::fmod(state.gaitPhase + dt * multiplier / asset.clips[ClipIndex(gait)].duration, 1.f);
            }
            state.idlePhase =
                std::fmod(state.idlePhase + dt * multiplier / asset.clips[asset.idle].duration, 1.f);
            if (state.blend == 1)
            {
                state.from = state.to;
            }
            if (i == 0)
            {
                speed = animatedSpeed * strideMultiplier;
            }
        }
        if (!inPlace && input)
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
        memoryMeasured = false;
        stats = L"설정 변경 · 30프레임 준비 후 측정";
        if (loaded)
        {
            RecordSettings("test3d_case_changed");
        }
    }

    void Scene::RecordSettings(const char* event)
    {
        const auto& currentClip = asset.clips[ClipIndex(selectedClip)];
        std::ostringstream record;
        record.imbue(std::locale::classic());
        record
            << "{\"event\":" << Quote(event) << ",\"case_id\":" << generation
            << ",\"gpu_renderer\":" << Quote(gpuRaw) << ",\"asset_path\":" << Quote(Utf8(modelPath))
            << ",\"asset_bytes\":" << asset.sourceBytes << ",\"model_version\":" << modelVersion
            << ",\"model_variant\":" << Quote(bodyVariant ? "body" : "worn")
            << ",\"image_count\":" << asset.images.size()
            << ",\"gpu_shared_images\":" << textures.ImageCount()
            << ",\"texture_pipeline\":\"base_srgb_normal_linear_mr_gb_linear_no_ao\""
            << ",\"lighting_preset\":\"directional_v1\",\"shadow_mode\":\"none\""
            << ",\"vertices_per_character\":" << asset.vertices
            << ",\"stored_source_vertices_including_shoes\":" << (modelVersion == 3 ? "4790963" : "null")
            << ",\"stored_source_triangles_including_shoes\":" << (modelVersion == 3 ? "9575106" : "null")
            << ",\"clip_start_seconds\":" << currentClip.startTime
            << ",\"build_configuration\":" << Quote(BuildConfiguration)
            << ",\"architecture\":" << Quote(Architecture)
            << ",\"gpu_timer_available\":" << (queries[0].id ? "true" : "false")
            << ",\"character_count\":" << count << ",\"triangles_per_character\":" << asset.triangles
            << ",\"primitive_count\":" << asset.primitives.size() << ",\"render_width\":" << viewW
            << ",\"render_height\":" << viewH << ",\"clip\":" << Quote(currentClip.name)
            << ",\"in_place\":" << (inPlace ? "true" : "false")
            << ",\"focused\":" << (focused ? "true" : "false")
            << ",\"paused\":" << (paused ? "true" : "false") << ",\"bind_pose\":" << (bind ? "true" : "false")
            << ",\"speed_multiplier\":" << multiplier
            << ",\"translation_stride_multiplier\":" << strideMultiplier << ",\"camera_target_local\":["
            << cameraLocalTarget.x << ',' << cameraLocalTarget.y << ',' << cameraLocalTarget.z << ']'
            << ",\"camera_preset\":" << cameraPreset
            << ",\"vertex_count_semantics\":\"submitted_primitive_vertices_after_coverage_not_shader_invocations\""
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
        const auto& state = playback[qcActor];
        const auto& source = asset.clips[ClipIndex(state.from)];
        const auto& target = asset.clips[ClipIndex(state.to)];
        float sourcePhase = ClipPhase(state, state.from), targetPhase = ClipPhase(state, state.to);
        std::ostringstream record;
        record.imbue(std::locale::classic());
        record << "{\"event\":\"test3d_qc_marker\",\"case_id\":" << generation
               << ",\"part\":" << Quote(PartIds[qcPart]) << ",\"model_version\":" << modelVersion
               << ",\"model_variant\":" << Quote(bodyVariant ? "body" : "worn")
               << ",\"qc_class\":" << Quote(QCClasses[qcClass]) << ",\"source_clip\":" << Quote(source.name)
               << ",\"target_clip\":" << Quote(target.name) << ",\"character_index\":" << qcActor
               << ",\"source_phase\":" << sourcePhase << ",\"target_phase\":" << targetPhase
               << ",\"source_time_seconds\":" << sourcePhase * source.duration
               << ",\"target_time_seconds\":" << targetPhase * target.duration << ",\"blend\":" << state.blend
               << ",\"source_glb_time_seconds\":" << source.startTime + sourcePhase * source.duration
               << ",\"target_glb_time_seconds\":" << target.startTime + targetPhase * target.duration
               << ",\"source_blender_frame_30fps\":" << 1 + sourcePhase * source.duration * 30
               << ",\"target_blender_frame_30fps\":" << 1 + targetPhase * target.duration * 30
               << ",\"character_yaw_radians\":" << yaw << ",\"bind_pose\":" << (bind ? "true" : "false")
               << '}';
        tutorial::PerformanceProfiler::Get().WorldEvent(record.str());
        notice = std::to_wstring(qcActor + 1) + L"번 " + PartNames[qcPart] + L" · " + QCClassNames[qcClass] +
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
        PROCESS_MEMORY_COUNTERS_EX memory{};
        memory.cb = sizeof(memory);
        memoryMeasured = GetProcessMemoryInfo(GetCurrentProcess(),
                                              reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory),
                                              sizeof(memory)) != FALSE;
        if (memoryMeasured)
        {
            workingSetBytes = memory.WorkingSetSize;
            privateBytes = memory.PrivateUsage;
        }
        std::ostringstream record;
        record.imbue(std::locale::classic());
        record << "{\"event\":\"test3d_performance_window\",\"case_id\":" << generation << ",\"fps\":" << fps
               << ",\"frame_ms_mean\":" << average << ",\"frame_ms_p95\":" << p95
               << ",\"cpu_animation_ms\":" << animationSum / intervals.size()
               << ",\"cpu_submit_ms\":" << submissionSum / intervals.size()
               << ",\"gpu_scene_ms\":" << (gpuMs >= 0 ? std::to_string(gpuMs) : "null")
               << ",\"model_version\":" << modelVersion << ",\"character_count\":" << count
               << ",\"model_variant\":" << Quote(bodyVariant ? "body" : "worn")
               << ",\"clip\":" << Quote(asset.clips[ClipIndex(selectedClip)].name)
               << ",\"paused\":" << (paused ? "true" : "false")
               << ",\"bind_pose\":" << (bind ? "true" : "false") << ",\"process_working_set_bytes\":"
               << (memoryMeasured ? std::to_string(workingSetBytes) : "null")
               << ",\"process_private_bytes\":" << (memoryMeasured ? std::to_string(privateBytes) : "null")
               << ",\"gpu_resident_memory_bytes\":null"
               << ",\"gpu_owned_buffer_payload_bytes\":" << gpuBufferBytes
               << ",\"gpu_owned_texture_payload_bytes\":" << textures.PayloadBytes()
               << ",\"visible_characters\":" << visibleCount
               << ",\"character_vertices\":" << submittedVertices
               << ",\"character_triangles\":" << submittedTriangles
               << ",\"scene_draw_calls\":" << sceneDrawCalls
               << ",\"movement_meters_per_second\":" << movementSpeed << ",\"render_width\":" << viewW
               << ",\"render_height\":" << viewH << ",\"focused\":" << (focused ? "true" : "false") << '}';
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
        int columns = Columns(count), rows = (count + columns - 1) / columns;
        Vec3 cameraAnchor = position;
        if (cameraPreset >= 3)
        {
            cameraAnchor = cameraAnchor + Vec3((qcActor % columns - (columns - 1) * .5f) * 1.5f,
                                               0,
                                               (qcActor / columns - (rows - 1) * .5f) * 1.5f);
        }
        Vec3 target{std::cos(yaw) * cameraLocalTarget.x + std::sin(yaw) * cameraLocalTarget.z,
                    cameraLocalTarget.y,
                    -std::sin(yaw) * cameraLocalTarget.x + std::cos(yaw) * cameraLocalTarget.z};
        Vec3 focus = cameraAnchor + target;
        Vec3 eye = focus + Vec3(std::sin(cameraAngle) * 18, 10, std::cos(cameraAngle) * 18);
        float aspect = float(viewW) / viewH;
        Mat4 vp = Orthographic(zoom, aspect, .1f, 160) * LookAt(eye, focus);
        visibleCount = 0;
        submittedVertices = submittedTriangles = sceneDrawCalls = 0;
        std::array<bool, 100> visible{};
        auto animationStart = Clock::now();
        {
            tutorial::ProfileScope scope(tutorial::PerfStage::SkeletalAnimation);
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
                    const auto& state = playback[i];
                    asset.Evaluate(ClipPhase(state, state.from),
                                   ClipPhase(state, state.to),
                                   ClipIndex(state.from),
                                   ClipIndex(state.to),
                                   state.blend,
                                   poses[i]);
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
            BindMaterial(Primitive{});
            auto draw = [&](const GpuPrimitive& gpu, bool character)
            {
                glBindVertexArray(gpu.vao);
                glDrawElements(GL_TRIANGLES, gpu.count, GL_UNSIGNED_INT, nullptr);
                ++sceneDrawCalls;
                if (character)
                {
                    submittedVertices += gpu.vertices;
                    submittedTriangles += gpu.count / 3;
                }
                auto& profiler = tutorial::PerformanceProfiler::Get();
                profiler.Count(tutorial::PerfCounter::DrawCalls);
                profiler.Count(tutorial::PerfCounter::WorldDrawCalls);
                profiler.Count(tutorial::PerfCounter::DrawSubcommands);
                profiler.Count(tutorial::PerfCounter::SubmittedVertices, gpu.count);
            };
            floorActor.SetPosition({position.x, position.z});
            if (floorActor.IsVisible() && floorActor.IsActive())
            {
                draw(ground, false);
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
                    BindMaterial(primitive);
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
                    draw(geometry[p], true);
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
        for (int unit = 0; unit < 3; ++unit)
        {
            glBindSampler(unit, 0);
        }
        glActiveTexture(GL_TEXTURE0);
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
        overlay.Rect(16, 16, 1248, 184, tutorial::Color(0x0a1824, .92f));
        overlay.Text(30,
                     22,
                     L"3D 외형·성능 비교 · " + ModelLabel(modelVersion, bodyVariant),
                     22,
                     tutorial::Color(0xf0d89e));
        overlay.Text(30, 50, L"실제 GPU: " + gpuName, 16);
        overlay.Text(30, 73, stats, 16);
        std::wstring build =
#ifdef _DEBUG
            L"Debug";
#else
            L"Release";
#endif
        overlay.Text(30,
                     97,
                     build + L" · 렌더 " + std::to_wstring(viewW) + L"×" + std::to_wstring(viewH) +
                         L" · 가시 " + std::to_wstring(visibleCount) + L" / " + std::to_wstring(count) +
                         L"명 · CPU 포즈 " + std::to_wstring(animationMs) + L"ms / 제출 " +
                         std::to_wstring(submissionMs) + L"ms",
                     15);
        overlay.Text(30,
                     121,
                     L"실제 제출 · 캐릭터 정점 " + std::to_wstring(submittedVertices) + L" · 삼각형 " +
                         std::to_wstring(submittedTriangles) + L" · 장면 드로우콜 " +
                         std::to_wstring(sceneDrawCalls) + L" (GPU 정점 실행 수 아님)",
                     15);
        overlay.Text(30,
                     146,
                     L"선택 GLB " + std::to_wstring(asset.vertices) + L"정점 / " +
                         std::to_wstring(asset.triangles) + L"삼각형 · 공유 이미지 " +
                         std::to_wstring(textures.ImageCount()) +
                         L"개 · 그림자 없음(동일 조건) · MR R채널 AO 미사용",
                     14);
        overlay.Text(30,
                     172,
                     (memoryMeasured
                          ? L"프로세스 RAM 작업 집합 " + std::to_wstring(workingSetBytes / (1024 * 1024)) +
                                L"MiB · Private Bytes " + std::to_wstring(privateBytes / (1024 * 1024)) +
                                L"MiB"
                          : std::wstring(L"프로세스 메모리 미측정")) +
                         L" · GPU 상주 메모리 미측정",
                     14);
        overlay.Rect(16, 512, 1248, 192, tutorial::Color(0x0a1824, .92f));
        const auto& observed = playback[qcActor];
        overlay.Text(30,
                     521,
                     L"클립 " + std::wstring(ClipNames[selectedClip]) + L" · 주기 " +
                         std::to_wstring(int(ClipPhase(observed, observed.to) * 100)) + L"% · " +
                         (bind      ? L"바인드 자세"
                          : paused  ? L"일시정지"
                          : inPlace ? L"제자리 재생"
                                    : L"입력 이동 / 정지 시 자세 유지"),
                     19);
        overlay.Text(30,
                     553,
                     L"재생·속도 배율 " + std::to_wstring(multiplier) + L" · 보폭 이동 보정 " +
                         std::to_wstring(strideMultiplier) + L" · 실제 이동 " +
                         std::to_wstring(movementSpeed) + L"m/s · 바닥 격자 1m",
                     15);
        overlay.Text(
            30,
            581,
            L"I/1/2 대기/걷기/달리기   3/4/5/6/N 인원 1/10/20/40/100   V v006↔v007착용   O v007착용↔신체   L 이전 모델",
            14);
        overlay.Text(
            30,
            610,
            L"T 제자리/이동   WASD 이동   7/8/9 정면/측면/후면   H/J/U 머리/손/발   Y 부위 근접   Z/X 줌   Q/E 회전   +/- 배율   [/] 보폭",
            14);
        overlay.Text(30,
                     640,
                     L"Space 정지   ,/. 한 칸   </> 반 칸   B 바인드   R 초기화   K 부위: " +
                         std::wstring(PartNames[qcPart]) + L"   C 대상 " + std::to_wstring(qcActor + 1) +
                         L"   G " + QCClassNames[qcClass] + L"   F 기록   Esc 종료",
                     14,
                     tutorial::Color(0xf0d89e));
        if (noticeTime > 0)
        {
            overlay.Text(30, 671, notice, 15, tutorial::Color(0xa8d9bc));
        }
        else
        {
            overlay.Text(
                30,
                671,
                bodyVariant
                    ? L"기존 QC: 목깃 내부 겹침(착용) · 맨발 걷기 -3.244mm / 달리기 -8.099mm · 발목 미세 음영 차이"
                    : L"기존 QC: 목깃/몸통 내부 겹침 · 신발 걷기 -0.473mm / 달리기 -5.883mm · 신규 문제와 구분해 기록",
                14);
        }
        overlay.End(gpuBufferBytes, textures.PayloadBytes());
    }
} // namespace test3d
