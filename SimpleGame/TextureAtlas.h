#pragma once

#include "Dependencies/glew.h"
#include "GameMath.h"
#include <cstdint>
#include <vector>

namespace tutorial
{
    struct AtlasRegion
    {
        GLuint texture = 0;
        Vec2 origin;
        Vec2 span;
    };

    class TextureAtlas
    {
    public:
        explicit TextureAtlas(bool nearest = false) : nearest(nearest)
        {
        }

        TextureAtlas(const TextureAtlas&) = delete;
        TextureAtlas& operator=(const TextureAtlas&) = delete;
        AtlasRegion Add(int width, int height, const unsigned char* pixels);
        void Clear();
        std::size_t PageCount() const;
        std::uint64_t Bytes() const;

    private:
        struct Page
        {
            GLuint texture = 0;
            int width = 2048, height = 2048;
            int x = 0, y = 0, rowHeight = 0;
        };

        bool nearest = false;
        std::vector<Page> pages;
    };
} // namespace tutorial
