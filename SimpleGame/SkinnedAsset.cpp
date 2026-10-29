#define _CRT_SECURE_NO_WARNINGS
#define CGLTF_IMPLEMENTATION
#include "Dependencies/cgltf/cgltf.h"
#include "SkinnedAsset.h"
#include <windows.h>
#include <functional>
#include <memory>
#include <stdexcept>
#include <limits>

namespace skeletal
{
    namespace
    {
        std::wstring Wide(const char* text)
        {
            if (!text)
            {
                return L"";
            }
            int count = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
            if (count <= 0)
            {
                return L"";
            }
            std::wstring result(count, L'\0');
            MultiByteToWideChar(CP_UTF8, 0, text, -1, &result[0], count);
            result.pop_back();
            return result;
        }

        void Require(bool condition, const char* message)
        {
            if (!condition)
            {
                throw std::runtime_error(message);
            }
        }

        cgltf_accessor* Attribute(const cgltf_primitive& primitive, cgltf_attribute_type type)
        {
            for (cgltf_size i = 0; i < primitive.attributes_count; ++i)
            {
                if (primitive.attributes[i].type == type && primitive.attributes[i].index == 0)
                {
                    return primitive.attributes[i].data;
                }
            }
            return nullptr;
        }

        void ReadFloat(const cgltf_accessor* accessor, std::size_t index, float* output, int count)
        {
            Require(accessor && !accessor->is_sparse &&
                        cgltf_accessor_read_float(accessor, index, output, count),
                    "속성 읽기 실패 또는 sparse 속성입니다.");
            for (int i = 0; i < count; ++i)
            {
                Require(std::isfinite(output[i]), "유한하지 않은 속성 값입니다.");
            }
        }

        // Some static GLBs omit TANGENT. Derive a frame from their indexed UV0 triangles once at load.
        // Existing exported tangents (including skinned characters) are kept unchanged.
        void GenerateTangents(Primitive& primitive)
        {
            std::vector<Vec3> tangents(primitive.vertices.size()), bitangents(primitive.vertices.size());
            for (size_t i = 0; i < primitive.indices.size(); i += 3)
            {
                const auto& a = primitive.vertices[primitive.indices[i]];
                const auto& b = primitive.vertices[primitive.indices[i + 1]];
                const auto& c = primitive.vertices[primitive.indices[i + 2]];
                Vec3 e1 = b.position - a.position, e2 = c.position - a.position;
                float u1 = b.uv[0] - a.uv[0], v1 = b.uv[1] - a.uv[1];
                float u2 = c.uv[0] - a.uv[0], v2 = c.uv[1] - a.uv[1];
                float determinant = u1 * v2 - u2 * v1;
                if (std::abs(determinant) < 1e-8f)
                {
                    continue;
                }
                Vec3 tangent = (e1 * v2 - e2 * v1) * (1 / determinant);
                Vec3 bitangent = (e2 * u1 - e1 * u2) * (1 / determinant);
                for (size_t k = i; k < i + 3; ++k)
                {
                    auto index = primitive.indices[k];
                    tangents[index] = tangents[index] + tangent;
                    bitangents[index] = bitangents[index] + bitangent;
                }
            }
            for (size_t i = 0; i < primitive.vertices.size(); ++i)
            {
                auto& vertex = primitive.vertices[i];
                Vec3 normal = Normalize(vertex.normal);
                Vec3 tangent = tangents[i] - normal * Dot(normal, tangents[i]);
                if (Dot(tangent, tangent) < 1e-12f)
                {
                    Vec3 axis = std::abs(normal.y) < .9f ? Vec3(0, 1, 0) : Vec3(1, 0, 0);
                    tangent = Cross(axis, normal);
                }
                tangent = Normalize(tangent);
                vertex.tangent[0] = tangent.x;
                vertex.tangent[1] = tangent.y;
                vertex.tangent[2] = tangent.z;
                vertex.tangent[3] = Dot(Cross(normal, tangent), bitangents[i]) < 0 ? -1.f : 1.f;
            }
        }
    } // namespace

