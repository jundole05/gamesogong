#pragma once

namespace skeletal
{
    static const char* VertexShader = R"GLSL(#version 330 core
                                             layout(location = 0) in vec3 position;
                                             layout(location = 1) in vec3 normal;
                                             layout(location = 2) in uvec4 jointIndex;
                                             layout(location = 3) in vec4 jointWeight;
                                             layout(location = 4) in vec2 uv;
                                             layout(location = 5) in vec4 tangent;
                                             layout(location = 6) in mat4 perInstance;
                                             layout(location = 10) in vec4 perTint;
                                             layout(location = 11) in vec4 perEdges;
                                             uniform bool instanced;
                                             uniform bool instanceColor;
                                             uniform bool soilMode;
                                             out vec4 objectTint;
                                             flat out vec4 edgeMask;
                                             uniform mat4 viewProjection;
                                             uniform mat4 instanceTransform;
                                             uniform mat4 meshTransform;
                                             uniform mat4 jointMatrices[56];
                                             uniform bool skinned;
                                             out vec3 worldPosition;
                                             out vec3 worldNormal;
                                             out vec2 texcoord;
                                             out vec4 worldTangent;

                                             void main()
                                             {
                                                 mat4 skin = mat4(1.0);
                                                 if (skinned)
                                                 {
                                                     skin = jointWeight.x * jointMatrices[jointIndex.x] +
                                                            jointWeight.y * jointMatrices[jointIndex.y] +
                                                            jointWeight.z * jointMatrices[jointIndex.z] +
                                                            jointWeight.w * jointMatrices[jointIndex.w];
                                                 }
                                                 mat4 world = (instanced ? perInstance : instanceTransform) * meshTransform * skin;
                                                 objectTint = instanced ? vec4(instanceColor ? perTint.rgb : vec3(1), perTint.a) : vec4(1);
                                                 edgeMask = instanced ? perEdges : vec4(0);
                                                 vec4 p = world * vec4(position, 1.0);
                                                 worldPosition = p.xyz;
                                                 worldNormal = transpose(inverse(mat3(world))) * normal;
                                                 worldTangent = vec4(mat3(world) * tangent.xyz, tangent.w * sign(determinant(mat3(world))));
                                                 texcoord = soilMode ? p.xz / 2.0 : uv;
                                                 gl_Position = viewProjection * p;
                                             }
    )GLSL";

    static const char* FragmentShader = R"GLSL(#version 330 core
                                               in vec3 worldPosition;
                                               in vec3 worldNormal;
                                               in vec2 texcoord;
                                               in vec4 worldTangent;
                                               out vec4 fragment;
                                               in vec4 objectTint;
                                               flat in vec4 edgeMask;
                                               uniform bool soilMode;
                                               uniform bool tintEnabled;
                                               uniform vec4 drawTint;
                                               uniform vec4 baseColor;
                                               uniform float roughness;
                                               uniform float metallic;
                                               uniform vec3 eye;
                                               uniform bool ground;
                                               uniform sampler2D baseMap;
                                               uniform sampler2D normalMap;
                                               uniform sampler2D mrMap;
                                               uniform bool hasBase;
                                               uniform bool hasNormal;
                                               uniform bool hasMR;
                                               uniform float normalScale;

                                               void main()
                                               {
                                                   vec3 n = normalize(worldNormal);
                                                   if (hasNormal && !ground)
                                                   {
                                                       vec3 t = worldTangent.xyz - n * dot(n, worldTangent.xyz);
                                                       if (dot(t, t) > 0.00000001)
                                                       {
                                                           t = normalize(t);
                                                           vec3 b = cross(n, t) * worldTangent.w;
                                                           vec3 mapped = texture(normalMap, texcoord).xyz * 2.0 - 1.0;
                                                           mapped.xy *= normalScale;
                                                           n = normalize(mat3(t, b, n) * normalize(mapped));
                                                       }
                                                   }
                                                   if (!gl_FrontFacing)
                                                   {
                                                       n = -n;
                                                   }
                                                   vec3 light = normalize(vec3(-0.4, 0.85, 0.5));
                                                   vec3 color = baseColor.rgb * objectTint.rgb * (tintEnabled ? drawTint.rgb : vec3(1));
                                                   if (hasBase && !ground)
                                                   {
                                                       color *= texture(baseMap, texcoord).rgb;
                                                   }
                                                   float r = roughness;
                                                   float m = metallic;
                                                   if (hasMR && !ground)
                                                   {
                                                       vec4 mr = texture(mrMap, texcoord);
                                                       r *= mr.g;
                                                       m *= mr.b;
                                                       // MR red is NOT ambient occlusion. No AO multiplication.
                                                   }
                                                   r = clamp(r, 0.04, 1.0);
                                                   m = clamp(m, 0.0, 1.0);
                                                   if (ground)
                                                   {
                                                       vec2 grid = abs(fract(worldPosition.xz - 0.5) - 0.5) / max(fwidth(worldPosition.xz), vec2(0.0001));
                                                       float line = 1.0 - min(min(grid.x, grid.y), 1.0);
                                                       color = mix(color, vec3(0.21, 0.27, 0.28), line * 0.65);
                                                       if (abs(worldPosition.x) < 0.025)
                                                       {
                                                           color = vec3(0.12, 0.32, 0.23);
                                                       }
                                                       if (abs(worldPosition.z) < 0.025)
                                                       {
                                                           color = vec3(0.35, 0.16, 0.12);
                                                       }
                                                   }
                                                   vec3 halfway = normalize(light + normalize(eye - worldPosition));
                                                   float specular = pow(max(dot(n, halfway), 0.0), mix(96.0, 8.0, r));
                                                   vec3 f0 = mix(vec3(0.04), color, m);
                                                   vec3 lit = color * (0.30 + 0.70 * max(dot(n, light), 0.0)) + f0 * specular * 0.35;
                                                   float alpha = baseColor.a * objectTint.a * (tintEnabled ? drawTint.a : 1.0);
                                                   if (soilMode)
                                                   {
                                                       vec2 cell = fract(worldPosition.xz);
                                                       vec4 edge = smoothstep(vec4(0), vec4(.18), vec4(cell.x, 1. - cell.x, cell.y, 1. - cell.y));
                                                       vec4 blend = mix(vec4(1), edge, edgeMask);
                                                       alpha *= min(min(blend.x, blend.y), min(blend.z, blend.w));
                                                   }
                                                   fragment = vec4(pow(max(lit, vec3(0.0)), vec3(1.0 / 2.2)), alpha);
                                               }
    )GLSL";
} // namespace skeletal
