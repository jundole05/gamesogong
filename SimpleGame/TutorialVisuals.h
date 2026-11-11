#pragma once
#include "CharacterAppearance.h"
#include "GameMath.h"
#include <vector>
#include <cmath>
#include <algorithm>

namespace tutorial
{
    // Procedural material coordinates are anchored in the world (terrain) or each face
    // (buildings), so the grain and ripples do not slide when the camera moves.
    static const char* MaterialFragment = R"GLSL(
#version 330 core
                                                 in vec2 canvasPosition;
                                                 uniform int depthMode;
                                                 in vec2 texcoord;
                                                 in vec4 tint;
                                                 flat in float surface;
                                                 uniform sampler2D tex;
                                                 uniform float time;
                                                 uniform bool alphaCutout;
                                                 out vec4 result;

                                                 float hash(vec2 p)
                                                 {
                                                     return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
                                                 }

                                                 float noise(vec2 p)
                                                 {
                                                     vec2 i = floor(p), f = fract(p);
                                                     f = f * f * (3. - 2. * f);
                                                     return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + 1.), f.x), f.y);
                                                 }

                                                 void main()
                                                 {
                                                     if (surface < -.5)
                                                     {
                                                         result = tint;
                                                         return;
                                                     }
                                                     if (surface < .5)
                                                     {
                                                         result = texture(tex, texcoord) * tint;
                                                         result.rgb = mix(result.rgb, vec3(1), max(0., -2. * surface));
                                                         if (alphaCutout && result.a < .01)
                                                         {
                                                             discard;
                                                         }
                                                         return;
                                                     }
                                                     vec2 p = texcoord;
                                                     vec3 c = tint.rgb;
                                                     float n = noise(p * 21.);

                                                     if (surface > 6.5 && surface < 7.5)
                                                     {
                                                         // Advected flame silhouette. White-hot core feeds the existing bloom pass.
                                                         float height = 1. - p.y;
                                                         float turbulence = noise(vec2(p.x * 6., p.y * 8. + time * 3.));
                                                         float sway = sin(height * 7. - time * 5.) * .08 * height;
                                                         float body = (1. - height) * .38 + turbulence * .13;
                                                         float flame = 1. - smoothstep(body - .04, body + .05, abs(p.x - .5 + sway));
                                                         flame *= smoothstep(0., .12, p.y) * (1. - smoothstep(.88, 1., p.y));
                                                         vec3 fire = mix(vec3(1.5, .20, .025), vec3(1.7, 1.1, .35), pow(flame, 3.));
                                                         result = vec4(fire, flame * tint.a);
                                                         return;
                                                     }

                                                     if (surface > 7.5 && surface < 8.5)
                                                     {
                                                         // Crescent in a rotated local quad: no screen-space, camera-dependent streak.
                                                         vec2 q = (p - .5) * 2.;
                                                         float ring = 1. - smoothstep(.035, .13, abs(length(q) - .72));
                                                         float arc = smoothstep(-.2, .5, q.x);
                                                         float streak = ring * arc;
                                                         result = vec4(tint.rgb * (1.3 + streak), streak * tint.a);
                                                         return;
                                                     }

                                                     if (surface > 8.5)
                                                     {
                                                         vec2 q = (p - .5) * 2.;
                                                         float radius = length(q);
                                                         float rays = pow(abs(sin(atan(q.y, q.x) * 5. + time * 3.)), 12.);
                                                         float spark = (1. - smoothstep(.1, .95, radius)) * (.35 + rays);
                                                         result = vec4(tint.rgb * 1.6, spark * tint.a);
                                                         return;
                                                     }
                                                     if (surface < 1.5)
                                                     { // grass: fine blades and broad patches
                                                         c *= .85 + .21 * noise(p * 1.8) + .13 * n;
                                                         c += vec3(.015, .035, .008) * pow(noise(p * vec2(80, 13)), 7.);
                                                     }
                                                     else if (surface < 2.5)
                                                     { // irregular cobbles with recessed mortar
                                                         vec2 q = p * 3.2;
                                                         q.x += mod(floor(q.y), 2.) * .5;
                                                         vec2 f = fract(q);
                                                         float edge = min(min(f.x, 1. - f.x), min(f.y, 1. - f.y));
                                                         c *= mix(.65, .88 + .23 * hash(floor(q)), smoothstep(.025, .12, edge));
                                                         c += n * .035;
                                                     }
                                                     else if (surface < 3.5)
                                                     { // lake: intersecting waves, moving caustics and glints
                                                         float wave = sin(p.x * 6. + p.y * 4. + time * 1.1) + sin(p.x * 3. - p.y * 7. - time * .8);
                                                         float caustic = pow(.5 + .5 * sin(p.x * 15. + p.y * 11. + wave + time), 16.);
                                                         c *= .82 + .13 * wave;
                                                         c += vec3(.12, .30, .28) * caustic;
                                                         c += vec3(.7, .8, .65) * pow(max(0., sin(p.x * 21. + wave) * sin(p.y * 17. - time * .7)), 38.);
                                                     }
                                                     else if (surface < 4.5)
                                                     { // stucco / stone wall
                                                         vec2 q = p * vec2(7, 6);
                                                         q.x += mod(floor(q.y), 2.) * .5;
                                                         vec2 f = fract(q);
                                                         float seam = smoothstep(.015, .06, min(f.x, f.y));
                                                         c *= .78 + .17 * n + .14 * seam;
                                                     }
                                                     else if (surface < 5.5)
                                                     { // overlapping roof shingles
                                                         vec2 q = p * vec2(12, 8);
                                                         q.x += mod(floor(q.y), 2.) * .5;
                                                         vec2 f = fract(q);
                                                         float seam = smoothstep(.02, .10, min(f.x, f.y));
                                                         c *= .62 + .30 * seam + .17 * f.y + .12 * hash(floor(q));
                                                     }
                                                     else
                                                     { // timber grain and plank seams
                                                         float grain = noise(p * vec2(9, 110));
                                                         c *= .73 + .23 * grain + .12 * sin(p.y * 200. + noise(p * 8.) * 7.);
                                                         c *= mix(.65, 1., smoothstep(.015, .06, fract(p.x * 5.)));
                                                     }
                                                     result = vec4(c, tint.a);
                                                 })GLSL";

    static const char* PostVertex = R"GLSL(