    bool Asset::Load(const std::wstring& path, std::wstring& error)
    {
        *this = Asset();
        HANDLE file = CreateFileW(path.c_str(),
                                  GENERIC_READ,
                                  FILE_SHARE_READ,
                                  nullptr,
                                  OPEN_EXISTING,
                                  FILE_ATTRIBUTE_NORMAL,
                                  nullptr);
        if (file == INVALID_HANDLE_VALUE)
        {
            error = L"GLB를 열 수 없습니다: " + path;
            return false;
        }
        LARGE_INTEGER size{};
        bool validSize =
            GetFileSizeEx(file, &size) && size.QuadPart > 20 && size.QuadPart <= 512LL * 1024 * 1024;
        std::vector<unsigned char> bytes(validSize ? std::size_t(size.QuadPart) : 0);
        DWORD read = 0;
        bool readOk = validSize && ReadFile(file, bytes.data(), DWORD(bytes.size()), &read, nullptr) &&
                      read == bytes.size();
        CloseHandle(file);
        if (!readOk)
        {
            error = L"GLB 읽기 실패 또는 시험용 파일 크기 제한(512MB) 초과입니다.";
            return false;
        }
        cgltf_options options{};
        sourceBytes = bytes.size();
        cgltf_data* raw = nullptr;
        if (cgltf_parse(&options, bytes.data(), bytes.size(), &raw) != cgltf_result_success)
        {
            error = L"glTF 2.0 GLB 파싱에 실패했습니다.";
            return false;
        }
        std::unique_ptr<cgltf_data, decltype(&cgltf_free)> owner(raw, cgltf_free);
        try
        {
            Require(raw->file_type == cgltf_file_type_glb && raw->extensions_required_count == 0,
                    "필수 확장 없는 GLB만 지원합니다.");
            Require(raw->nodes_count > 0 && raw->nodes_count <= 512, "노드 수가 시험 범위를 벗어납니다.");
            for (cgltf_size i = 0; i < raw->buffers_count; ++i)
            {
                Require(!raw->buffers[i].uri, "외부 버퍼나 URI는 시험 로더에서 지원하지 않습니다.");
            }
            Require(cgltf_load_buffers(&options, raw, nullptr) == cgltf_result_success &&
                        cgltf_validate(raw) == cgltf_result_success,
                    "GLB 버퍼 또는 glTF 검증에 실패했습니다.");
            Require(raw->images_count <= 128 && raw->textures_count <= 256,
                    "스킨 또는 시험용 이미지/텍스처 수 제한이 맞지 않습니다.");
            for (cgltf_size i = 0; i < raw->images_count; ++i)
            {
                const auto& source = raw->images[i];
                Require(!source.uri && source.buffer_view && source.mime_type &&
                            std::string(source.mime_type) == "image/png" &&
                            source.buffer_view->size <= 64 * 1024 * 1024,
                        "GLB 내장 PNG 이미지만 지원합니다.");
                auto* begin = cgltf_buffer_view_data(source.buffer_view);
                Require(begin != nullptr, "내장 이미지 버퍼를 읽을 수 없습니다.");
                EmbeddedImage image;
                image.png.assign(begin, begin + source.buffer_view->size);
                images.push_back(std::move(image));
            }
            for (cgltf_size i = 0; i < raw->textures_count; ++i)
            {
                const auto& source = raw->textures[i];
                Require(source.image != nullptr, "텍스처의 기본 이미지가 없습니다.");
                Texture texture;
                texture.image = int(source.image - raw->images);
                if (source.sampler)
                {
                    const auto& sampler = *source.sampler;
                    if (sampler.min_filter)
                    {
                        texture.minFilter = int(sampler.min_filter);
                    }
                    if (sampler.mag_filter)
                    {
                        texture.magFilter = int(sampler.mag_filter);
                    }
                    texture.wrapS = int(sampler.wrap_s);
                    texture.wrapT = int(sampler.wrap_t);
                }
                textures.push_back(texture);
            }
            nodes.resize(raw->nodes_count);
            for (cgltf_size i = 0; i < raw->nodes_count; ++i)
            {
                const auto& source = raw->nodes[i];
                auto& node = nodes[i];
                node.name = source.name ? source.name : "";
                node.parent = source.parent ? int(source.parent - raw->nodes) : -1;
                node.hasMatrix = source.has_matrix != 0;
                if (node.hasMatrix)
                {
                    std::copy(source.matrix, source.matrix + 16, node.matrix.m);
                }
                if (source.has_translation)
                {
                    node.bind.translation = {source.translation[0],
                                             source.translation[1],
                                             source.translation[2]};
                }
                if (source.has_rotation)
                {
                    node.bind.rotation = Normalize(
                        {source.rotation[0], source.rotation[1], source.rotation[2], source.rotation[3]});
                }
                if (source.has_scale)
                {
                    node.bind.scale = {source.scale[0], source.scale[1], source.scale[2]};
                }
            }
            std::vector<int> visiting(nodes.size(), 0);
            std::function<void(int)> visit = [&](int i)
            {
                Require(visiting[i] != 1, "노드 계층에 순환이 있습니다.");
                if (visiting[i] == 2)
                {
                    return;
                }
                visiting[i] = 1;
                if (nodes[i].parent >= 0)
                {
                    visit(nodes[i].parent);
                }
                visiting[i] = 2;
                order.push_back(i);
            };
            for (int i = 0; i < int(nodes.size()); ++i)
            {
                visit(i);
            }
            for (cgltf_size i = 0; i < raw->skins_count; ++i)
            {
                const auto& source = raw->skins[i];
                Require(source.joints_count > 0 && source.joints_count <= MaxJoints,
                        "GPU 스킨 관절 한도를 넘었습니다.");
                Require(!source.inverse_bind_matrices ||
                            source.inverse_bind_matrices->count == source.joints_count,
                        "inverse bind matrix 수가 관절 수와 다릅니다.");
                Skin skin;
                for (cgltf_size j = 0; j < source.joints_count; ++j)
                {
                    skin.joints.push_back(int(source.joints[j] - raw->nodes));
                    Mat4 matrix;
                    if (source.inverse_bind_matrices)
                    {
                        ReadFloat(source.inverse_bind_matrices, j, matrix.m, 16);
                    }
                    skin.inverseBind.push_back(matrix);
                }
                skins.push_back(std::move(skin));
            }
            std::vector<bool> active(nodes.size(), false);
            std::function<void(cgltf_node*)> activate = [&](cgltf_node* node)
            {
                std::size_t index = node - raw->nodes;
                if (active[index])
                {
                    return;
                }
                active[index] = true;
                for (cgltf_size i = 0; i < node->children_count; ++i)
                {
                    activate(node->children[i]);
                }
            };
            cgltf_scene* scene = raw->scene ? raw->scene : raw->scenes_count ? &raw->scenes[0] : nullptr;
            Require(scene != nullptr, "표시할 glTF 장면이 없습니다.");
            for (cgltf_size i = 0; i < scene->nodes_count; ++i)
            {
                activate(scene->nodes[i]);
            }
            for (cgltf_size i = 0; i < raw->nodes_count; ++i)
            {
                const auto& sourceNode = raw->nodes[i];
                if (!active[i] || !sourceNode.mesh)
                {
                    continue;
                }

                ++meshCount;
                for (cgltf_size p = 0; p < sourceNode.mesh->primitives_count; ++p)
                {
                    const auto& source = sourceNode.mesh->primitives[p];
                    Require(source.type == cgltf_primitive_type_triangles &&
                                !source.has_draco_mesh_compression && source.targets_count == 0,
                            "삼각형 선형 스키닝 메시만 지원합니다.");
                    auto* position = Attribute(source, cgltf_attribute_type_position);
                    auto* normal = Attribute(source, cgltf_attribute_type_normal);
                    auto* joints = Attribute(source, cgltf_attribute_type_joints);
                    auto* weights = Attribute(source, cgltf_attribute_type_weights);
                    auto* uv = Attribute(source, cgltf_attribute_type_texcoord);
                    auto* tangent = Attribute(source, cgltf_attribute_type_tangent);
                    Require(!uv || (position && uv->count == position->count && uv->type == cgltf_type_vec2),
                            "UV0 속성 규격이 맞지 않습니다.");
                    Require(!tangent || (position && tangent->count == position->count &&
                                         tangent->type == cgltf_type_vec4),
                            "탄젠트 속성 규격이 맞지 않습니다.");
                    Require(position && normal && position->count <= 4000000 &&
                                position->count == normal->count && position->type == cgltf_type_vec3 &&
                                normal->type == cgltf_type_vec3,
                            "POSITION/NORMAL 규격이 맞지 않습니다.");
                    Require(!sourceNode.skin ||
                                (joints && weights && position->count == joints->count &&
                                 position->count == weights->count && joints->type == cgltf_type_vec4 &&
                                 weights->type == cgltf_type_vec4),
                            "JOINTS_0/WEIGHTS_0 규격이 맞지 않습니다.");
                    Primitive primitive;
                    primitive.node = int(i);
                    primitive.skin = sourceNode.skin ? int(sourceNode.skin - raw->skins) : -1;
                    vertices += position->count;
                    Require(vertices <= 16000000, "시험 자산의 총 정점 한도를 넘었습니다.");
                    primitive.vertices.resize(position->count);
                    for (cgltf_size v = 0; v < position->count; ++v)
                    {
                        auto& vertex = primitive.vertices[v];
                        float xyz[3];
                        ReadFloat(position, v, xyz, 3);
                        vertex.position = {xyz[0], xyz[1], xyz[2]};
                        ReadFloat(normal, v, xyz, 3);
                        vertex.normal = {xyz[0], xyz[1], xyz[2]};
                        if (uv)
                        {
                            ReadFloat(uv, v, vertex.uv, 2);
                        }
                        if (tangent)
                        {
                            ReadFloat(tangent, v, vertex.tangent, 4);
                        }
                        if (sourceNode.skin)
                        {
                            cgltf_uint joint[4];
                            Require(!joints->is_sparse && cgltf_accessor_read_uint(joints, v, joint, 4),
                                    "joint 속성을 읽을 수 없습니다.");
                            ReadFloat(weights, v, vertex.weights, 4);
                            float sum = 0;
                            for (int k = 0; k < 4; ++k)
                            {
                                Require(joint[k] < skins[primitive.skin].joints.size() &&
                                            vertex.weights[k] >= 0,
                                        "관절 인덱스 또는 스킨 가중치가 잘못됐습니다.");
                                vertex.joints[k] = joint[k];
                                sum += vertex.weights[k];
                            }
                            Require(std::abs(sum - 1) < .02f, "스킨 가중치 합이 1이 아닙니다.");
                            for (float& weight : vertex.weights)
                            {
                                weight /= sum;
                            }
                        }
                    }
                    Require(!source.indices ||
                                (!source.indices->is_sparse && source.indices->type == cgltf_type_scalar),
                            "sparse 또는 scalar가 아닌 인덱스는 지원하지 않습니다.");
                    cgltf_size count = source.indices ? source.indices->count : position->count;
                    Require(count % 3 == 0 && count <= 24000000, "삼각형 인덱스 수가 잘못됐습니다.");
                    Require(triangles + count / 3 <= 32000000, "시험 자산의 총 삼각형 한도를 넘었습니다.");
                    primitive.indices.reserve(count);
                    std::vector<bool> referenced(primitive.vertices.size(), false);
                    for (cgltf_size v = 0; v < count; ++v)
                    {
                        cgltf_size index = source.indices ? cgltf_accessor_read_index(source.indices, v) : v;
                        Require(index < primitive.vertices.size(), "메시 인덱스 범위를 벗어났습니다.");
                        if (!referenced[index])
                        {
                            referenced[index] = true;
                            ++primitive.referencedVertices;
                        }
                        primitive.indices.push_back(static_cast<std::uint32_t>(index));
                    }
                    if (source.material)
                    {
                        const auto& material = *source.material;
                        Require(material.alpha_mode == cgltf_alpha_mode_opaque,
                                "시험 로더는 불투명 재질만 지원합니다.");
                        const auto& pbr = material.pbr_metallic_roughness;
                        std::copy(pbr.base_color_factor, pbr.base_color_factor + 4, primitive.color.begin());
                        primitive.roughness = pbr.roughness_factor;
                        primitive.metallic = pbr.metallic_factor;
                        primitive.doubleSided = material.double_sided != 0;
                        primitive.materialName = material.name ? material.name : "";
                        auto textureIndex = [&](const cgltf_texture_view& view)
                        {
                            if (!view.texture)
                            {
                                return -1;
                            }
                            Require(view.texcoord == 0 && !view.has_transform && uv,
                                    "텍스처는 변환 없는 TEXCOORD_0만 지원합니다.");
                            return int(view.texture - raw->textures);
                        };
                        primitive.baseTexture = textureIndex(pbr.base_color_texture);
                        primitive.mrTexture = textureIndex(pbr.metallic_roughness_texture);
                        primitive.normalTexture = textureIndex(material.normal_texture);
                        primitive.normalScale = material.normal_texture.scale;
                        if (primitive.normalTexture >= 0 && !tangent)
                        {
                            GenerateTangents(primitive);
                        }
                    }
                    triangles += count / 3;
                    primitives.push_back(std::move(primitive));
                }
            }
            for (cgltf_size i = 0; i < raw->animations_count; ++i)
            {
                const auto& source = raw->animations[i];
                Clip clip;
                float firstTime = (std::numeric_limits<float>::max)();
                clip.name = source.name ? source.name : "";
                for (cgltf_size c = 0; c < source.channels_count; ++c)
                {
                    const auto& channel = source.channels[c];
                    const auto& sampler = *channel.sampler;
                    Require(channel.target_node &&
                                (channel.target_path == cgltf_animation_path_type_translation ||
                                 channel.target_path == cgltf_animation_path_type_rotation ||
                                 channel.target_path == cgltf_animation_path_type_scale),
                            "TRS 이외의 애니메이션 채널은 지원하지 않습니다.");
                    Require(sampler.interpolation == cgltf_interpolation_type_linear ||
                                sampler.interpolation == cgltf_interpolation_type_step,
                            "LINEAR/STEP 이외의 보간 방식은 지원하지 않습니다.");
                    AnimationTrack track;
                    track.node = int(channel.target_node - raw->nodes);
                    Require(!nodes[track.node].hasMatrix, "matrix 노드는 TRS로 애니메이션할 수 없습니다.");
                    track.path = channel.target_path == cgltf_animation_path_type_rotation
                                     ? AnimationTrack::Path::Rotation
                                 : channel.target_path == cgltf_animation_path_type_scale
                                     ? AnimationTrack::Path::Scale
                                     : AnimationTrack::Path::Translation;
                    track.step = sampler.interpolation == cgltf_interpolation_type_step;
                    int components = track.path == AnimationTrack::Path::Rotation ? 4 : 3;
                    Require(sampler.input && sampler.output && sampler.input->type == cgltf_type_scalar &&
                                sampler.output->type ==
                                    (components == 4 ? cgltf_type_vec4 : cgltf_type_vec3) &&
                                sampler.input->count > 0 && sampler.input->count == sampler.output->count,
                            "애니메이션 키 배열 규격이 맞지 않습니다.");
                    for (cgltf_size key = 0; key < sampler.input->count; ++key)
                    {
                        float time = 0;
                        std::array<float, 4> value{};
                        ReadFloat(sampler.input, key, &time, 1);
                        ReadFloat(sampler.output, key, value.data(), components);
                        Require(time >= 0 && (track.times.empty() || time > track.times.back()),
                                "키 시각이 증가하지 않습니다.");
                        track.times.push_back(time);
                        track.values.push_back(value);
                        clip.duration = (std::max)(clip.duration, time);
                    }
                    firstTime = (std::min)(firstTime, track.times.front());
                    clip.tracks.push_back(std::move(track));
                }
                clip.startTime = firstTime;
                clip.duration -= firstTime;
                Require(clip.duration > 0, "애니메이션 길이가 0입니다.");
                if (clip.name == "hum_walk_fwd")
                {
                    walk = int(clips.size());
                }
                if (clip.name == "hum_idle_relaxed")
                {
                    idle = int(clips.size());
                }
                if (clip.name == "hum_run_fwd")
                {
                    run = int(clips.size());
                }
                clips.push_back(std::move(clip));
            }
            Require(!primitives.empty(), "표시할 메시가 없습니다.");
            return true;
        }
        catch (const std::exception& exception)
        {
            error = L"3D GLB: " + Wide(exception.what());
            *this = Asset();
            return false;
        }
    }

