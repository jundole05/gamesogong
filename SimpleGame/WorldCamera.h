#pragma once
#include "SkinnedMath.h"

namespace skeletal
{
    // Exact factorization of FirstLevel::Project. X/Z are tile coordinates, Y is metres.
    // Depth range is camera-relative +/-256m, shared by ground, meshes and billboards.
    inline Mat4 WorldCamera(float x, float z)
    {
        Mat4 m;
        std::fill(m.m, m.m + 16, 0.f);
        m.m[0] = 39.f / 640;
        m.m[8] = -39.f / 640;
        m.m[1] = m.m[9] = -19.5f / 360;
        m.m[5] = 47.76505f / 360;
        m.m[2] = m.m[10] = -.612372436f / 256;
        m.m[6] = -.5f / 256;
        m.m[12] = -(x - z) * 39 / 640;
        m.m[13] = -5.f / 360 + (x + z) * 19.5f / 360;
        m.m[14] = (x + z) * .612372436f / 256;
        m.m[15] = 1;
        return m;
    }
} // namespace skeletal
