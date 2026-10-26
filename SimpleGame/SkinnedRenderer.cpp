#include "SkinnedRenderer.h"
#include "SkinnedShaders.h"
#include "PerformanceProfiler.h"
#include <cstddef>
#include <functional>

namespace skeletal
{
    bool MeshRenderer::Initialize(const Asset& source, std::wstring& error)
    {
        Shutdown();
        GLuint shaders[2] = {};
        const char* sources[] = {VertexShader, FragmentShader};
        bool valid = true;
        for (int i = 0; i < 2; ++i)
        {
            shaders[i] = glCreateShader(i == 0 ? GL_VERTEX_SHADER : GL_FRAGMENT_SHADER);
            glShaderSource(shaders[i], 1, &sources[i], nullptr);
            glCompileShader(shaders[i]);
            GLint ok = 0;
            glGetShaderiv(shaders[i], GL_COMPILE_STATUS, &ok);
            valid = valid && ok;
        }
        program = glCreateProgram();
        for (auto shader : shaders)
        {
            glAttachShader(program, shader);
        }
        glLinkProgram(program);
        GLint linked = 0;
        glGetProgramiv(program, GL_LINK_STATUS, &linked);
        for (auto shader : shaders)
        {
            glDeleteShader(shader);
        }
        if (!valid || !linked || !textures.Initialize(source, error))
        {
            if (error.empty())
            {
                error = L"3D 메시 셰이더 초기화에 실패했습니다.";
            }
            Shutdown();
            return false;
        }
        for (const auto& primitive : source.primitives)
        {
            Geometry gpu;
            const auto& vertices = primitive.vertices;
            const auto& indices = primitive.indices;
            gpu.count = GLsizei(indices.size());
            bufferBytes += vertices.size() * sizeof(SkinVertex) + indices.size() * sizeof(std::uint32_t);
            glGenVertexArrays(1, &gpu.vao);
            glGenBuffers(1, &gpu.vbo);
            glGenBuffers(1, &gpu.ebo);
            glBindVertexArray(gpu.vao);
            glBindBuffer(GL_ARRAY_BUFFER, gpu.vbo);
            glBufferData(GL_ARRAY_BUFFER,
                         vertices.size() * sizeof(SkinVertex),
                         vertices.data(),
                         GL_STATIC_DRAW);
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

            geometry.push_back(gpu);
        }
        return true;
    }

    void MeshRenderer::Shutdown()
    {
        for (auto& gpu : geometry)
        {
            glDeleteVertexArrays(1, &gpu.vao);
            glDeleteBuffers(1, &gpu.vbo);
            glDeleteBuffers(1, &gpu.ebo);
        }
        geometry.clear();
        textures.Shutdown();
        if (program)
        {
            glDeleteProgram(program);
        }
        program = 0;
        bufferBytes = 0;
    }

    void MeshRenderer::Draw(const Asset& asset,
                            const Pose& pose,
                            const Mat4& instance,
                            const Mat4& camera,
                            Vec3 eye,
                            float brightness)
    {
        using namespace tutorial;
        ProfileScope scope(PerfStage::SkeletalRender);
        glUseProgram(program);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LEQUAL);
        glDisable(GL_BLEND);
        auto uniform = [&](const char* name)
        {
            return glGetUniformLocation(program, name);
        };
        glUniformMatrix4fv(uniform("viewProjection"), 1, GL_FALSE, camera.m);
        glUniformMatrix4fv(uniform("instanceTransform"), 1, GL_FALSE, instance.m);
        glUniform3f(uniform("eye"), eye.x, eye.y, eye.z);
        glUniform1i(uniform("ground"), 0);
        glUniform1i(uniform("baseMap"), 0);
        glUniform1i(uniform("normalMap"), 1);
        glUniform1i(uniform("mrMap"), 2);
        for (size_t i = 0; i < geometry.size(); ++i)
        {
            const auto& p = asset.primitives[i];
            const Mat4& mesh = pose.global[p.node];
            glUniformMatrix4fv(uniform("meshTransform"), 1, GL_FALSE, mesh.m);
            glUniform1i(uniform("skinned"), p.skin >= 0);
            if (p.skin >= 0)
            {
                const auto& skin = asset.skins[p.skin];
                Mat4 inverse;
                if (!Inverse(mesh, inverse))
                {
                    continue;
                }
                std::array<Mat4, MaxJoints> joints;
                for (size_t j = 0; j < skin.joints.size(); ++j)
                {
                    joints[j] = inverse * pose.global[skin.joints[j]] * skin.inverseBind[j];
                }
                glUniformMatrix4fv(uniform("jointMatrices"),
                                   GLsizei(skin.joints.size()),
                                   GL_FALSE,
                                   joints[0].m);
            }
            if (p.doubleSided)
            {
                glDisable(GL_CULL_FACE);
            }
            else
            {
                glEnable(GL_CULL_FACE);
            }
            textures.Bind(p);
            glUniform1i(uniform("hasBase"), p.baseTexture >= 0);
            glUniform1i(uniform("hasNormal"), p.normalTexture >= 0);
            glUniform1i(uniform("hasMR"), p.mrTexture >= 0);
            glUniform1f(uniform("normalScale"), p.normalScale);
            glUniform4f(uniform("baseColor"),
                        p.color[0] * brightness,
                        p.color[1] * brightness,
                        p.color[2] * brightness,
                        p.color[3]);
            glUniform1f(uniform("roughness"), p.roughness);
            glUniform1f(uniform("metallic"), p.metallic);
            glBindVertexArray(geometry[i].vao);
            glDrawElements(GL_TRIANGLES, geometry[i].count, GL_UNSIGNED_INT, nullptr);
            auto& profiler = PerformanceProfiler::Get();
            profiler.Count(PerfCounter::DrawCalls);
            profiler.Count(PerfCounter::DrawSubcommands);
            profiler.Count(PerfCounter::WorldDrawCalls);
            profiler.Count(PerfCounter::SubmittedVertices, p.referencedVertices);
            profiler.Count(PerfCounter::WorldTriangles, geometry[i].count / 3);
            profiler.Count(PerfCounter::MeshDrawCalls);
            profiler.Count(PerfCounter::TextureBinds, 3);
        }
        glDisable(GL_CULL_FACE);
        for (int i = 0; i < 3; ++i)
        {
            glBindSampler(i, 0);
        }
        glActiveTexture(GL_TEXTURE0);
    }

    void DrawMeshes(std::vector<MeshDraw>& items, const Mat4& camera, Vec3 eye, float brightness)
    {
        std::stable_sort(items.begin(),
                         items.end(),
                         [](const MeshDraw& a, const MeshDraw& b)
                         {
                             return std::less<MeshRenderer*>()(a.renderer, b.renderer);
                         });
        for (const auto& item : items)
        {
            item.renderer->Draw(*item.asset, *item.pose, item.transform, camera, eye, brightness);
        }
    }
} // namespace skeletal
