#pragma once
#include "ManifestJson.h"
#include "GameMath.h"
#include "SkinnedMath.h"

namespace tutorial
{
    namespace worldprop
    {
        inline Vec2 Rotate(Vec2 p, float yaw)
        {
            float c = std::cos(yaw), s = std::sin(yaw);
            return {c * p.x - s * p.y, -s * p.x - c * p.y};
        }

        struct Footprint
        {
            Vec2 centre, half;

            float Distance(Vec2 p) const
            {
                float x = (std::max)(0.f, std::abs(p.x - centre.x) - half.x);
                float y = (std::max)(0.f, std::abs(p.y - centre.y) - half.y);
                return std::sqrt(x * x + y * y);
            }

            bool Intersects(const Footprint& other) const
            {
                return std::abs(centre.x - other.centre.x) < half.x + other.half.x + .25f &&
                       std::abs(centre.y - other.centre.y) < half.y + other.half.y + .25f;
            }
        };

        inline Footprint Bounds(const ManifestJson& bounds, Vec2 origin, int quarter)
        {
            const auto& lo = bounds.At("min_xyz_blender").array;
            const auto& hi = bounds.At("max_xyz_blender").array;
            Vec2 mid((lo[0].Number() + hi[0].Number()) / 2, (lo[1].Number() + hi[1].Number()) / 2);
            Vec2 half(bounds.At("width_x").Number() / 2, bounds.At("depth_front_back").Number() / 2);
            if (quarter % 2)
            {
                std::swap(half.x, half.y);
            }
            return {origin + Rotate(mid, quarter * skeletal::Pi / 2), half};
        }

        // Distance uses the conservative tile footprint too: the collider must not touch a resident.
        inline Footprint TileBounds(Footprint box)
        {
            Vec2 lo(std::floor(box.centre.x - box.half.x), std::floor(box.centre.y - box.half.y));
            Vec2 hi(std::ceil(box.centre.x + box.half.x), std::ceil(box.centre.y + box.half.y));
            return {(lo + hi) * .5f, (hi - lo) * .5f};
        }

    } // namespace worldprop
} // namespace tutorial
