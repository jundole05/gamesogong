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
        hitOverlay = glGetUniformLocation(program, "hitOverlay");
        glGenBuffers(1, &instanceBuffer);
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
        glDeleteBuffers(1, &instanceBuffer);
        instanceBuffer = 0;
        textures.Shutdown();
        if (program)
        {
            glDeleteProgram(program);
        }
        program = 0;
        hitOverlay = -1;
        bufferBytes = instanceBytes = 0;
    }

    void MeshRenderer::Draw(const Asset& asset,
                            const Pose& pose,
                            const Mat4& instance,
                            const Mat4& camera,
                            Vec3 eye,
                            float brightness,
                            std::array<float, 4> tint,
                            std::array<float, 4> silhouette,
                            const NodeVisibility* visibility,
                            float flash)
    {
        using namespace tutorial;
        ProfileScope scope(PerfStage::SkeletalRender);
        bool hidden = silhouette[3] > 0;
        glUseProgram(program);
        glEnable(GL_DEPTH_TEST);
        if (hidden)
        {
            // Only where something is in front; stencil keeps overlapping parts from stacking alpha.
            glDepthMask(GL_FALSE);
            glDepthFunc(GL_GREATER);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glEnable(GL_STENCIL_TEST);
            glStencilMask(0xff);
            glStencilFunc(GL_NOTEQUAL, 1, 0xff);
            glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
        }
        else
        {
            glDepthMask(GL_TRUE);
            glDepthFunc(GL_LEQUAL);
            glDisable(GL_BLEND);
        }
        auto uniform = [&](const char* name)
        {
            return glGetUniformLocation(program, name);
        };
        glUniform1i(uniform("silhouette"), hidden);
        glUniform1f(uniform("silhouetteBias"), SilhouetteGapMetres / 256);
        glUniform4fv(uniform("silhouetteColor"), 1, silhouette.data());
        glUniform1i(uniform("instanced"), 0);
        glUniform1i(uniform("soilMode"), 0);
        glUniform1i(uniform("tintEnabled"), 1);
        glUniform4fv(uniform("drawTint"), 1, tint.data());
        glUniform4f(hitOverlay, 1, 1, 1, flash);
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
            if (visibility && !visibility->Allows(asset, p.node))
            {
                continue;
            }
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
            if (p.doubleSided && !hidden)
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
        if (hidden)
        {
            glDisable(GL_STENCIL_TEST);
            glDepthFunc(GL_LEQUAL);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
            glUniform1i(uniform("silhouette"), 0);
        }
        for (int i = 0; i < 3; ++i)
        {
            glBindSampler(i, 0);
        }
        glActiveTexture(GL_TEXTURE0);
    }

    void MeshRenderer::DrawInstances(const Asset& asset,
                                     const Pose& bind,
                                     int primitive,
                                     const std::vector<MeshInstance>& instances,
                                     const Mat4& camera,
                                     Vec3 eye,
                                     bool tintMaterial,
                                     bool transparent,
                                     bool soil)
    {
        if (instances.empty())
        {
            return;
        }
        const auto& p = asset.primitives[primitive];
        const auto& gpu = geometry[primitive];
        glUseProgram(program);
        auto uniform = [&](const char* name)
        {
            return glGetUniformLocation(program, name);
        };
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(transparent ? GL_FALSE : GL_TRUE);
        if (transparent)
        {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
        else
        {
            glDisable(GL_BLEND);
        }
        if (p.doubleSided)
        {
            glDisable(GL_CULL_FACE);
        }
        else
        {
            glEnable(GL_CULL_FACE);
        }
        glUniform1i(uniform("instanced"), 1);
        glUniform4f(hitOverlay, 1, 1, 1, 0);
        glUniform1i(uniform("silhouette"), 0);
        glUniform1i(uniform("instanceColor"), tintMaterial);
        glUniform1i(uniform("skinned"), 0);
        glUniform1i(uniform("ground"), 0);
        glUniform1i(uniform("tintEnabled"), 0);
        glUniform1i(uniform("soilMode"), soil);
        glUniformMatrix4fv(uniform("viewProjection"), 1, GL_FALSE, camera.m);
        glUniformMatrix4fv(uniform("meshTransform"), 1, GL_FALSE, bind.global[p.node].m);
        glUniform3f(uniform("eye"), eye.x, eye.y, eye.z);
        glUniform4fv(uniform("baseColor"), 1, p.color.data());
        glUniform1f(uniform("roughness"), p.roughness);
        glUniform1f(uniform("metallic"), p.metallic);
        textures.Bind(p);
        glUniform1i(uniform("baseMap"), 0);
        glUniform1i(uniform("normalMap"), 1);
        glUniform1i(uniform("mrMap"), 2);
        glUniform1i(uniform("hasBase"), p.baseTexture >= 0);
        glUniform1i(uniform("hasNormal"), p.normalTexture >= 0);
        glUniform1i(uniform("hasMR"), p.mrTexture >= 0);
        glUniform1f(uniform("normalScale"), p.normalScale);
        glBindVertexArray(gpu.vao);
        glBindBuffer(GL_ARRAY_BUFFER, instanceBuffer);
        instanceBytes = instances.size() * sizeof(MeshInstance);
        glBufferData(GL_ARRAY_BUFFER,
                     instances.size() * sizeof(MeshInstance),
                     instances.data(),
                     GL_STREAM_DRAW);
        for (int c = 0; c < 4; ++c)
        {
            glEnableVertexAttribArray(6 + c);
            glVertexAttribPointer(6 + c,
                                  4,
                                  GL_FLOAT,
                                  GL_FALSE,
                                  sizeof(MeshInstance),
                                  reinterpret_cast<void*>(c * 4 * sizeof(float)));
            glVertexAttribDivisor(6 + c, 1);
        }
        glEnableVertexAttribArray(10);
        glEnableVertexAttribArray(11);
        glVertexAttribPointer(10,
                              4,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(MeshInstance),
                              reinterpret_cast<void*>(offsetof(MeshInstance, tint)));
        glVertexAttribPointer(11,
                              4,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(MeshInstance),
                              reinterpret_cast<void*>(offsetof(MeshInstance, edges)));
        glVertexAttribDivisor(10, 1);
        glVertexAttribDivisor(11, 1);
        glDrawElementsInstanced(GL_TRIANGLES, gpu.count, GL_UNSIGNED_INT, nullptr, GLsizei(instances.size()));
        using namespace tutorial;
        auto& profiler = PerformanceProfiler::Get();
        profiler.Count(PerfCounter::DrawCalls);
        profiler.Count(PerfCounter::WorldDrawCalls);
        profiler.Count(PerfCounter::MeshDrawCalls);
        profiler.Count(PerfCounter::DrawSubcommands);
        profiler.Count(PerfCounter::WorldTriangles, std::uint64_t(gpu.count / 3) * instances.size());
        profiler.Count(PerfCounter::SubmittedVertices, p.referencedVertices * instances.size());
        profiler.Count(PerfCounter::UploadedBytes, instances.size() * sizeof(MeshInstance));
        profiler.Count(PerfCounter::BufferUploads);
        profiler.Count(PerfCounter::TextureBinds, 3);
        for (int i = 0; i < 3; ++i)
        {
            glBindSampler(i, 0);
        }
        glActiveTexture(GL_TEXTURE0);
        glDisable(GL_CULL_FACE);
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
            if (item.silhouette[3] > 0)
            {
                item.renderer->Draw(*item.asset,
                                    *item.pose,
                                    item.transform,
                                    camera,
                                    eye,
                                    brightness,
                                    item.tint,
                                    item.silhouette,
                                    item.visibility);
            }
        }
        for (const auto& item : items)
        {
            item.renderer->Draw(*item.asset,
                                *item.pose,
                                item.transform,
                                camera,
                                eye,
                                brightness,
                                item.tint,
                                {{0, 0, 0, 0}},
                                item.visibility,
                                item.flash);
            if (item.category >= 0)
            {
                std::uint64_t primitives = 0, triangles = 0;
                for (const auto& primitive : item.asset->primitives)
                {
                    if (!item.visibility || item.visibility->Allows(*item.asset, primitive.node))
                    {
                        ++primitives;
                        triangles += primitive.indices.size() / 3;
                    }
                }
                tutorial::PerformanceProfiler::Get().WorldResource(
                    item.category,
                    1,
                    primitives * (item.silhouette[3] > 0 ? 2 : 1),
                    triangles * (item.silhouette[3] > 0 ? 2 : 1));
            }
        }
    }
} // namespace skeletal
