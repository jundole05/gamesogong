#pragma once

namespace tutorial
{
    struct Vec2
    {
        float x, y;

        Vec2(float px = 0, float py = 0) : x(px), y(py)
        {
        }

        Vec2 operator+(Vec2 b) const
        {
            return {x + b.x, y + b.y};
        }

        Vec2 operator-(Vec2 b) const
        {
            return {x - b.x, y - b.y};
        }

        Vec2 operator*(float scalar) const
        {
            return {x * scalar, y * scalar};
        }
    };
} // namespace tutorial
