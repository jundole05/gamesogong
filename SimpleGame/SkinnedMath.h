#pragma once

#include <algorithm>
#include <cmath>

namespace skeletal
{
    constexpr float Pi = 3.14159265358979323846f;

    struct Vec3
    {
        float x = 0, y = 0, z = 0;
        Vec3() = default;

        Vec3(float x, float y, float z) : x(x), y(y), z(z)
        {
        }

        Vec3 operator+(Vec3 b) const
        {
            return {x + b.x, y + b.y, z + b.z};
        }

        Vec3 operator-(Vec3 b) const
        {
            return {x - b.x, y - b.y, z - b.z};
        }

        Vec3 operator*(float s) const
        {
            return {x * s, y * s, z * s};
        }
    };

    inline float Dot(Vec3 a, Vec3 b)
    {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }

    inline Vec3 Cross(Vec3 a, Vec3 b)
    {
        return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    }

    inline Vec3 Normalize(Vec3 a)
    {
        float length = std::sqrt(Dot(a, a));
        return length > 1e-8f ? a * (1 / length) : Vec3();
    }

    inline Vec3 Lerp(Vec3 a, Vec3 b, float t)
    {
        return a * (1 - t) + b * t;
    }

    struct Quat
    {
        float x = 0, y = 0, z = 0, w = 1;
    };

    inline Quat Normalize(Quat q)
    {
        float length = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
        if (length < 1e-8f)
        {
            return {};
        }
        return {q.x / length, q.y / length, q.z / length, q.w / length};
    }

    inline Quat Slerp(Quat a, Quat b, float t)
    {
        a = Normalize(a);
        b = Normalize(b);
        float dot = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
        if (dot < 0)
        {
            b = {-b.x, -b.y, -b.z, -b.w};
            dot = -dot;
        }
        float u = 1 - t, v = t;
        if (dot < .9995f)
        {
            float angle = std::acos((std::min)(1.f, dot));
            float sine = std::sin(angle);
            u = std::sin((1 - t) * angle) / sine;
            v = std::sin(t * angle) / sine;
        }
        return Normalize({a.x * u + b.x * v, a.y * u + b.y * v, a.z * u + b.z * v, a.w * u + b.w * v});
    }

    // Column-major matrices, column vectors, right-handed Y-up world. No Blender axis conversion.
    struct Mat4
    {
        float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    };

    inline Mat4 operator*(const Mat4& a, const Mat4& b)
    {
        Mat4 result;
        for (int c = 0; c < 4; ++c)
        {
            for (int r = 0; r < 4; ++r)
            {
                result.m[c * 4 + r] = 0;
                for (int k = 0; k < 4; ++k)
                {
                    result.m[c * 4 + r] += a.m[k * 4 + r] * b.m[c * 4 + k];
                }
            }
        }
        return result;
    }

    inline Mat4 TRS(Vec3 t, Quat q, Vec3 s = {1, 1, 1})
    {
        q = Normalize(q);
        float x = q.x, y = q.y, z = q.z, w = q.w;
        Mat4 result;
        float values[16] = {(1 - 2 * y * y - 2 * z * z) * s.x,
                            (2 * x * y + 2 * z * w) * s.x,
                            (2 * x * z - 2 * y * w) * s.x,
                            0,
                            (2 * x * y - 2 * z * w) * s.y,
                            (1 - 2 * x * x - 2 * z * z) * s.y,
                            (2 * y * z + 2 * x * w) * s.y,
                            0,
                            (2 * x * z + 2 * y * w) * s.z,
                            (2 * y * z - 2 * x * w) * s.z,
                            (1 - 2 * x * x - 2 * y * y) * s.z,
                            0,
                            t.x,
                            t.y,
                            t.z,
                            1};
        std::copy(values, values + 16, result.m);
        return result;
    }

    inline bool Inverse(const Mat4& input, Mat4& output)
    {
        float rows[4][8] = {};
        for (int r = 0; r < 4; ++r)
        {
            for (int c = 0; c < 4; ++c)
            {
                rows[r][c] = input.m[c * 4 + r];
                rows[r][c + 4] = r == c ? 1.f : 0.f;
            }
        }
        for (int c = 0; c < 4; ++c)
        {
            int pivot = c;
            for (int r = c + 1; r < 4; ++r)
            {
                if (std::abs(rows[r][c]) > std::abs(rows[pivot][c]))
                {
                    pivot = r;
                }
            }
            if (std::abs(rows[pivot][c]) < 1e-8f)
            {
                return false;
            }
            if (pivot != c)
            {
                for (int k = 0; k < 8; ++k)
                {
                    std::swap(rows[c][k], rows[pivot][k]);
                }
            }
            float value = rows[c][c];
            for (float& entry : rows[c])
            {
                entry /= value;
            }
            for (int r = 0; r < 4; ++r)
            {
                if (r == c)
                {
                    continue;
                }
                float factor = rows[r][c];
                for (int k = 0; k < 8; ++k)
                {
                    rows[r][k] -= factor * rows[c][k];
                }
            }
        }
        for (int r = 0; r < 4; ++r)
        {
            for (int c = 0; c < 4; ++c)
            {
                output.m[c * 4 + r] = rows[r][c + 4];
            }
        }
        return true;
    }

    inline Mat4 Orthographic(float halfHeight, float aspect, float nearPlane, float farPlane)
    {
        Mat4 result;
        result.m[0] = 1 / (halfHeight * aspect);
        result.m[5] = 1 / halfHeight;
        result.m[10] = -2 / (farPlane - nearPlane);
        result.m[14] = -(farPlane + nearPlane) / (farPlane - nearPlane);
        return result;
    }

    inline Mat4 LookAt(Vec3 eye, Vec3 target)
    {
        Vec3 forward = Normalize(target - eye), right = Normalize(Cross(forward, {0, 1, 0}));
        Vec3 up = Cross(right, forward);
        Mat4 result;
        float values[16] = {right.x,
                            up.x,
                            -forward.x,
                            0,
                            right.y,
                            up.y,
                            -forward.y,
                            0,
                            right.z,
                            up.z,
                            -forward.z,
                            0,
                            -Dot(right, eye),
                            -Dot(up, eye),
                            Dot(forward, eye),
                            1};
        std::copy(values, values + 16, result.m);
        return result;
    }

    struct Transform
    {
        Vec3 translation;
        Quat rotation;
        Vec3 scale{1, 1, 1};
    };
} // namespace skeletal