    void Asset::Sample(int clipIndex, float phase, std::vector<Transform>& output, bool loop) const
    {
        output.resize(nodes.size());
        for (std::size_t i = 0; i < nodes.size(); ++i)
        {
            output[i] = nodes[i].bind;
        }
        const auto& clip = clips[clipIndex];
        float time =
            clip.startTime +
            (loop ? phase - std::floor(phase) : (std::max)(0.f, (std::min)(1.f, phase))) * clip.duration;
        for (const auto& track : clip.tracks)
        {
            auto after = std::upper_bound(track.times.begin(), track.times.end(), time);
            std::size_t a = after == track.times.begin() ? 0 : std::size_t(after - track.times.begin() - 1);
            std::size_t b = (std::min)(a + 1, track.times.size() - 1);
            float t = track.step || a == b ? 0 : (time - track.times[a]) / (track.times[b] - track.times[a]);
            t = (std::max)(0.f, (std::min)(1.f, t));
            const auto& x = track.values[a];
            const auto& y = track.values[b];
            auto& transform = output[track.node];
            if (track.path == AnimationTrack::Path::Rotation)
            {
                transform.rotation = Slerp({x[0], x[1], x[2], x[3]}, {y[0], y[1], y[2], y[3]}, t);
            }
            else
            {
                Vec3 value = Lerp({x[0], x[1], x[2]}, {y[0], y[1], y[2]}, t);
                if (track.path == AnimationTrack::Path::Translation)
                {
                    transform.translation = value;
                }
                else
                {
                    transform.scale = value;
                }
            }
        }
    }

