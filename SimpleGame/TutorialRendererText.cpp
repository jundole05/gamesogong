#include "TutorialRenderer.h"
#include <windows.h>
#include <algorithm>
#include <cmath>

namespace tutorial
{
    Vec2 TutorialRenderer::MeasureText(const std::wstring& text, int size)
    {
        size = GameFont::Size(size);
        auto key = std::make_pair(size, text);
        auto found = textMetrics.find(key);
        if (found != textMetrics.end())
        {
            return found->second;
        }
        ProfileScope scope(PerfStage::TextLayout);
        HDC dc = CreateCompatibleDC(nullptr);
        HFONT font = gameFont.Create(size);
        SIZE extent{};
        if (!dc || !font)
        {
            if (dc)
            {
                DeleteDC(dc);
            }
            if (font)
            {
                DeleteObject(font);
            }
            return {};
        }
        auto old = SelectObject(dc, font);
        GetTextExtentPoint32W(dc, text.c_str(), int(text.size()), &extent);
        SelectObject(dc, old);
        DeleteObject(font);
        DeleteDC(dc);
        Vec2 value(float(extent.cx + 4), float(size + 4));
        if (textMetrics.size() >= 1024)
        {
            textMetrics.clear();
        }
        textMetrics.emplace(std::move(key), value);
        return value;
    }

    void TutorialRenderer::TextFit(float x,
                                   float y,
                                   float width,
                                   float height,
                                   const std::wstring& text,
                                   int size,
                                   Color color,
                                   bool rightAligned)
    {
        if (width <= 0 || height <= 0)
        {
            return;
        }
        size = GameFont::Size(size);
        while (size > 11 && (MeasureText(text, size).x > width || MeasureText(text, size).y > height))
        {
            size -= 11;
        }
        std::wstring shown = text;
        if (MeasureText(shown, size).x > width)
        {
            size_t low = 0, high = shown.size();
            while (low < high)
            {
                size_t mid = (low + high + 1) / 2;
                if (MeasureText(shown.substr(0, mid) + L"…", size).x <= width)
                {
                    low = mid;
                }
                else
                {
                    high = mid - 1;
                }
            }
            shown = shown.substr(0, low) + L"…";
        }
        if (MeasureText(shown, size).x <= width && size + 2 <= height)
        {
            if (rightAligned)
            {
                x += width - MeasureText(shown, size).x;
            }
            Text(x, y, shown, size, color);
        }
    }

    void TutorialRenderer::Text(float x,
                                float y,
                                const std::wstring& text,
                                int size,
                                Color color,
                                bool centred)
    {
        if (text.empty())
        {
            return;
        }
        size = GameFont::Size(size);
        auto get = [&](int pixels, const std::wstring& value) -> Label
        {
            auto key = std::make_pair(pixels, value);
            auto found = labels.find(key);
            if (found != labels.end())
            {
                PerformanceProfiler::Get().Count(PerfCounter::TextCacheHits);
                return found->second;
            }
            PerformanceProfiler::Get().Count(PerfCounter::TextCacheMisses);
            if (labels.size() >= 512 || textAtlas.PageCount() >= 4)
            {
                Flush();
                textAtlas.Clear();
                labels.clear();
                Texture(whiteRegion);
                PerformanceProfiler::Get().Count(PerfCounter::TextCacheResets);
            }
            return labels.emplace(key, MakeLabel(value, pixels)).first->second;
        };
        Label l = get(size, text);
        while (size > 11 && l.width > 1280)
        {
            size -= 11;
            l = get(size, text);
        }
        if (!l.region.texture)
        {
            return;
        }
        if (l.width > 1280)
        {
            TextFit(0, y, 1280, 720 - y, text, 11, color);
            return;
        }
        Vec2 origin(x, y);
        for (auto it = actorTransforms.rbegin(); it != actorTransforms.rend(); ++it)
        {
            Vec2 local = origin - it->pivot;
            local = {local.x * it->scale.x, local.y * it->scale.y};
            origin =
                it->pivot + it->offset +
                Vec2(local.x * it->cosine - local.y * it->sine, local.x * it->sine + local.y * it->cosine);
        }
        x = origin.x - (centred ? l.width * .5f : 0);
        y = origin.y;
        if (x + l.width < 0 || x > 1280 || y + l.height < 0 || y > 720)
        {
            return;
        }
        x = (std::max)(0.f, (std::min)(1280.f - l.width, x));
        y = (std::max)(0.f, (std::min)(720.f - l.height, y));
        // Snap to physical pixels. Actor transforms move the text anchor but do not resample the font grid.
        float sx = (std::max)(1, viewW) / 1280.f, sy = (std::max)(1, viewH) / 720.f;
        x = std::round(x * sx) / sx;
        y = std::round(y * sy) / sy;
        Texture(l.region);
        screenText = true;
        Push({x, y}, {0, 0}, color);
        Push({x + l.width, y}, {1, 0}, color);
        Push({x + l.width, y + l.height}, {1, 1}, color);
        Push({x, y}, {0, 0}, color);
        Push({x + l.width, y + l.height}, {1, 1}, color);
        Push({x, y + l.height}, {0, 1}, color);
        screenText = false;
    }

