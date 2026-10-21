#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace tutorial
{
    enum class ModelKind
    {
        Tree,
        Rock,
        Shelter,
        Shadow,
        Slime,
        Coin,
        Potion,
        Weapon,
        Armor,
        Firewood,
        Count
    };

    // Authoring uses only ellipses, rectangles and triangles. Its RGBA results
    // are persisted by ModelCache, so this work is skipped on later launches.
    class ModelCanvas
    {
    public:
        static constexpr int Width = 160;
        static constexpr int Height = 192;
        std::vector<unsigned char> pixels = std::vector<unsigned char>(Width * Height * 4, 0);

        void Pixel(int x, int y, unsigned color, float alpha = 1)
        {
            if (x < 0 || y < 0 || x >= Width || y >= Height || alpha <= 0)
            {
                return;
            }

            size_t index = (y * Width + x) * 4;
            float old = pixels[index + 3] / 255.f;
            float combined = alpha + old * (1 - alpha);
            for (int channel = 0; channel < 3; ++channel)
            {
                float value = static_cast<float>((color >> (16 - channel * 8)) & 255);
                pixels[index + channel] = static_cast<unsigned char>(
                    (value * alpha + pixels[index + channel] * old * (1 - alpha)) / combined);
            }
            pixels[index + 3] = static_cast<unsigned char>(combined * 255);
        }

        void Rect(int x, int y, int width, int height, unsigned color)
        {
            for (int j = y; j < y + height; ++j)
            {
                for (int i = x; i < x + width; ++i)
                {
                    Pixel(i, j, color);
                }
            }
        }

        void Ellipse(float x, float y, float rx, float ry, unsigned color)
        {
            for (int j = int(y - ry - 1); j <= int(y + ry + 1); ++j)
            {
                for (int i = int(x - rx - 1); i <= int(x + rx + 1); ++i)
                {
                    float dx = (i + .5f - x) / rx;
                    float dy = (j + .5f - y) / ry;
                    Pixel(i, j, color, (std::min)(1.f, (std::max)(0.f, (1 - dx * dx - dy * dy) * 8)));
                }
            }
        }

        void Triangle(float ax, float ay, float bx, float by, float cx, float cy, unsigned color)
        {
            float denominator = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy);
            if (std::abs(denominator) < .01f)
            {
                return;
            }

            for (int y = 0; y < Height; ++y)
            {
                for (int x = 0; x < Width; ++x)
                {
                    float a = ((by - cy) * (x - cx) + (cx - bx) * (y - cy)) / denominator;
                    float b = ((cy - ay) * (x - cx) + (ax - cx) * (y - cy)) / denominator;
                    if (a >= 0 && b >= 0 && a + b <= 1)
                    {
                        Pixel(x, y, color);
                    }
                }
            }
        }
    };

    inline std::vector<unsigned char> GenerateModel(ModelKind kind)
    {
        ModelCanvas canvas;
        if (kind == ModelKind::Tree)
        {
            canvas.Rect(72, 89, 16, 92, 0x56483b);
            canvas.Rect(74, 110, 4, 69, 0x897050);
            for (int layer = 0; layer < 4; ++layer)
            {
                float y = 42.f + layer * 30;
                float spread = 29.f + layer * 10;
                canvas.Triangle(80, y - 29, 80 - spread, y + 44, 80 + spread, y + 44, 0x304e46);
                canvas.Triangle(80, y - 29, 80 - spread, y + 37, 82, y + 34, 0x638366);
                for (int branch = 0; branch < 5; ++branch)
                {
                    canvas.Ellipse(57.f + branch * 10, y + 23, 9, 3, 0x7e9670);
                }
            }
        }
        else if (kind == ModelKind::Rock)
        {
            canvas.Ellipse(80, 170, 28, 13, 0x454f59);
            canvas.Triangle(53, 168, 64, 139, 94, 147, 0x9b9d94);
            canvas.Triangle(53, 168, 94, 147, 109, 172, 0x737f7d);
            canvas.Triangle(64, 139, 88, 135, 94, 147, 0xb1b3a0);
            canvas.Ellipse(68, 167, 12, 3, 0x677f60);
        }
        else if (kind == ModelKind::Shelter)
        {
            canvas.Rect(24, 115, 111, 65, 0x655b46);
            canvas.Triangle(80, 43, 14, 136, 145, 136, 0xaa956a);
            canvas.Triangle(80, 43, 80, 137, 145, 136, 0x69746a);
            canvas.Triangle(80, 84, 56, 180, 104, 180, 0x283b40);
            for (int i = 0; i < 4; ++i)
            {
                canvas.Rect(32 + i * 30, 120, 3, 60, 0x514831);
            }
        }
        else if (kind == ModelKind::Shadow || kind == ModelKind::Slime)
        {
            bool shadow = kind == ModelKind::Shadow;
            canvas.Ellipse(80, 163, 26, 18, 0x323c49);
            canvas.Ellipse(80, 154, 23, 23, shadow ? 0x776087 : 0x709c77);
            canvas.Ellipse(73, 147, 12, 15, shadow ? 0x9f7fba : 0x9ec391);
            if (shadow)
            {
                canvas.Triangle(60, 150, 48, 124, 76, 140, 0x63566f);
                canvas.Triangle(87, 140, 110, 124, 100, 154, 0x63566f);
            }
            canvas.Ellipse(72, 153, 3, 4, 0xffd8af);
            canvas.Ellipse(88, 153, 3, 4, 0xffd8af);
            canvas.Ellipse(80, 166, 5, 2, 0x354149);
        }
        else if (kind == ModelKind::Coin)
        {
            canvas.Ellipse(80, 171, 10, 8, 0x916d32);
            canvas.Ellipse(80, 168, 10, 8, 0xe7c474);
            canvas.Ellipse(80, 168, 5, 4, 0xa98643);
        }
        else if (kind == ModelKind::Potion)
        {
            canvas.Ellipse(80, 170, 9, 11, 0xdce4d8);
            canvas.Ellipse(80, 173, 7, 7, 0xc96367);
            canvas.Rect(76, 156, 8, 6, 0xb79964);
            canvas.Rect(76, 155, 8, 3, 0x65553d);
        }
        else if (kind == ModelKind::Weapon)
        {
            canvas.Rect(78, 137, 5, 33, 0xc9dedd);
            canvas.Triangle(78, 137, 83, 137, 80, 129, 0xe4e8d9);
            canvas.Rect(71, 167, 19, 4, 0xdfbd78);
            canvas.Rect(78, 171, 5, 10, 0x7d6045);
        }
        else if (kind == ModelKind::Armor)
        {
            canvas.Rect(68, 156, 24, 23, 0x8c9da6);
            canvas.Ellipse(65, 155, 8, 6, 0xb7c2bc);
            canvas.Ellipse(95, 155, 8, 6, 0xb7c2bc);
            canvas.Rect(71, 168, 18, 3, 0x5d635e);
        }
        else
        {
            canvas.Ellipse(80, 176, 28, 9, 0x51524d);
            canvas.Ellipse(78, 170, 21, 5, 0x90673e);
            canvas.Ellipse(83, 175, 20, 5, 0x705132);
        }

        return canvas.pixels;
    }
} // namespace tutorial
