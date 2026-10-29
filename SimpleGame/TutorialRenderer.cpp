#include "stdafx.h"
#include "TutorialRenderer.h"
#include "TutorialVisuals.h"
#include "RpgProgress.h"
#include <windows.h>
#include <cmath>
#include <algorithm>
#include <iostream>
#include <cstdlib>
#include <sstream>

namespace tutorial
{
    namespace
    {
        GLuint Compile(GLenum type, const char* source)
        {
            GLuint shader = glCreateShader(type);
            glShaderSource(shader, 1, &source, nullptr);
            glCompileShader(shader);
            GLint ok = 0;
            glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
            if (!ok)
            {
                char message[2048] = {};
                glGetShaderInfoLog(shader, sizeof(message), nullptr, message);
                OutputDebugStringA(message);
                glDeleteShader(shader);
                return 0;
            }
            return shader;
        }
    } // namespace

    bool TutorialRenderer::Initialize(bool overlayOnly)
    {
        overlayOnlyMode = overlayOnly;
        const char* vs =
            "#version 330 core\n"
            "layout(location=0) in vec2 p; layout(location=1) in vec2 uv;"
            "layout(location=2) in vec4 color; layout(location=3) in float material;"
            "layout(location=4) in float vertexDepth; uniform int depthMode;"
            "out vec2 canvasPosition; out vec2 texcoord; out vec4 tint; flat out float surface; uniform vec2 drawOffset;"
            "void main(){vec2 screen=p+drawOffset; canvasPosition=screen; float d=depthMode==1?-(screen.y-365.)*.612372436/(19.5*256.):vertexDepth;"
            "if(depthMode==1 && material==3.){screen.y+=47.76505*.05;d+=.5*.05/256.;}"
            "gl_Position=vec4(screen.x/640.-1.,1.-screen.y/360.,depthMode==0?0.:d,1.);texcoord=uv;tint=color;surface=material;}";
        const char* fs = MaterialFragment;
        GLuint v = Compile(GL_VERTEX_SHADER, vs), f = Compile(GL_FRAGMENT_SHADER, fs);
        if (!v || !f)
        {
            if (v)
            {
                glDeleteShader(v);
            }
            if (f)
            {
                glDeleteShader(f);
            }
            return false;
        }
        program = glCreateProgram();
        glAttachShader(program, v);
        glAttachShader(program, f);
        glLinkProgram(program);
        glDeleteShader(v);
        glDeleteShader(f);
        GLint ok = 0;
        glGetProgramiv(program, GL_LINK_STATUS, &ok);
        if (!ok)
        {
            char message[2048] = {};
            glGetProgramInfoLog(program, sizeof(message), nullptr, message);
            OutputDebugStringA(message);
            Shutdown();
            return false;
        }
        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);
        glGenBuffers(1, &vbo);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
        glVertexAttribPointer(1,
                              2,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Vertex),
                              reinterpret_cast<void*>(2 * sizeof(float)));
        glVertexAttribPointer(2,
                              4,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Vertex),
                              reinterpret_cast<void*>(4 * sizeof(float)));
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(3,
                              1,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Vertex),
                              reinterpret_cast<void*>(8 * sizeof(float)));
        glGenTextures(1, &white);
        glBindTexture(GL_TEXTURE_2D, white);
        PerformanceProfiler::Get().Count(PerfCounter::TextureBinds);
        unsigned char pixel[] = {255, 255, 255, 255};
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        whiteRegion = spriteAtlas.Add(1, 1, pixel);
        vertices.reserve(40000);
        actorTransforms.reserve(8);
        renderQueue.reserve(128);
        glGenBuffers(1, &terrainVbo);
        if (PerformanceProfiler::Get().Enabled() && !overlayOnlyMode)
        {
            GLint timestampBits = 0;
            glGetQueryiv(GL_TIMESTAMP, GL_QUERY_COUNTER_BITS, &timestampBits);
            if (timestampBits > 0)
            {
                for (auto& frame : gpuFrames)
                {
                    glGenQueries(9, frame.queries);
                }
            }
        }
        wchar_t option[8] = {};
        GetEnvironmentVariableW(L"ERMARIN_BLOOM", option, 8);
        bloomEnabled = option[0] != L'0';
        if (overlayOnlyMode)
        {
            bloomEnabled = false;
        }
        option[0] = 0;
        if (GetEnvironmentVariableW(L"ERMARIN_BLOOM_ITERATIONS", option, 8))
        {
            bloomIterations = (std::max)(0, (std::min)(3, _wtoi(option)));
        }
        Circle(8);
        Circle(24);
        Circle(40);
        if (!overlayOnlyMode && !CreatePost())
        {
            Shutdown();
            return false;
        }
        PerformanceProfiler::Get().RendererInfo(reinterpret_cast<const char*>(glGetString(GL_VENDOR)),
                                                reinterpret_cast<const char*>(glGetString(GL_RENDERER)),
                                                reinterpret_cast<const char*>(glGetString(GL_VERSION)),
                                                bloomEnabled,
                                                bloomIterations,
                                                gpuFrames[0].queries[0] != 0);
        return true;
    }

    bool TutorialRenderer::CreatePost()
    {
        GLuint v = Compile(GL_VERTEX_SHADER, PostVertex), f = Compile(GL_FRAGMENT_SHADER, PostFragment);
        if (!v || !f)
        {
            if (v)
            {
                glDeleteShader(v);
            }
            if (f)
            {
                glDeleteShader(f);
            }
            return false;
        }
        post = glCreateProgram();
        glAttachShader(post, v);
        glAttachShader(post, f);
        glLinkProgram(post);
        glDeleteShader(v);
        glDeleteShader(f);
        GLint ok = 0;
        glGetProgramiv(post, GL_LINK_STATUS, &ok);
        if (!ok)
        {
            char message[2048] = {};
            glGetProgramInfoLog(post, sizeof(message), nullptr, message);
            OutputDebugStringA(message);
            return false;
        }
        auto target = [](GLuint& fbo, GLuint& tex, int w, int h)
        {
            glGenTextures(1, &tex);
            glBindTexture(GL_TEXTURE_2D, tex);
            PerformanceProfiler::Get().Count(PerfCounter::TextureBinds);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glGenFramebuffers(1, &fbo);
            glBindFramebuffer(GL_FRAMEBUFFER, fbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
            return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        };
        bool complete = target(sceneFbo, sceneTexture, 1280, 720);
        glGenRenderbuffers(1, &sceneDepth);
        glBindRenderbuffer(GL_RENDERBUFFER, sceneDepth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, 1280, 720);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, sceneDepth);
        complete = complete && glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        complete = target(bloomFbo[0], bloomTexture[0], 640, 360) && complete;
        complete = target(bloomFbo[1], bloomTexture[1], 640, 360) && complete;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return complete;
    }

    void TutorialRenderer::Shutdown()
    {
        vertices.clear();
        renderQueue.clear();
        labels.clear();
        wrapped.clear();
        sprites.clear();
        models.clear();
        playerPortrait = {};
        uiImages.clear();
        itemCells.clear();
        itemCellsLoaded = false;
        spriteAtlas.Clear();
        textAtlas.Clear();
        for (auto& frame : gpuFrames)
        {
            if (frame.queries[0])
            {
                glDeleteQueries(9, frame.queries);
            }
            frame = {};
        }
        gpuSlot = -1;
        glDeleteBuffers(1, &terrainVbo);
        terrainVbo = 0;
        terrainValid = false;
        terrainRanges.clear();
        streamCapacity = 0;
        glDeleteRenderbuffers(1, &sceneDepth);
        sceneDepth = 0;
        glDeleteFramebuffers(1, &sceneFbo);
        glDeleteTextures(1, &sceneTexture);
        glDeleteFramebuffers(2, bloomFbo);
        glDeleteTextures(2, bloomTexture);
        if (post)
        {
            glDeleteProgram(post);
        }
        sceneFbo = sceneTexture = post = 0;
        bloomFbo[0] = bloomFbo[1] = bloomTexture[0] = bloomTexture[1] = 0;
        if (white)
        {
            glDeleteTextures(1, &white);
        }
        if (vbo)
        {
            glDeleteBuffers(1, &vbo);
        }
        if (vao)
        {
            glDeleteVertexArrays(1, &vao);
        }
        if (program)
        {
            glDeleteProgram(program);
        }
        white = vbo = vao = program = active = 0;
    }

    void TutorialRenderer::Resize(int width, int height)
    {
        windowHeight = height;
        float scale = (std::min)((std::max)(width, 1) / 1280.f, (std::max)(height, 1) / 720.f);
        viewW = (std::max)(1, int(1280 * scale));
        viewH = (std::max)(1, int(720 * scale));
        viewX = (width - viewW) / 2;
        viewY = (height - viewH) / 2;
    }

    bool TutorialRenderer::PointerToCanvas(int x, int y, Vec2& position) const
    {
        int top = windowHeight - viewY - viewH;
        if (x < viewX || x >= viewX + viewW || y < top || y >= top + viewH)
        {
            return false;
        }
        position = {float(x - viewX) * 1280 / viewW, float(y - top) * 720 / viewH};
        return true;
    }

    void TutorialRenderer::Begin(float time)
    {
        worldDepth = false;
        DrainGPUQueries();
        gpuSlot = -1;
        if (PerformanceProfiler::Get().Enabled())
        {
            for (int i = 0; i < static_cast<int>(gpuFrames.size()); ++i)
            {
                if (gpuFrames[i].queries[0] && !gpuFrames[i].pending)
                {
                    gpuSlot = i;
                    gpuFrames[i].frame = PerformanceProfiler::Get().FrameId();
                    gpuFrames[i].worldDepth = false;
                    glQueryCounter(gpuFrames[i].queries[0], GL_TIMESTAMP);
                    break;
                }
            }
            if (gpuSlot < 0)
            {
                PerformanceProfiler::Get().Count(PerfCounter::GPUQuerySkipped);
            }
        }
        actorTransforms.clear();
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glClearColor(.025f, .04f, .06f, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo);
        glViewport(0, 0, 1280, 720);
        glClear(GL_COLOR_BUFFER_BIT);
        glDepthMask(GL_TRUE);
        glStencilMask(0xff);
        glClearStencil(0);
        glClear(GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
        composited = false;
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(program);
        glUniform1i(glGetUniformLocation(program, "depthMode"), 0);
        glUniform1i(glGetUniformLocation(program, "alphaCutout"), 0);
        glUniform1i(glGetUniformLocation(program, "tex"), 0);
        glUniform2f(glGetUniformLocation(program, "drawOffset"), 0, 0);
        glUniform1f(glGetUniformLocation(program, "time"), time);
        glActiveTexture(GL_TEXTURE0);
        glBindVertexArray(vao);
        activeRegion = whiteRegion;
        active = whiteRegion.texture;
    }

    void TutorialRenderer::BeginWorld()
    {
        Flush(); // Background remains a screen-space clear, outside the world depth pass.
        worldDepth = true;
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_TRUE);
        glUniform1i(glGetUniformLocation(program, "depthMode"), 2);
        if (gpuSlot >= 0)
        {
            gpuFrames[gpuSlot].worldDepth = true;
            glQueryCounter(gpuFrames[gpuSlot].queries[4], GL_TIMESTAMP);
        }
    }

    void TutorialRenderer::RestoreGeometryState()
    {
        glUseProgram(program);
        glActiveTexture(GL_TEXTURE0);
        glBindSampler(0, 0);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUniform2f(glGetUniformLocation(program, "drawOffset"), 0, 0);
        glUniform1i(glGetUniformLocation(program, "depthMode"), 2);
        BindGeometry(vbo);
    }

    void TutorialRenderer::FinishWorld(std::vector<skeletal::MeshDraw>& meshes,
                                       const skeletal::Mat4& camera,
                                       skeletal::Vec3 eye,
                                       float brightness,
                                       const std::function<void()>& groundPass,
                                       const std::function<void()>& opaquePass,
                                       std::vector<WorldTransparentDraw> transparentDraws)
    {
        struct TriangleItem
        {
            Vertex points[3];
            GLuint texture;
            float depth;
        };

        std::vector<TriangleItem> opaque, transparent;
        for (const auto& batch : renderQueue)
        {
            for (int i = batch.first; i + 2 < batch.first + batch.count; i += 3)
            {
                const auto& a = vertices[i];
                const auto& b = vertices[i + 1];
                const auto& c = vertices[i + 2];
                bool alpha = a.a < .999f || b.a < .999f || c.a < .999f || a.material >= 7 || a.effect;
                (alpha ? transparent : opaque)
                    .push_back({{a, b, c}, batch.texture, (a.depth + b.depth + c.depth) / 3});
            }
        }
        vertices.clear();
        renderQueue.clear();

        if (groundPass)
        {
            groundPass();
        }
        if (gpuSlot >= 0)
        {
            glQueryCounter(gpuFrames[gpuSlot].queries[5], GL_TIMESTAMP);
        }
        // World meshes first: character silhouettes test against their depth.
        if (opaquePass)
        {
            opaquePass();
        }
        skeletal::DrawMeshes(meshes, camera, eye, brightness);
        if (gpuSlot >= 0)
        {
            glQueryCounter(gpuFrames[gpuSlot].queries[6], GL_TIMESTAMP);
        }
        RestoreGeometryState();
        // Opaque ordering depends solely on depth. Group by atlas, never by Actor depth.
        std::stable_sort(opaque.begin(),
                         opaque.end(),
                         [](const TriangleItem& a, const TriangleItem& b)
                         {
                             return a.texture < b.texture;
                         });
        std::stable_sort(transparent.begin(),
                         transparent.end(),
                         [](const TriangleItem& a, const TriangleItem& b)
                         {
                             return a.depth > b.depth;
                         });
        auto submit = [&](const std::vector<TriangleItem>& items)
        {
            for (const auto& triangle : items)
            {
                if (renderQueue.empty() || renderQueue.back().texture != triangle.texture)
                {
                    renderQueue.push_back({triangle.texture, GLint(vertices.size()), 0});
                }
                for (const auto& point : triangle.points)
                {
                    vertices.push_back(point);
                }
                renderQueue.back().count += 3;
            }
            Flush();
        };
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_TRUE);
        glUniform1i(glGetUniformLocation(program, "alphaCutout"), 1);
        PerformanceProfiler::Get().Count(PerfCounter::BillboardTriangles, opaque.size());
        submit(opaque);
        if (gpuSlot >= 0)
        {
            glQueryCounter(gpuFrames[gpuSlot].queries[7], GL_TIMESTAMP);
        }
        glDepthMask(GL_FALSE);
        glUniform1i(glGetUniformLocation(program, "alphaCutout"), 0);
        std::stable_sort(transparentDraws.begin(),
                         transparentDraws.end(),
                         [](const WorldTransparentDraw& a, const WorldTransparentDraw& b)
                         {
                             return a.afterSprites != b.afterSprites ? !a.afterSprites : a.depth > b.depth;
                         });
        size_t extra = 0;
        auto drawExtra = [&]()
        {
            Flush();
            transparentDraws[extra++].draw();
            RestoreGeometryState();
            glDepthMask(GL_FALSE);
            glUniform1i(glGetUniformLocation(program, "alphaCutout"), 0);
        };
        for (const auto& triangle : transparent)
        {
            while (extra < transparentDraws.size() && !transparentDraws[extra].afterSprites &&
                   transparentDraws[extra].depth >= triangle.depth)
            {
                drawExtra();
            }
            if (renderQueue.empty() || renderQueue.back().texture != triangle.texture)
            {
                renderQueue.push_back({triangle.texture, GLint(vertices.size()), 0});
            }
            for (const auto& point : triangle.points)
            {
                vertices.push_back(point);
            }
            renderQueue.back().count += 3;
        }
        Flush();
        while (extra < transparentDraws.size())
        {
            drawExtra();
        }
        glDepthMask(GL_TRUE);
        if (gpuSlot >= 0)
        {
            glQueryCounter(gpuFrames[gpuSlot].queries[8], GL_TIMESTAMP);
        }
    }

    void TutorialRenderer::BeginOverlay()
    {
        gpuSlot = -1;
        actorTransforms.clear();
        vertices.clear();
        renderQueue.clear();
        composited = true;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(viewX, viewY, viewW, viewH);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(program);
        glUniform1i(glGetUniformLocation(program, "depthMode"), 0);
        glUniform1i(glGetUniformLocation(program, "alphaCutout"), 0);
        glUniform1i(glGetUniformLocation(program, "tex"), 0);
        glUniform2f(glGetUniformLocation(program, "drawOffset"), 0, 0);
        glUniform1f(glGetUniformLocation(program, "time"), 0);
        glActiveTexture(GL_TEXTURE0);
        glBindVertexArray(vao);
        activeRegion = whiteRegion;
        active = whiteRegion.texture;
    }

    void TutorialRenderer::Composite()
    {
        if (composited)
        {
            return;
        }
        Flush();
        worldDepth = false;
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glUniform1i(glGetUniformLocation(program, "depthMode"), 0);
        glUniform1i(glGetUniformLocation(program, "alphaCutout"), 0);
        ProfileScope postScope(PerfStage::Postprocess);
        if (gpuSlot >= 0)
        {
            glQueryCounter(gpuFrames[gpuSlot].queries[1], GL_TIMESTAMP);
        }
        glDisable(GL_BLEND);
        glUseProgram(post);
        // Never leave a render target bound as the secondary sampled texture.
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, white);
        PerformanceProfiler::Get().Count(PerfCounter::TextureBinds);
        glUniform1i(glGetUniformLocation(post, "source"), 0);
        glUniform1i(glGetUniformLocation(post, "bloom"), 1);
        auto pass = [&](GLuint fbo, GLuint texture, int mode, float dx, float dy)
        {
            glBindFramebuffer(GL_FRAMEBUFFER, fbo);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, texture);
            PerformanceProfiler::Get().Count(PerfCounter::TextureBinds);
            glUniform1i(glGetUniformLocation(post, "mode"), mode);
            glUniform2f(glGetUniformLocation(post, "stepSize"), dx, dy);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            RecordDraw(3, true);
        };
        glUniform1f(glGetUniformLocation(post, "bloomStrength"), bloomEnabled ? .23f : 0.f);
        if (bloomEnabled)
        {
            glViewport(0, 0, 640, 360);
            pass(bloomFbo[0], sceneTexture, 0, 0, 0);
            for (int i = 0; i < bloomIterations; ++i)
            {
                pass(bloomFbo[1], bloomTexture[0], 1, 1.f / 640, 0);
                pass(bloomFbo[0], bloomTexture[1], 1, 0, 1.f / 360);
            }
        }
        glViewport(viewX, viewY, viewW, viewH);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, bloomEnabled ? bloomTexture[0] : white);
        PerformanceProfiler::Get().Count(PerfCounter::TextureBinds);
        pass(0, sceneTexture, 2, 1.f / 1280, 1.f / 720);
        glUseProgram(program);
        glEnable(GL_BLEND);
        activeRegion = whiteRegion;
        active = whiteRegion.texture;
        composited = true;
        if (gpuSlot >= 0)
        {
            glQueryCounter(gpuFrames[gpuSlot].queries[2], GL_TIMESTAMP);
        }
    }

    void TutorialRenderer::End(std::uint64_t externalBufferBytes, std::uint64_t externalTextureBytes)
    {
        if (!composited)
        {
            Composite();
        }
        Flush();
        if (gpuSlot >= 0)
        {
            glQueryCounter(gpuFrames[gpuSlot].queries[3], GL_TIMESTAMP);
            gpuFrames[gpuSlot].pending = true;
        }
        PerformanceProfiler::Get().SetResources(
            spriteAtlas.Bytes() + textAtlas.Bytes() +
                (overlayOnlyMode ? 0 : 1280ULL * 720 * 12 + 2ULL * 640 * 360 * 8) + 4 + externalTextureBytes,
            streamCapacity + std::uint64_t(terrainVertexCount) * sizeof(Vertex) + externalBufferBytes,
            labels.size());
    }

    void TutorialRenderer::BindGeometry(GLuint buffer)
    {
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, buffer);
        glEnableVertexAttribArray(4);
        glVertexAttribPointer(4,
                              1,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Vertex),
                              reinterpret_cast<void*>(9 * sizeof(float)));
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
        glVertexAttribPointer(1,
                              2,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Vertex),
                              reinterpret_cast<void*>(2 * sizeof(float)));
        glVertexAttribPointer(2,
                              4,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Vertex),
                              reinterpret_cast<void*>(4 * sizeof(float)));
        glVertexAttribPointer(3,
                              1,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Vertex),
                              reinterpret_cast<void*>(8 * sizeof(float)));
    }

    void TutorialRenderer::RecordDraw(GLsizei vertexCount, bool postPass, unsigned subcommands)
    {
        auto& profiler = PerformanceProfiler::Get();
        profiler.Count(PerfCounter::DrawCalls);
        profiler.Count(PerfCounter::DrawSubcommands, subcommands);
        profiler.Count(postPass     ? PerfCounter::PostDrawCalls
                       : composited ? PerfCounter::UIDrawCalls
                                    : PerfCounter::WorldDrawCalls);
        profiler.Count(PerfCounter::SubmittedVertices, vertexCount);
        if (worldDepth)
        {
            profiler.Count(PerfCounter::WorldTriangles, vertexCount / 3);
        }
    }

    void TutorialRenderer::Flush()
    {
        if (vertices.empty())
        {
            return;
        }
        ProfileScope scope(PerfStage::QueueSubmit);
        BindGeometry(vbo);
        std::size_t bytes = vertices.size() * sizeof(Vertex);
        if (streamCapacity < bytes)
        {
            streamCapacity = (std::max)(bytes, streamCapacity * 2);
        }
        // Orphan the old store so the GPU may finish the previous pass without a CPU wait.
        glBufferData(GL_ARRAY_BUFFER, streamCapacity, nullptr, GL_STREAM_DRAW);
        glBufferSubData(GL_ARRAY_BUFFER, 0, bytes, vertices.data());
        auto& profiler = PerformanceProfiler::Get();
        profiler.Count(PerfCounter::UploadedBytes, bytes);
        profiler.Count(PerfCounter::BufferUploads);
        profiler.Count(PerfCounter::QueueBatches, renderQueue.size());
        // Merge only adjacent compatible commands: alpha/depth ordering must remain unchanged.
        for (const auto& batch : renderQueue)
        {
            glBindTexture(GL_TEXTURE_2D, batch.texture);
            PerformanceProfiler::Get().Count(PerfCounter::TextureBinds);
            glDrawArrays(GL_TRIANGLES, batch.first, batch.count);
            RecordDraw(batch.count);
        }
        vertices.clear();
        renderQueue.clear();
    }

    void TutorialRenderer::Texture(const AtlasRegion& region)
    {
        activeRegion = region;
        active = region.texture ? region.texture : whiteRegion.texture;
    }

    const std::vector<Vec2>& TutorialRenderer::Circle(int segments)
    {
        segments = (std::max)(3, (std::min)(256, segments));
        auto found = circles.find(segments);
        if (found == circles.end())
        {
            std::vector<Vec2> points;
            points.reserve(segments + 1);
            for (int i = 0; i <= segments; ++i)
            {
                float angle = i * 6.2831853f / segments;
                points.push_back({std::cos(angle), std::sin(angle)});
            }
            found = circles.emplace(segments, std::move(points)).first;
        }
        return found->second;
    }

    bool TutorialRenderer::IsVisible(Vec2 pivot, Vec2 extent, Vec2 scale, float rotation, Vec2 offset) const
    {
        if (capturingTerrain)
        {
            return true;
        }
        float c = std::abs(std::cos(rotation)), s = std::abs(std::sin(rotation));
        float x = std::abs(extent.x * scale.x), y = std::abs(extent.y * scale.y);
        Vec2 radius(c * x + s * y, s * x + c * y);
        Vec2 centre = pivot + offset;
        return centre.x + radius.x >= 0 && centre.x - radius.x <= 1280 && centre.y + radius.y >= 0 &&
               centre.y - radius.y <= 720;
    }

    void TutorialRenderer::DrawStaticTerrain(const std::vector<Actor>& actors,
                                             std::uint64_t contentVersion,
                                             Vec2 cameraOffset,
                                             const std::function<void()>& build)
    {
        ProfileScope scope(PerfStage::StaticGeometry);
        std::uint64_t signature = contentVersion;
        auto mix = [&](std::uint64_t value)
        {
            signature ^= value + 0x9e3779b97f4a7c15ULL + (signature << 6) + (signature >> 2);
        };
        for (const auto& actor : actors)
        {
            mix(actor.GetId());
            mix(actor.GetRenderRevision());
        }
        Flush();
        if (!terrainValid || signature != terrainSignature)
        {
            capturingTerrain = true;
            terrainCaptureOffset = cameraOffset;
            build();
            capturingTerrain = false;
            terrainVertexCount = static_cast<GLsizei>(vertices.size());
            terrainRanges.clear();
            // Contiguous, depth-ordered ranges retain ordering while avoiding offscreen GPU work.
            constexpr GLsizei verticesPerRange = 64 * 6;
            for (GLint first = 0; first < terrainVertexCount; first += verticesPerRange)
            {
                GLsizei count = (std::min)(verticesPerRange, terrainVertexCount - first);
                Vec2 minimum(vertices[first].x, vertices[first].y), maximum = minimum;
                for (GLint i = first; i < first + count; ++i)
                {
                    minimum.x = (std::min)(minimum.x, vertices[i].x);
                    minimum.y = (std::min)(minimum.y, vertices[i].y);
                    maximum.x = (std::max)(maximum.x, vertices[i].x);
                    maximum.y = (std::max)(maximum.y, vertices[i].y);
                }
                terrainRanges.push_back({first, count, minimum, maximum});
            }
            BindGeometry(terrainVbo);
            glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);
            PerformanceProfiler::Get().Count(PerfCounter::StaticCacheRebuilds);
            PerformanceProfiler::Get().Count(PerfCounter::BufferUploads);
            PerformanceProfiler::Get().Count(PerfCounter::UploadedBytes, vertices.size() * sizeof(Vertex));
            vertices.clear();
            renderQueue.clear();
            terrainSignature = signature;
            terrainValid = true;
        }
        else
        {
            PerformanceProfiler::Get().Count(PerfCounter::StaticCacheHits);
        }
        visibleTerrainFirst.clear();
        visibleTerrainCounts.clear();
        GLsizei visibleVertices = 0;
        for (const auto& range : terrainRanges)
        {
            PerformanceProfiler::Get().Count(PerfCounter::TerrainRangesTested);
            Vec2 low = range.minimum + cameraOffset, high = range.maximum + cameraOffset;
            if (high.x < 0 || low.x > 1280 || high.y < 0 || low.y > 720)
            {
                PerformanceProfiler::Get().Count(PerfCounter::TerrainRangesCulled);
                continue;
            }
            visibleTerrainFirst.push_back(range.first);
            visibleTerrainCounts.push_back(range.count);
            visibleVertices += range.count;
        }
        if (worldDepth)
        {
            glUniform1i(glGetUniformLocation(program, "depthMode"), 1);
            glEnable(GL_DEPTH_TEST);
        }
        if (!visibleTerrainFirst.empty())
        {
            BindGeometry(terrainVbo);
            glUniform2f(glGetUniformLocation(program, "drawOffset"), cameraOffset.x, cameraOffset.y);
            glBindTexture(GL_TEXTURE_2D, whiteRegion.texture);
            PerformanceProfiler::Get().Count(PerfCounter::TextureBinds);
            glMultiDrawArrays(GL_TRIANGLES,
                              visibleTerrainFirst.data(),
                              visibleTerrainCounts.data(),
                              static_cast<GLsizei>(visibleTerrainFirst.size()));
            RecordDraw(visibleVertices, false, static_cast<unsigned>(visibleTerrainFirst.size()));
            glUniform2f(glGetUniformLocation(program, "drawOffset"), 0, 0);
        }
        BindGeometry(vbo);
        if (worldDepth)
        {
            glUniform1i(glGetUniformLocation(program, "depthMode"), 2);
        }
    }

    void TutorialRenderer::DrainGPUQueries()
    {
        if (!PerformanceProfiler::Get().Enabled())
        {
            return;
        }
        for (auto& frame : gpuFrames)
        {
            if (!frame.pending)
            {
                continue;
            }
            GLint available = GL_FALSE;
            glGetQueryObjectiv(frame.queries[3], GL_QUERY_RESULT_AVAILABLE, &available);
            if (!available)
            {
                PerformanceProfiler::Get().Count(PerfCounter::GPUQueryPending);
                continue;
            }
            GLuint64 stamps[4] = {};
            for (int i = 0; i < 4; ++i)
            {
                glGetQueryObjectui64v(frame.queries[i], GL_QUERY_RESULT, &stamps[i]);
            }
            PerformanceProfiler::Get().GPUResult(frame.frame,
                                                 (stamps[1] - stamps[0]) / 1000000.0,
                                                 (stamps[2] - stamps[1]) / 1000000.0,
                                                 (stamps[3] - stamps[2]) / 1000000.0);
            if (frame.worldDepth)
            {
                GLuint64 stamps[5] = {};
                for (int i = 0; i < 5; ++i)
                {
                    glGetQueryObjectui64v(frame.queries[4 + i], GL_QUERY_RESULT, &stamps[i]);
                }
                for (int i = 0; i < 4; ++i)
                {
                    passSums[i] += (stamps[i + 1] - stamps[i]) / 1000000.0;
                }
                if (++passSamples >= 60)
                {
                    std::ostringstream out;
                    out << "{\"event\":\"world_pass_gpu_window\",\"samples\":" << passSamples
                        << ",\"last_frame\":" << frame.frame;
                    const char* names[] = {"ground_ms", "opaque_mesh_ms", "billboard_ms", "transparent_ms"};
                    for (int i = 0; i < 4; ++i)
                    {
                        out << ",\"" << names[i] << "\":" << passSums[i] / passSamples;
                        passSums[i] = 0;
                    }
                    out << "}";
                    PerformanceProfiler::Get().WorldEvent(out.str());
                    passSamples = 0;
                }
            }
            frame.pending = false;
        }
    }

    void TutorialRenderer::PushActorTransform(Vec2 pivot, Vec2 scale, float rotation, Vec2 offset)
    {
        actorTransforms.push_back({pivot, scale, offset, std::cos(rotation), std::sin(rotation)});
    }

    void TutorialRenderer::PopActorTransform()
    {
        if (!actorTransforms.empty())
        {
            actorTransforms.pop_back();
        }
    }

    void TutorialRenderer::Push(Vec2 p, Vec2 uv, Color c, float material)
    {
        for (auto it = actorTransforms.rbegin(); it != actorTransforms.rend(); ++it)
        {
            Vec2 local = p - it->pivot;
            local = {local.x * it->scale.x, local.y * it->scale.y};
            p = it->pivot + it->offset +
                Vec2(local.x * it->cosine - local.y * it->sine, local.x * it->sine + local.y * it->cosine);
        }
        if (capturingTerrain)
        {
            p = p - terrainCaptureOffset;
        }
        if (material == 0)
        {
            uv = activeRegion.origin + Vec2(uv.x * activeRegion.span.x, uv.y * activeRegion.span.y);
        }
        if (renderQueue.empty() || renderQueue.back().texture != active)
        {
            renderQueue.push_back({active, static_cast<GLint>(vertices.size()), 0});
        }
        ++renderQueue.back().count;
        float depth = 0;
        if (worldDepth && !capturingTerrain)
        {
            float feet = actorTransforms.empty() ? p.y : actorTransforms.front().pivot.y;
            depth = -(feet - 365) * .612372436f / (19.5f * 256) + (p.y - feet) * .5f / (47.76505f * 256);
            // Ground effects are reconstructed on the plane and lifted slightly to avoid z-fighting.
            if (groundEffects)
            {
                depth = -(p.y - 365) * .612372436f / (19.5f * 256) - .00001f;
            }
        }
        vertices.push_back({p.x, p.y, uv.x, uv.y, c.r, c.g, c.b, c.a, material, depth, transparentEffect});
    }

    void TutorialRenderer::MaterialQuad(Vec2 a,
                                        Vec2 b,
                                        Vec2 c,
                                        Vec2 d,
                                        Color color,
                                        int material,
                                        Vec2 origin,
                                        Vec2 span)
    {
        float m = static_cast<float>(material);
        Vec2 u = origin, v = origin + Vec2(span.x, 0), w = origin + span, z = origin + Vec2(0, span.y);
        Push(a, u, color, m);
        Push(b, v, color, m);
        Push(c, w, color, m);
        Push(a, u, color, m);
        Push(c, w, color, m);
        Push(d, z, color, m);
    }

    void TutorialRenderer::SoftEllipse(Vec2 p, float rx, float ry, Color color)
    {
        bool previousGround = groundEffects;
        groundEffects = true;
        Color edge = color;
        edge.a = 0;
        const auto& points = Circle(40);
        for (std::size_t i = 0; i + 1 < points.size(); ++i)
        {
            Push(p, {}, color, -1);
            Push(p + Vec2(points[i].x * rx, points[i].y * ry), {}, edge, -1);
            Push(p + Vec2(points[i + 1].x * rx, points[i + 1].y * ry), {}, edge, -1);
        }
        groundEffects = previousGround;
    }

    AtlasRegion TutorialRenderer::LoadCharacter(unsigned color,
                                                CharacterAppearance appearance,
                                                bool attacking)
    {
        const std::uint64_t key =
            (std::uint64_t(attacking) << 48) | (std::uint64_t(appearance) << 32) | color;
        auto it = sprites.find(key);
        if (it == sprites.end())
        {
            PerformanceProfiler::Get().Count(PerfCounter::ModelCacheMisses);
            bool playerSword = attacking && appearance == CharacterAppearance::Adventurer;
            int width = playerSword ? PlayerAttackCellWidth * 8 : CharacterSheetWidth;
            int height = playerSword ? PlayerAttackCellHeight * 8 : CharacterSheetHeight;
            auto pixels = modelCache.LoadOrCreate(
                (playerSword ? L"character_player_attack_v4_" : L"character_v3_") + std::to_wstring(key),
                width,
                height,
                [color, appearance, attacking]()
                {
                    return MakeCharacterSheet(color, appearance, attacking);
                });
            auto region = spriteAtlas.Add(width, height, pixels.data());
            it = sprites.emplace(key, region).first;
        }
        else
        {
            PerformanceProfiler::Get().Count(PerfCounter::ModelCacheHits);
        }
        return it->second;
    }

    void TutorialRenderer::Character(Vec2 feet,
                                     unsigned color,
                                     int direction,
                                     int frame,
                                     float alpha,
                                     CharacterAppearance appearance,
                                     float attackPhase)
    {
        if (worldDepth)
        {
            PerformanceProfiler::Get().Count(PerfCounter::Billboards);
        }
        bool attacking = attackPhase >= 0;
        Texture(LoadCharacter(color, appearance, attacking));
        if (attacking)
        {
            frame = (std::min)(7, int(attackPhase * 8));
        }
        Color tint(0xffffff, alpha);
        float u = (frame % 8) / 8.f, v = (direction % 8) / 8.f;
        bool playerSword = attacking && appearance == CharacterAppearance::Adventurer;
        float paddingX = playerSword ? PlayerAttackPaddingX : 0;
        float paddingY = playerSword ? PlayerAttackPaddingY : 0;
        float width = 64 + paddingX * 2, height = 80 + paddingY;
        Vec2 a = feet + Vec2(-32 - paddingX, -72 - paddingY);
        Vec2 b = a + Vec2(width, 0), c = a + Vec2(width, height), d = a + Vec2(0, height);
        Push(a, {u, v}, tint);
        Push(b, {u + .125f, v}, tint);
        Push(c, {u + .125f, v + .125f}, tint);
        Push(a, {u, v}, tint);
        Push(c, {u + .125f, v + .125f}, tint);
        Push(d, {u, v + .125f}, tint);
    }

    AtlasRegion TutorialRenderer::LoadModel(ModelKind kind)
    {
        auto found = models.find(kind);
        if (found != models.end())
        {
            PerformanceProfiler::Get().Count(PerfCounter::ModelCacheHits);
            return found->second;
        }
        PerformanceProfiler::Get().Count(PerfCounter::ModelCacheMisses);
        auto pixels = modelCache.LoadOrCreate(L"model_" + std::to_wstring(static_cast<int>(kind)),
                                              ModelCanvas::Width,
                                              ModelCanvas::Height,
                                              [kind]()
                                              {
                                                  return GenerateModel(kind);
                                              });

        auto region = spriteAtlas.Add(ModelCanvas::Width, ModelCanvas::Height, pixels.data());
        models.emplace(kind, region);
        return region;
    }

    AtlasRegion TutorialRenderer::LoadPlayerPortrait()
    {
        if (!playerPortrait.texture)
        {
            auto pixels = modelCache.LoadOrCreate(
                L"player_portrait_v1",
                128,
                128,
                []()
                {
                    const auto sheet = MakeCharacterSheet(0x517b7c, CharacterAppearance::Adventurer);
                    std::vector<unsigned char> portrait(128 * 128 * 4, 0);
                    for (int y = 0; y < 128; ++y)
                    {
                        for (int x = 0; x < 128; ++x)
                        {
                            float dx = x + .5f - 64, dy = y + .5f - 64;
                            float mask =
                                (std::max)(0.f, (std::min)(1.f, 63.5f - std::sqrt(dx * dx + dy * dy)));
                            if (mask <= 0)
                            {
                                continue;
                            }
                            // Front-facing head and shoulders, sampled from the same outfit as the player.
                            float sourceX = (16 + (x + .5f) * 32 / 128) * CharacterRasterScale;
                            float sourceY =
                                2 * CharacterCellHeight + (4 + (y + .5f) * 34 / 128) * CharacterRasterScale;
                            int ix = int(sourceX), iy = int(sourceY);
                            float fx = sourceX - ix, fy = sourceY - iy;
                            float alpha = 0, channels[3] = {};
                            for (int sy = 0; sy < 2; ++sy)
                            {
                                for (int sx = 0; sx < 2; ++sx)
                                {
                                    float weight = (sx ? fx : 1 - fx) * (sy ? fy : 1 - fy);
                                    std::size_t source = ((iy + sy) * CharacterSheetWidth + ix + sx) * 4;
                                    float coverage = sheet[source + 3] / 255.f * weight;
                                    alpha += coverage;
                                    for (int c = 0; c < 3; ++c)
                                    {
                                        channels[c] += sheet[source + c] * coverage;
                                    }
                                }
                            }
                            std::size_t target = (y * 128 + x) * 4;
                            if (alpha > 0)
                            {
                                for (int c = 0; c < 3; ++c)
                                {
                                    portrait[target + c] =
                                        static_cast<unsigned char>((std::min)(255.f, channels[c] / alpha));
                                }
                            }
                            portrait[target + 3] = static_cast<unsigned char>(alpha * mask * 255);
                        }
                    }
                    return portrait;
                });
            playerPortrait = spriteAtlas.Add(128, 128, pixels.data());
        }
        return playerPortrait;
    }

    void TutorialRenderer::PlayerPortrait(Vec2 centre, float radius)
    {
        Texture(LoadPlayerPortrait());
        Vec2 a = centre - Vec2(radius, radius), b = centre + Vec2(radius, -radius);
        Vec2 c = centre + Vec2(radius, radius), d = centre + Vec2(-radius, radius);
        Push(a, {0, 0}, Color());
        Push(b, {1, 0}, Color());
        Push(c, {1, 1}, Color());
        Push(a, {0, 0}, Color());
        Push(c, {1, 1}, Color());
        Push(d, {0, 1}, Color());
    }

    void TutorialRenderer::PrepareLevelAssets()
    {
        for (int index = 0; index < static_cast<int>(ModelKind::Count); ++index)
        {
            LoadModel(static_cast<ModelKind>(index));
        }

        LoadPlayerPortrait();
        // Warm all armor colors so equipping an item never generates a sprite sheet mid-frame.
        RpgProgress appearance;
        for (int tier = 0; tier <= 4; ++tier)
        {
            appearance.equipped[1].tier = tier;
            LoadCharacter(appearance.BodyColor(), CharacterAppearance::Adventurer);
            LoadCharacter(appearance.BodyColor(), CharacterAppearance::Adventurer, true);
        }
        for (auto appearance :
             {CharacterAppearance::Saha, CharacterAppearance::Hunter, CharacterAppearance::Raider})
        {
            LoadCharacter(0xb68e60, appearance, true);
        }
        LoadCharacter(0xc88b56, CharacterAppearance::Keeper);
        for (unsigned index = 1; index < static_cast<unsigned>(CharacterAppearance::Keeper); ++index)
        {
            LoadCharacter(0xb68e60, static_cast<CharacterAppearance>(index));
        }
    }

    std::wstring TutorialRenderer::CacheSummary() const
    {
        return L"모델 캐시: 로딩 " + std::to_wstring(modelCache.Loaded()) + L" / 생성 " +
               std::to_wstring(modelCache.Generated()) +
               (modelCache.WriteFailures() > 0 ? L" · 캐시 저장 실패: 폴더 쓰기 권한 확인" : L"");
    }

    void TutorialRenderer::Model(ModelKind kind, Vec2 feet, Vec2 scale, Color tint)
    {
        if (worldDepth)
        {
            PerformanceProfiler::Get().Count(PerfCounter::Billboards);
        }
        Texture(LoadModel(kind));
        Vec2 a = feet + Vec2(-80 * scale.x, -180 * scale.y);
        Vec2 b = a + Vec2(160 * scale.x, 0);
        Vec2 c = a + Vec2(160 * scale.x, 192 * scale.y);
        Vec2 d = a + Vec2(0, 192 * scale.y);
        Push(a, {0, 0}, tint);
        Push(b, {1, 0}, tint);
        Push(c, {1, 1}, tint);
        Push(a, {0, 0}, tint);
        Push(c, {1, 1}, tint);
        Push(d, {0, 1}, tint);
    }

    void TutorialRenderer::Triangle(Vec2 a, Vec2 b, Vec2 c, Color color)
    {
        Push(a, {}, color, -1);
        Push(b, {}, color, -1);
        Push(c, {}, color, -1);
    }

    void TutorialRenderer::Quad(Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color color)
    {
        Triangle(a, b, c, color);
        Triangle(a, c, d, color);
    }

    void TutorialRenderer::Rect(float x, float y, float w, float h, Color c)
    {
        Quad({x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}, c);
    }

    void TutorialRenderer::Ellipse(Vec2 p, float rx, float ry, Color c, int segments)
    {
        const auto& points = Circle(segments);
        for (std::size_t i = 0; i + 1 < points.size(); ++i)
        {
            Triangle(p,
                     p + Vec2(points[i].x * rx, points[i].y * ry),
                     p + Vec2(points[i + 1].x * rx, points[i + 1].y * ry),
                     c);
        }
    }

    void TutorialRenderer::Line(Vec2 a, Vec2 b, float width, Color c)
    {
        Vec2 d = b - a;
        float len = std::sqrt(d.x * d.x + d.y * d.y);
        if (len < .001f)
        {
            return;
        }
        Vec2 n(-d.y / len * width * .5f, d.x / len * width * .5f);
        Quad(a + n, b + n, b - n, a - n, c);
    }

    TutorialRenderer::Label TutorialRenderer::MakeLabel(const std::wstring& text, int size)
    {
        ProfileScope scope(PerfStage::TextRasterize);
        Label result;
        HDC dc = CreateCompatibleDC(nullptr);
        if (!dc)
        {
            return result;
        }
        HFONT font = CreateFontW(-size,
                                 0,
                                 0,
                                 0,
                                 FW_MEDIUM,
                                 FALSE,
                                 FALSE,
                                 FALSE,
                                 DEFAULT_CHARSET,
                                 OUT_DEFAULT_PRECIS,
                                 CLIP_DEFAULT_PRECIS,
                                 ANTIALIASED_QUALITY,
                                 DEFAULT_PITCH,
                                 L"Malgun Gothic");
        HGDIOBJ oldFont = SelectObject(dc, font);
        SIZE extent = {};
        GetTextExtentPoint32W(dc, text.c_str(), static_cast<int>(text.size()), &extent);
        result.width = (std::max)(1, static_cast<int>(extent.cx) + 4);
        result.height = (std::max)(size + 8, static_cast<int>(extent.cy) + 4);
        BITMAPINFO info = {};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = result.width;
        info.bmiHeader.biHeight = -result.height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        void* bits = nullptr;
        HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (bitmap && bits)
        {
            HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
            PatBlt(dc, 0, 0, result.width, result.height, BLACKNESS);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(255, 255, 255));
            TextOutW(dc, 1, 1, text.c_str(), static_cast<int>(text.size()));
            GdiFlush();
            const unsigned char* src = static_cast<unsigned char*>(bits);
            std::vector<unsigned char> pixels(result.width * result.height * 4);
            for (size_t i = 0; i < pixels.size(); i += 4)
            {
                pixels[i] = pixels[i + 1] = pixels[i + 2] = 255;
                pixels[i + 3] = (std::max)(src[i], (std::max)(src[i + 1], src[i + 2]));
            }
            result.region = textAtlas.Add(result.width, result.height, pixels.data());
            SelectObject(dc, oldBitmap);
        }
        if (bitmap)
        {
            DeleteObject(bitmap);
        }
        SelectObject(dc, oldFont);
        if (font)
        {
            DeleteObject(font);
        }
        DeleteDC(dc);
        return result;
    }

    void TutorialRenderer::Text(float x,
                                float y,
                                const std::wstring& text,
                                int size,
                                Color color,
                                bool centred)
    {
        auto key = std::make_pair(size, text);
        auto found = labels.find(key);
        if (found == labels.end())
        {
            PerformanceProfiler::Get().Count(PerfCounter::TextCacheMisses);
            // Texture storage cannot be recycled while queued commands still refer to it.
            if (labels.size() >= 512 || textAtlas.PageCount() >= 4)
            {
                Flush();
                textAtlas.Clear();
                labels.clear();
                Texture(whiteRegion);
                PerformanceProfiler::Get().Count(PerfCounter::TextCacheResets);
            }
            found = labels.emplace(key, MakeLabel(text, size)).first;
        }
        else
        {
            PerformanceProfiler::Get().Count(PerfCounter::TextCacheHits);
        }
        const Label& l = found->second;
        if (!l.region.texture)
        {
            return;
        }
        Texture(l.region);
        if (centred)
        {
            x -= l.width * .5f;
        }
        Vec2 a(x, y), b(x + l.width, y), c(x + l.width, y + l.height), d(x, y + l.height);
        Push(a, {0, 0}, color);
        Push(b, {1, 0}, color);
        Push(c, {1, 1}, color);
        Push(a, {0, 0}, color);
        Push(c, {1, 1}, color);
        Push(d, {0, 1}, color);
    }

    void TutorialRenderer::TextBlock(float x,
                                     float y,
                                     int maxWidth,
                                     const std::wstring& text,
                                     int size,
                                     Color color)
    {
        auto key = std::make_pair(size, std::to_wstring(maxWidth) + L":" + text);
        auto found = wrapped.find(key);
        if (found == wrapped.end())
        {
            ProfileScope scope(PerfStage::TextLayout);
            std::vector<std::wstring> lines;
            HDC dc = CreateCompatibleDC(nullptr);
            if (!dc)
            {
                Text(x, y, text, size, color);
                return;
            }
            HFONT font = CreateFontW(-size,
                                     0,
                                     0,
                                     0,
                                     FW_MEDIUM,
                                     FALSE,
                                     FALSE,
                                     FALSE,
                                     DEFAULT_CHARSET,
                                     OUT_DEFAULT_PRECIS,
                                     CLIP_DEFAULT_PRECIS,
                                     ANTIALIASED_QUALITY,
                                     DEFAULT_PITCH,
                                     L"Malgun Gothic");
            HGDIOBJ old = SelectObject(dc, font);
            size_t offset = 0;
            while (offset < text.size())
            {
                int count = 0;
                SIZE extent = {};
                GetTextExtentExPointW(dc,
                                      text.c_str() + offset,
                                      static_cast<int>(text.size() - offset),
                                      maxWidth,
                                      &count,
                                      nullptr,
                                      &extent);
                count = (std::max)(1, count);
                if (offset + count < text.size())
                {
                    int space = count - 1;
                    while (space > count / 2 && text[offset + space] != L' ')
                    {
                        --space;
                    }
                    if (text[offset + space] == L' ')
                    {
                        count = space;
                    }
                }
                lines.push_back(text.substr(offset, count));
                offset += count;
                while (offset < text.size() && text[offset] == L' ')
                {
                    ++offset;
                }
            }
            SelectObject(dc, old);
            DeleteObject(font);
            DeleteDC(dc);
            if (wrapped.size() > 256)
            {
                wrapped.clear();
            }
            found = wrapped.emplace(key, std::move(lines)).first;
        }
        for (const auto& line : found->second)
        {
            Text(x, y, line, size, color);
            y += size + 9;
        }
    }
} // namespace tutorial