    void TutorialRenderer::TextBlock(float x,
                                     float y,
                                     int maxWidth,
                                     const std::wstring& text,
                                     int size,
                                     Color color,
                                     int maxHeight)
    {
        if (maxWidth <= 0 || text.empty())
        {
            return;
        }
        size = GameFont::Size(size);
        maxHeight = maxHeight < 0 ? (std::max)(0, int(720 - y)) : maxHeight;
        auto wrap = [&](int pixels) -> const std::vector<std::wstring>&
        {
            auto key = std::make_pair(pixels, std::to_wstring(maxWidth) + L":" + text);
            auto found = wrapped.find(key);
            if (found != wrapped.end())
            {
                return found->second;
            }
            ProfileScope scope(PerfStage::TextLayout);
            std::vector<std::wstring> lines;
            HDC dc = CreateCompatibleDC(nullptr);
            HFONT font = gameFont.Create(pixels);
            if (!dc || !font)
            {
                if (dc)
                {
                    DeleteDC(dc);
                }
                if (font)
                {
                    DeleteObject(font);
                }
                lines.push_back(text);
            }
            else
            {
                auto old = SelectObject(dc, font);
                size_t offset = 0;
                while (offset < text.size())
                {
                    if (text[offset] == L'\n')
                    {
                        lines.emplace_back();
                        ++offset;
                        continue;
                    }
                    size_t end = text.find(L'\n', offset);
                    if (end == std::wstring::npos)
                    {
                        end = text.size();
                    }
                    int count = 0;
                    SIZE extent{};
                    GetTextExtentExPointW(dc,
                                          text.c_str() + offset,
                                          int(end - offset),
                                          maxWidth - 4,
                                          &count,
                                          nullptr,
                                          &extent);
                    count = (std::max)(1, count);
                    if (offset + count < end)
                    {
                        int space = count - 1;
                        while (space > count / 2 && text[offset + space] != L' ')
                        {
                            --space;
                        }
                        if (text[offset + space] == L' ')
                        {
                            count = space;
                        }
                    }
                    lines.push_back(text.substr(offset, size_t(count)));
                    offset += count;
                    while (offset < text.size() && (text[offset] == L' ' || text[offset] == L'\r'))
                    {
                        ++offset;
                    }
                    if (offset == end && offset < text.size())
                    {
                        ++offset;
                    }
                }
                SelectObject(dc, old);
                DeleteObject(font);
                DeleteDC(dc);
            }
            if (wrapped.size() > 256)
            {
                wrapped.clear();
            }
            return wrapped.emplace(std::move(key), std::move(lines)).first->second;
        };
        while (size > 11 && int(wrap(size).size()) * (size + 4) > maxHeight)
        {
            size -= 11;
        }
        const auto& lines = wrap(size);
        int rows = maxHeight / (size + 4);
        for (int i = 0; i < (std::min)(rows, int(lines.size())); ++i)
        {
            std::wstring value = lines[size_t(i)];
            if (i == rows - 1 && rows < int(lines.size()))
            {
                value += L"…";
            }
            TextFit(x, y + i * (size + 4), float(maxWidth), float(size + 4), value, size, color);
        }
    }
} // namespace tutorial
