#include "stdafx.h"
#include "TextureAtlas.h"
#include "PerformanceProfiler.h"
#include <algorithm>

namespace tutorial
{
    AtlasRegion TextureAtlas::Add(int width, int height, const unsigned char* pixels)
    {
        ProfileScope scope(PerfStage::TextureUpload);
        GLint maximum = 0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maximum);
        if (!pixels || width <= 0 || height <= 0 || width + 2 > maximum || height + 2 > maximum)
        {
            PerformanceProfiler::Get().Count(PerfCounter::AtlasAllocationFailures);
            return {};
        }
        Page* selected = nullptr;
        for (auto& page : pages)
        {
            if (width + 2 > page.width)
            {
                continue;
            }
            int x = page.x, y = page.y, row = page.rowHeight;
            if (x + width + 2 > page.width)
            {
                x = 0;
                y += row;
                row = 0;
            }
            if (y + height + 2 <= page.height)
            {
                page.x = x;
                page.y = y;
                page.rowHeight = row;
                selected = &page;
                break;
            }
        }
        if (!selected)
        {
            Page page;
            page.width = (std::min)(maximum, (std::max)(2048, width + 2));
            page.height = (std::min)(maximum, (std::max)(2048, height + 2));
            glGenTextures(1, &page.texture);
            glBindTexture(GL_TEXTURE_2D, page.texture);
            PerformanceProfiler::Get().Count(PerfCounter::TextureBinds);
            glTexImage2D(GL_TEXTURE_2D,
                         0,
                         GL_RGBA8,
                         page.width,
                         page.height,
                         0,
                         GL_RGBA,
                         GL_UNSIGNED_BYTE,
                         nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, nearest ? GL_NEAREST : GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, nearest ? GL_NEAREST : GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            pages.push_back(page);
            selected = &pages.back();
        }
        // Extruded one-pixel gutters prevent linear filtering from bleeding adjacent regions.
        std::vector<unsigned char> padded(static_cast<std::size_t>(width + 2) * (height + 2) * 4);
        for (int y = 0; y < height + 2; ++y)
        {
            int sourceY = (std::max)(0, (std::min)(height - 1, y - 1));
            for (int x = 0; x < width + 2; ++x)
            {
                int sourceX = (std::max)(0, (std::min)(width - 1, x - 1));
                for (int c = 0; c < 4; ++c)
                {
                    padded[(y * (width + 2) + x) * 4 + c] = pixels[(sourceY * width + sourceX) * 4 + c];
                }
            }
        }
        glBindTexture(GL_TEXTURE_2D, selected->texture);
        PerformanceProfiler::Get().Count(PerfCounter::TextureBinds);
        PerformanceProfiler::Get().Count(PerfCounter::TextureUploads);
        PerformanceProfiler::Get().Count(PerfCounter::TextureUploadBytes, padded.size());
        glTexSubImage2D(GL_TEXTURE_2D,
                        0,
                        selected->x,
                        selected->y,
                        width + 2,
                        height + 2,
                        GL_RGBA,
                        GL_UNSIGNED_BYTE,
                        padded.data());
        AtlasRegion region{
            selected->texture,
            Vec2(float(selected->x + 1) / selected->width, float(selected->y + 1) / selected->height),
            Vec2(float(width) / selected->width, float(height) / selected->height)};
        selected->x += width + 2;
        selected->rowHeight = (std::max)(selected->rowHeight, height + 2);
        return region;
    }

    void TextureAtlas::Clear()
    {
        for (auto& page : pages)
        {
            glDeleteTextures(1, &page.texture);
        }
        pages.clear();
    }

    std::size_t TextureAtlas::PageCount() const
    {
        return pages.size();
    }

    std::uint64_t TextureAtlas::Bytes() const
    {
        std::uint64_t bytes = 0;
        for (const auto& page : pages)
        {
            bytes += std::uint64_t(page.width) * page.height * 4;
        }
        return bytes;
    }
} // namespace tutorial