    void Asset::Evaluate(float sourcePhase, float targetPhase, int from, int to, float blend, Pose& pose)
        const
    {
        Sample(from, sourcePhase, pose.local);
        if (to != from && blend > 0)
        {
            Sample(to, targetPhase, pose.target);
            for (std::size_t i = 0; i < nodes.size(); ++i)
            {
                pose.local[i].translation =
                    Lerp(pose.local[i].translation, pose.target[i].translation, blend);
                pose.local[i].scale = Lerp(pose.local[i].scale, pose.target[i].scale, blend);
                pose.local[i].rotation = Slerp(pose.local[i].rotation, pose.target[i].rotation, blend);
            }
        }
        BuildGlobal(pose);
    }

    void Asset::BindPose(Pose& pose) const
    {
        pose.local.resize(nodes.size());
        for (std::size_t i = 0; i < nodes.size(); ++i)
        {
            pose.local[i] = nodes[i].bind;
        }
        BuildGlobal(pose);
    }

    void Asset::BuildGlobal(Pose& pose) const
    {
        pose.global.resize(nodes.size());
        for (int i : order)
        {
            Mat4 local = nodes[i].hasMatrix
                             ? nodes[i].matrix
                             : TRS(pose.local[i].translation, pose.local[i].rotation, pose.local[i].scale);
            pose.global[i] = nodes[i].parent < 0 ? local : pose.global[nodes[i].parent] * local;
        }
    }
} // namespace skeletal