#version 330 core
                                           out vec2 uv;

                                           void main()
                                           {
                                               vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
                                               uv = p;
                                               gl_Position = vec4(p * 2. - 1., 0, 1);
                                           }
    )GLSL";
    static const char* PostFragment = R"GLSL(
#version 330 core
                                             in vec2 uv;
                                             out vec4 result;
                                             uniform sampler2D source;
                                             uniform sampler2D bloom;
                                             uniform int mode;
                                             uniform vec2 stepSize;
                                             uniform float bloomStrength;

                                             void main()
                                             {
                                                 vec3 c = texture(source, uv).rgb;
                                                 if (mode == 0)
                                                 {
                                                     float l = max(c.r, max(c.g, c.b));
                                                     result = vec4(c * smoothstep(.62, 1.05, l), 1);
                                                     return;
                                                 }
                                                 if (mode == 1)
                                                 {
                                                     c *= .227027;
                                                     c += (texture(source, uv + stepSize * 1.384615).rgb +
                                                           texture(source, uv - stepSize * 1.384615).rgb) *
                                                          .316216;
                                                     c += (texture(source, uv + stepSize * 3.230769).rgb +
                                                           texture(source, uv - stepSize * 3.230769).rgb) *
                                                          .070270;
                                                     result = vec4(c, 1);
                                                     return;
                                                 }
                                                 // Edge-sensitive five-tap smoothing; HUD is composited afterwards.
                                                 vec3 n = texture(source, uv + vec2(0, stepSize.y)).rgb, s = texture(source, uv - vec2(0, stepSize.y)).rgb;
                                                 vec3 e = texture(source, uv + vec2(stepSize.x, 0)).rgb, w = texture(source, uv - vec2(stepSize.x, 0)).rgb;
                                                 float edge = length(n - s) + length(e - w);
                                                 c = mix(c, (c * 4. + n + s + e + w) / 8., smoothstep(.18, .65, edge) * .6);
                                                 c += texture(bloom, uv).rgb * bloomStrength;
                                                 c = mix(vec3(dot(c, vec3(.2126, .7152, .0722))), c, 1.06);
                                                 c = c * vec3(1.035, 1.015, .975);
                                                 c = (c - .5) * 1.045 + .5;
                                                 float vignette = 1. - .17 * smoothstep(.15, .76, length((uv - .5) * vec2(1.1, 1.)));
                                                 result = vec4(clamp(c * vignette, 0., 1.), 1);
                                             })GLSL";

    // Runtime-generated RGBA sprite sheet: 8 walking frames x 8 facing directions.
    // 96x120 cells rendered at 64x80 logical pixels; four sheets fit a 2048 atlas page.
    inline std::vector<unsigned char> MakeCharacterSheet(unsigned costume,
                                                         CharacterAppearance appearance,
                                                         bool attacking = false)
    {
        const bool playerSword = attacking && appearance == CharacterAppearance::Adventurer;
        const int cellWidth = playerSword ? PlayerAttackCellWidth : CharacterCellWidth;
        const int cellHeight = playerSword ? PlayerAttackCellHeight : CharacterCellHeight;
        const int width = cellWidth * 8, height = cellHeight * 8;
        std::vector<unsigned char> pixels(width * height * 4, 0);
        for (int dir = 0; dir < 8; ++dir)
        {
            for (int frame = 0; frame < 8; ++frame)
            {
                float angle = dir * 6.2831853f / 8, turn = std::cos(angle), back = std::sin(angle);
                float gait = std::sin(frame * 6.2831853f / 8), bob = std::abs(gait) * 1.3f;
                if (attacking)
                {
                    gait = 0;
                    bob = std::sin(frame * 3.14159265f / 7) * .8f;
                }
                auto ellipse = [&](float cx, float cy, float rx, float ry, unsigned color)
                {
                    if (playerSword)
                    {
                        cx += PlayerAttackPaddingX;
                        cy += PlayerAttackPaddingY;
                    }
                    cx *= CharacterRasterScale;
                    cy *= CharacterRasterScale;
                    rx *= CharacterRasterScale;
                    ry *= CharacterRasterScale;
                    for (int y = (std::max)(0, int(cy - ry - 1));
                         y < (std::min)(cellHeight, int(cy + ry + 2));
                         ++y)
                    {
                        for (int x = (std::max)(0, int(cx - rx - 1));
                             x < (std::min)(cellWidth, int(cx + rx + 2));
                             ++x)
                        {
                            float dx = (x + .5f - cx) / rx, dy = (y + .5f - cy) / ry;
                            float a = (std::min)(1.f, (std::max)(0.f, (1.f - dx * dx - dy * dy) * 5.f));
                            if (a <= 0)
                            {
                                continue;
                            }
                            size_t i = ((dir * cellHeight + y) * width + frame * cellWidth + x) * 4;
                            float old = pixels[i + 3] / 255.f, out = a + old * (1 - a);
                            for (int k = 0; k < 3; ++k)
                            {
                                float v = float((color >> (16 - k * 8)) & 255);
                                pixels[i + k] =
                                    static_cast<unsigned char>((v * a + pixels[i + k] * old * (1 - a)) / out);
                            }
                            pixels[i + 3] = static_cast<unsigned char>(out * 255);
                        }
                    }
                };
                const bool child = appearance == CharacterAppearance::Nari;
                const bool healer = appearance == CharacterAppearance::Yena;
                const bool archer =
                    appearance == CharacterAppearance::Saha || appearance == CharacterAppearance::Hunter;
                const bool apron =
                    appearance == CharacterAppearance::Doran || appearance == CharacterAppearance::Oren;
                const bool rear = back < -.25f;
                const float scale = child ? .79f : 1.f;
                const float breadth = 9.f + 2.f * std::abs(back);
                unsigned cloth = costume, hair = 0x48352d, accent = 0xc4a16b;
                switch (appearance)
                {
                case CharacterAppearance::Mira:
                    cloth = 0x675981;
                    hair = 0xb5aaa0;
                    accent = 0xe8c585;
                    break;
                case CharacterAppearance::Leon:
                    cloth = 0x426891;
                    hair = 0x423830;
                    accent = 0xd0d9da;
                    break;
                case CharacterAppearance::Saha:
                    cloth = 0x577350;
                    hair = 0x44342b;
                    accent = 0xb3b87b;
                    break;
                case CharacterAppearance::Yena:
                    cloth = 0xd9e2dc;
                    hair = 0x754b38;
                    accent = 0x64a9a0;
                    break;
                case CharacterAppearance::Doran:
                    cloth = 0x965e46;
                    hair = 0x614739;
                    accent = 0xe3cda0;
                    break;
                case CharacterAppearance::Nari:
                    cloth = 0xb5744d;
                    hair = 0x49312d;
                    accent = 0xe9c775;
                    break;
                case CharacterAppearance::Oren:
                    cloth = 0x586a72;
                    hair = 0xaaa49a;
                    accent = 0x9c7955;
                    break;
                case CharacterAppearance::Trader:
                    cloth = 0x87624b;
                    hair = 0x3a3030;
                    accent = 0xd5ae67;
                    break;
                case CharacterAppearance::Hunter:
                    cloth = 0x65704a;
                    hair = 0x5b432c;
                    accent = 0xb7a17b;
                    break;
                case CharacterAppearance::Raider:
                    cloth = 0x624950;
                    hair = 0x302b31;
                    accent = 0xa87965;
                    break;
                default:
                    break;
                }
                auto shade = [](unsigned c, float amount)
                {
                    unsigned result = 0;
                    for (int shift : {16, 8, 0})
                    {
                        result |= unsigned((std::min)(255.f, ((c >> shift) & 255) * amount)) << shift;
                    }
                    return result;
                };
                // All pieces share the same foot pivot; small characters retain ground contact.
                auto part = [&](float x, float y, float rx, float ry, unsigned color)
                {
                    ellipse(32 + (x - 32) * scale, 72 + (y - 72) * scale, rx * scale, ry * scale, color);
                };
                auto stroke = [&](float x1, float y1, float x2, float y2, float radius, unsigned color)
                {
                    int steps = (std::max)(1, int(std::hypot(x2 - x1, y2 - y1) * 1.5f));
                    for (int i = 0; i <= steps; ++i)
                    {
                        float t = float(i) / steps;
                        part(x1 + (x2 - x1) * t, y1 + (y2 - y1) * t, radius, radius, color);
                    }
                };
                auto cloak = [&]()
                {
                    part(32 - turn * 2, 43 - bob, breadth + 2, 19, shade(cloth, .55f));
                    part(31 - turn * 2, 42 - bob, breadth, 17, cloth);
                    stroke(27 - turn * 2, 35 - bob, 25 - turn * 2, 55 - bob, 1, shade(cloth, 1.25f));
                };
                auto equipment = [&]()
                {
                    float x = 32 - turn * 8;
                    if (archer)
                    {
                        stroke(x - 4, 30 - bob, x + 5, 48 - bob, 3, 0x554333);
                        for (int arrow = 0; arrow < 3; ++arrow)
                        {
                            stroke(x - 7 + arrow * 3, 22 - bob, x - 2 + arrow * 3, 38 - bob, .65f, 0xd5c49d);
                            part(x - 7 + arrow * 3, 23 - bob, 1.5f, 3, 0xb4bfa9);
                        }
                    }
                    if (appearance == CharacterAppearance::Trader ||
                        appearance == CharacterAppearance::Keeper)
                    {
                        part(x, 43 - bob, 10, 13, 0x49372b);
                        part(x - 1, 41 - bob, 8, 10, 0x9c7954);
                        stroke(x - 7, 34 - bob, x + 7, 34 - bob, 3, 0xb7ab83);
                        stroke(x, 34 - bob, x, 51 - bob, 1.2f, 0x503d30);
                    }
                };
                const bool cape = appearance == CharacterAppearance::Adventurer ||
                                  appearance == CharacterAppearance::Mira ||
                                  appearance == CharacterAppearance::Saha ||
                                  appearance == CharacterAppearance::Raider;
                if (cape && !rear)
                {
                    cloak();
                }
                if (!rear)
                {
                    equipment();
                }
                // Two articulated legs, shaped boots, sleeves and independently swinging hands.
                for (int side : {-1, 1})
                {
                    float x = 32 + side * 5;
                    float step = gait * side;
                    stroke(x, 49 - bob, x + turn * step * 1.5f, 63 + step * 3, 3.5f, 0x3b454d);
                    part(x + turn * step * 1.5f, 67 + step * 3, 4, 5, 0x292d31);
                    part(x + turn * 2, 70 + step * 2, 4.5f, 2, 0x3e3530);
                    part(x - 1, 65 + step * 3, 1, 3, 0x797363);
                    if (attacking)
                    {
                        continue;
                    }
                    float arm = step * 3;
                    stroke(32 + side * breadth,
                           33 - bob,
                           32 + side * (breadth + 2),
                           46 + arm,
                           3.5f,
                           shade(cloth, .72f));
                    part(32 + side * (breadth + 2), 49 + arm, 2.8f, 3.5f, 0xd4ae88);
                    part(32 + side * (breadth + 2), 45 + arm, 3.2f, 1.6f, accent);
                }
                part(32, 43 - bob, breadth + 1, 14, 0x293039);
                part(32, 41 - bob, breadth, 13, cloth);
                part(28, 40 - bob, 2.3f, 10, shade(cloth, 1.22f));
                part(38, 44 - bob, 2, 9, shade(cloth, .72f));
                if (healer || appearance == CharacterAppearance::Mira)
                {
                    part(32, 53 - bob, 12, 11, shade(cloth, .8f));
                    part(30, 52 - bob, 9, 10, cloth);
                    stroke(25, 49 - bob, 23, 59 - bob, 1, accent);
                    stroke(37, 49 - bob, 40, 59 - bob, 1, accent);
                }
                if (apron && !rear)
                {
                    part(32, 45 - bob, 8, 13, accent);
                    part(32, 52 - bob, 6, 3, shade(accent, .7f));
                    stroke(26, 31 - bob, 28, 48 - bob, 1, accent);
                    stroke(38, 31 - bob, 36, 48 - bob, 1, accent);
                }
                stroke(22, 50 - bob, 42, 50 - bob, 1.7f, 0x554233);
                part(32 + turn, 50 - bob, 2, 2, 0xd4b875);
                stroke(25, 32 - bob, 39, 49 - bob, 1.4f, 0x68503b);
                if (appearance == CharacterAppearance::Leon || appearance == CharacterAppearance::Adventurer)
                {
                    part(23, 33 - bob, 5, 4, 0x414f5c);
                    part(23, 32 - bob, 4.5f, 2.5f, 0x9baeb9);
                    part(40, 34 - bob, 4, 3, 0x6b8497);
                    stroke(37, 53 - bob, 44, 65, 2, 0x41424b);
                    stroke(38, 52 - bob, 43, 48 - bob, 1, 0xd1b879);
                }
                if (rear && cape)
                {
                    cloak();
                }
                if (rear)
                {
                    equipment();
                }
                // Neck, hair volume, cheeks, brows and a directional nose replace the large round head.
                part(32, 29 - bob, 3, 4, 0xad8066);
                if (healer || appearance == CharacterAppearance::Saha ||
                    appearance == CharacterAppearance::Mira)
                {
                    part(32 - turn * 3, 25 - bob, 8, 12, shade(hair, .7f));
                }
                part(32, 19 - bob, 8, 10, 0x292d32);
                part(32 + turn * 1.8f, 21 - bob, 6.8f, 8, 0xc49a78);
                part(30 + turn * 2, 19 - bob, 5, 6, 0xe4bf9a);
                part(32, 13 - bob, 8, 5, hair);
                part(27 - turn, 18 - bob, 3, 7, hair);
                part(29, 11 - bob, 4, 1.5f, shade(hair, 1.35f));
                if (rear)
                {
                    part(32, 20 - bob, 7.5f, 9, hair);
                    if (healer)
                    {
                        part(32 - turn * 5, 26 - bob, 3, 10, hair);
                    }
                }
                else
                {
                    float eye = 32 + turn * 3;
                    stroke(eye - 3, 19 - bob, eye - 1, 19 - bob, .6f, hair);
                    part(eye - 2, 21 - bob, .7f, 1, 0x263540);
                    if (std::abs(turn) < .85f)
                    {
                        part(eye + 2, 21 - bob, .7f, 1, 0x263540);
                    }
                    part(32 + turn * 5, 23 - bob, 1.2f, 1.5f, 0xe7bc94);
                    stroke(31 + turn * 3, 26 - bob, 33 + turn * 3, 26 - bob, .45f, 0x976b59);
                }
                if (healer)
                {
                    stroke(25, 14 - bob, 39, 14 - bob, 1.4f, accent);
                    part(39 - turn * 4, 15 - bob, 2, 2, 0xe7d59b);
                    part(44, 52 - bob, 5, 6, 0x6c4b37);
                    part(43, 49 - bob, 4, 2, 0xb29167);
                    part(45, 47 - bob, 1.4f, 3, 0x8dc9b8);
                    stroke(30, 31 - bob, 32, 41 - bob, 1, accent);
                }
                if (archer && !attacking)
                {
                    if (appearance == CharacterAppearance::Hunter)
                    {
                        part(32, 13 - bob, 12, 2.5f, 0x4b5139);
                        part(32, 9 - bob, 7, 4, 0x7f865a);
                        stroke(38, 10 - bob, 42, 4 - bob, 1.1f, 0xdacba1);
                    }
                    float bx = turn < 0 ? 15.f : 49.f;
                    for (int segment = 0; segment < 16; ++segment)
                    {
                        float t = -1.3f + segment * 2.6f / 15;
                        part(bx + std::cos(t) * 5, 43 + std::sin(t) * 17, 1.2f, 1.5f, 0xb59460);
                    }
                    stroke(bx + 1.3f, 27, bx + 1.3f, 59, .45f, 0xdcd3b6);
                }
                if (appearance == CharacterAppearance::Doran)
                {
                    part(32, 10 - bob, 9, 4, 0xe4d5b5);
                    part(32, 13 - bob, 8, 2, 0xbcae91);
                    if (!rear)
                    {
                        part(32 + turn * 2, 25 - bob, 3.4f, 1.2f, hair);
                    }
                }
                if (appearance == CharacterAppearance::Oren)
                {
                    if (!rear)
                    {
                        part(32 + turn * 2, 27 - bob, 4, 3, hair);
                    }
                    stroke(43, 48, 46, 60, 1.5f, 0x9e7753);
                    stroke(42, 48, 48, 46, 2, 0xa5adb0);
                }
                if (appearance == CharacterAppearance::Mira)
                {
                    part(32 - turn * 6, 13 - bob, 4, 4, hair);
                    part(27, 33 - bob, 2, 2, 0xe8cd8d);
                }
                if (child)
                {
                    part(24, 19 - bob, 3, 5, hair);
                    part(40, 19 - bob, 3, 5, hair);
                    part(40, 16 - bob, 3, 1.5f, 0xdfba69);
                }
                if (appearance == CharacterAppearance::Raider)
                {
                    if (!rear)
                    {
                        part(32 + turn * 2, 26 - bob, 6, 3, 0x40343f);
                    }
                    if (!attacking)
                    {
                        stroke(45, 48, 49, 57, 1.3f, 0xbbbec0);
                    }
                }
                if (appearance == CharacterAppearance::Leon)
                {
                    part(42, 50 - bob, 4, 6, 0x504838);
                    stroke(40, 45 - bob, 43, 45 - bob, 1, 0xe1d4b4);
                    if (!rear)
                    {
                        part(28, 37 - bob, 1.5f, 2, 0xe0c684);
                    }
                }
                if (attacking)
                {
                    // Eight frames: wind-up, strike/release, then return. Weapon remains attached to hand.
                    float phase = float(frame) / 7;
                    AttackWeapon weapon = AppearanceWeapon(appearance);
                    float dx = std::cos(angle), dy = std::sin(angle) * .55f;
                    float sx = -std::sin(angle), sy = std::cos(angle) * .55f;
                    auto arm = [&](float shoulderX, float handX, float handY)
                    {
                        stroke(shoulderX,
                               33 - bob,
                               (shoulderX + handX) * .5f,
                               handY - 4,
                               3,
                               shade(cloth, .8f));
                        stroke((shoulderX + handX) * .5f, handY - 4, handX, handY, 2.2f, cloth);
                        part(handX, handY, 2.3f, 2.6f, 0xd4ae88);
                    };
                    if (playerSword)
                    {
                        auto ease = [](float t)
                        {
                            return t * t * (3 - 2 * t);
                        };
                        float swing;
                        if (phase < .28f)
                        {
                            swing = -.7f - .9f * ease(phase / .28f);
                        }
                        else if (phase < .6f)
                        {
                            swing = -1.6f + 2.9f * ease((phase - .28f) / .32f);
                        }
                        else
                        {
                            swing = 1.3f * (1 - ease((phase - .6f) / .4f));
                        }
                        float wx = std::cos(angle + swing), wy = std::sin(angle + swing) * .8f;
                        float side = turn >= 0 ? 1.f : -1.f;
                        float shoulderX = 32 + side * 9;
                        float shoulderY = 33 - bob;
                        float hx = 32 + wx * 22, hy = 35 + wy * 18;
                        float idleX = 32 + side * 12, idleY = 49;
                        float blend = phase < .28f  ? ease(phase / .28f)
                                      : phase > .6f ? 1 - ease((phase - .6f) / .4f)
                                                    : 1;
                        hx = idleX + (hx - idleX) * blend;
                        hy = idleY + (hy - idleY) * blend;
                        // Fixed upper-arm and forearm lengths; solve the elbow rather than shrinking the arm.
                        auto fullArm = [&](float x, float y, float handX, float handY, float bend)
                        {
                            const float upper = 10, forearm = 10;
                            float ax = handX - x, ay = handY - y;
                            float distance = std::sqrt(ax * ax + ay * ay);
                            if (distance < .001f)
                            {
                                ax = 0;
                                ay = 1;
                                distance = 1;
                            }
                            float length = (std::min)(19.8f, (std::max)(1.f, distance));
                            ax /= distance;
                            ay /= distance;
                            handX = x + ax * length;
                            handY = y + ay * length;
                            float along =
                                (upper * upper - forearm * forearm + length * length) / (2 * length);
                            float height = std::sqrt((std::max)(0.f, upper * upper - along * along));
                            float elbowX = x + ax * along - ay * height * bend;
                            float elbowY = y + ay * along + ax * height * bend;
                            stroke(x, y, elbowX, elbowY, 3.5f, shade(cloth, .8f));
                            part(x, y, 4, 3.5f, 0x93a6ae);
                            stroke(elbowX, elbowY, handX, handY, 3.2f, cloth);
                            part(handX, handY, 3, 3.5f, 0xd4ae88);
                            return Vec2(handX, handY);
                        };
                        fullArm(32 - side * 9,
                                33 - bob,
                                32 - side * 12 - dx * 3 * blend,
                                49 - 6 * blend,
                                -side);
                        Vec2 hand = fullArm(shoulderX, shoulderY, hx, hy, side);
                        float idleAngle = side > 0 ? -1.12f : -2.02f;
                        float swordAngle = idleAngle + std::atan2(std::sin(angle + swing - idleAngle),
                                                                  std::cos(angle + swing - idleAngle)) *
                                                           blend;
                        wx = std::cos(swordAngle);
                        wy = std::sin(swordAngle);
                        float normalX = -wy, normalY = wx;
                        stroke(hand.x - wx * 4,
                               hand.y - wy * 4,
                               hand.x + wx * 2,
                               hand.y + wy * 2,
                               1.8f,
                               0x755038);
                        stroke(hand.x - normalX * 4,
                               hand.y - normalY * 4,
                               hand.x + normalX * 4,
                               hand.y + normalY * 4,
                               1.2f,
                               0xd9b66d);
                        stroke(hand.x + wx * 3,
                               hand.y + wy * 3,
                               hand.x + wx * 27,
                               hand.y + wy * 27,
                               1.9f,
                               0x687e90);
                        stroke(hand.x + wx * 3 - normalX * .6f,
                               hand.y + wy * 3 - normalY * .6f,
                               hand.x + wx * 27,
                               hand.y + wy * 27,
                               .8f,
                               0xe1e8d9);
                    }
                    else if (weapon == AttackWeapon::Bow)
                    {
                        float draw = phase < .5f ? phase * 2 : (std::max)(0.f, (1 - phase) * 1.4f);
                        float bx = 32 + dx * 15, by = 36 + dy * 15;
                        float hx = 32 - dx * draw * 5, hy = 37 - dy * draw * 5;
                        arm(32 + sx * 8, bx, by);
                        arm(32 - sx * 8, hx, hy);
                        for (int i = 0; i < 16; ++i)
                        {
                            float t = -1.4f + i * 2.8f / 15;
                            part(bx + sx * std::sin(t) * 15 + dx * std::cos(t) * 4,
                                 by + sy * std::sin(t) * 15 + dy * std::cos(t) * 4,
                                 1.2f,
                                 1.2f,
                                 0xb59460);
                        }
                        stroke(bx - sx * 15, by - sy * 15, hx, hy, .5f, 0xe5dcb7);
                        stroke(hx, hy, bx + sx * 15, by + sy * 15, .5f, 0xe5dcb7);
                        if (phase <= .5f)
                        {
                            stroke(hx, hy, bx + dx * 8, by + dy * 8, .7f, 0xdacaa0);
                        }
                    }
                    else
                    {
                        float swing = phase < .3f    ? -1.1f - phase
                                      : phase < .65f ? -1.4f + (phase - .3f) * 8
                                                     : 1.4f * (1 - phase) / .35f;
                        float reach =
                            weapon == AttackWeapon::Dagger ? 8 + std::sin(phase * 3.14159265f) * 11 : 12;
                        float wx = weapon == AttackWeapon::Dagger ? dx : std::cos(angle + swing);
                        float wy = weapon == AttackWeapon::Dagger ? dy : std::sin(angle + swing) * .55f;
                        float hx = 32 + wx * reach, hy = 36 + wy * reach;
                        arm(32 + sx * 8, hx, hy);
                        arm(32 - sx * 8, 32 - dx * 4 - sx * 10, 41 - dy * 4 - sy * 10);
                        float blade = weapon == AttackWeapon::Dagger ? 8 : 16;
                        stroke(hx - wx * 3, hy - wy * 3, hx + wx * 2, hy + wy * 2, 1.2f, 0x755038);
                        stroke(hx - sx * 3, hy - sy * 3, hx + sx * 3, hy + sy * 3, .9f, 0xd9b66d);
                        stroke(hx + wx * 3, hy + wy * 3, hx + wx * blade, hy + wy * blade, 1.4f, 0x687e90);
                        stroke(hx + wx * 3 - .5f,
                               hy + wy * 3 - .5f,
                               hx + wx * blade,
                               hy + wy * blade,
                               .6f,
                               0xe1e8d9);
                    }
                }
            }
        }
        return pixels;
    }
} // namespace tutorial
