#include "TutorialRenderer.h"
#include "ManifestJson.h"
#include "ResourceIO.h"

namespace tutorial
{
    TutorialRenderer::UIImage& TutorialRenderer::LoadUIImage(const std::string& name)
    {
        auto entry = uiImages.emplace(name, UIImage{});
        if (!entry.second)
        {
            return entry.first->second;
        }
        auto& image = entry.first->second;
        auto bytes = ReadResource(name);
        std::vector<unsigned char> pixels;
        if (!bytes.empty() && skeletal::DecodePNG(std::vector<unsigned char>(bytes.begin(), bytes.end()),
                                                  image.width,
                                                  image.height,
                                                  pixels))
        {
            image.region = spriteAtlas.Add(image.width, image.height, pixels.data());
        }
        PerformanceProfiler::Get().WorldEvent("{\"event\":\"ui_image_load\",\"path\":\"" + name +
                                              "\",\"loaded\":" + (image.region.texture ? "true" : "false") +
                                              "}");
        return image;
    }

    Vec2 TutorialRenderer::PrepareImage(const std::string& name)
    {
        auto& image = LoadUIImage(name);
        return image.region.texture ? Vec2(float(image.width), float(image.height)) : Vec2();
    }

    bool TutorialRenderer::ImageRegion(const std::string& name,
                                       Vec2 source,
                                       Vec2 extent,
                                       Vec2 p,
                                       Vec2 size,
                                       Color tint)
    {
        if (size.x <= 0 || size.y <= 0)
        {
            return false;
        }
        return ImageQuad(name, source, extent, {p, p + Vec2(size.x, 0), p + size, p + Vec2(0, size.y)}, tint);
    }

    void TutorialRenderer::TextureQuad(GLuint texture,
                                       float x,
                                       float y,
                                       float w,
                                       float h,
                                       Color tint,
                                       Vec2 uv0,
                                       Vec2 uv1)
    {
        if (!texture)
        {
            return;
        }
        AtlasRegion region{texture, uv0, uv1 - uv0};
        auto previous = activeRegion;
        Texture(region);
        Push({x, y}, {0, 0}, tint);
        Push({x + w, y}, {1, 0}, tint);
        Push({x + w, y + h}, {1, 1}, tint);
        Push({x, y}, {0, 0}, tint);
        Push({x + w, y + h}, {1, 1}, tint);
        Push({x, y + h}, {0, 1}, tint);
        Texture(previous);
    }

    bool TutorialRenderer::ImageQuad(const std::string& name,
                                     Vec2 source,
                                     Vec2 extent,
                                     const std::array<Vec2, 4>& corners,
                                     Color tint,
                                     bool additive)
    {
        auto& image = LoadUIImage(name);
        if (!image.region.texture || source.x < 0 || source.y < 0 || extent.x <= 0 || extent.y <= 0 ||
            source.x + extent.x > image.width || source.y + extent.y > image.height)
        {
            return false;
        }
        AtlasRegion region = image.region;
        region.origin = region.origin +
                        Vec2(region.span.x * source.x / image.width, region.span.y * source.y / image.height);
        region.span = {region.span.x * extent.x / image.width, region.span.y * extent.y / image.height};
        auto previous = activeRegion;
        Texture(region);
        additiveImage = additive;
        Push(corners[0], {0, 0}, tint);
        Push(corners[1], {1, 0}, tint);
        Push(corners[2], {1, 1}, tint);
        Push(corners[0], {0, 0}, tint);
        Push(corners[2], {1, 1}, tint);
        Push(corners[3], {0, 1}, tint);
        additiveImage = false;
        Texture(previous);
        return true;
    }

    bool TutorialRenderer::Image(const std::string& name, float x, float y, float w, float h, Color tint)
    {
        auto& image = LoadUIImage(name);
        return ImageRegion(name, {}, {float(image.width), float(image.height)}, {x, y}, {w, h}, tint);
    }

    bool TutorialRenderer::ImageFit(const std::string& name, float x, float y, float w, float h)
    {
        auto& image = LoadUIImage(name);
        if (!image.region.texture || image.width <= 0 || image.height <= 0 || w <= 0 || h <= 0)
        {
            return false;
        }
        float scale = (std::min)(w / image.width, h / image.height);
        float width = image.width * scale, height = image.height * scale;
        return Image(name, x + (w - width) / 2, y + (h - height) / 2, width, height);
    }

    bool TutorialRenderer::ImageCircle(const std::string& name, Vec2 centre, float radius)
    {
        auto& image = LoadUIImage(name);
        if (!image.region.texture || image.width <= 0 || image.height <= 0 || radius <= 0)
        {
            return false;
        }
        float side = float((std::min)(image.width, image.height));
        Vec2 span(side / image.width, side / image.height);
        auto uv = [&](Vec2 p)
        {
            return Vec2(.5f + p.x * span.x / 2, .5f + p.y * span.y / 2);
        };
        auto previous = activeRegion;
        Texture(image.region);
        const auto& points = Circle(64);
        for (size_t i = 1; i < points.size(); ++i)
        {
            Push(centre, {.5f, .5f}, Color());
            Push(centre + points[i - 1] * radius, uv(points[i - 1]), Color());
            Push(centre + points[i] * radius, uv(points[i]), Color());
        }
        Texture(previous);
        return true;
    }

    bool TutorialRenderer::NineSlice(const std::string& name,
                                     float x,
                                     float y,
                                     float w,
                                     float h,
                                     float corner)
    {
        auto& image = LoadUIImage(name);
        if (!image.region.texture || corner <= 0 || corner * 2 > image.width || corner * 2 > image.height ||
            w <= 0 || h <= 0)
        {
            return false;
        }
        float dx = (std::min)(corner, w / 2), dy = (std::min)(corner, h / 2);
        float sx[] = {0, corner, float(image.width) - corner, float(image.width)};
        float sy[] = {0, corner, float(image.height) - corner, float(image.height)};
        float tx[] = {x, x + dx, x + w - dx, x + w}, ty[] = {y, y + dy, y + h - dy, y + h};
        for (int j = 0; j < 3; ++j)
        {
            for (int i = 0; i < 3; ++i)
            {
                ImageRegion(name,
                            {sx[i], sy[j]},
                            {sx[i + 1] - sx[i], sy[j + 1] - sy[j]},
                            {tx[i], ty[j]},
                            {tx[i + 1] - tx[i], ty[j + 1] - ty[j]});
            }
        }
        return true;
    }

    bool TutorialRenderer::ItemIcon(const std::string& key, float x, float y, float w, float h)
    {
        if (!itemCellsLoaded)
        {
            itemCellsLoaded = true;
            try
            {
                auto json = ManifestJson::Parse(
                    ReadResource("Resources/UI/Inventory_v001/Atlas/items_atlas_v001.json"));
                for (const auto& entry : json.At("cells").object)
                {
                    if (entry.second.array.size() != 4)
                    {
                        continue;
                    }
                    std::array<int, 4> rect{};
                    for (int i = 0; i < 4; ++i)
                    {
                        rect[i] = int(entry.second.array[i].Number());
                    }
                    itemCells.emplace(entry.first, rect);
                }
            }
            catch (const std::exception&)
            {
                itemCells.clear();
            }
        }
        auto found = itemCells.find(key);
        if (found == itemCells.end())
        {
            return false;
        }
        const auto& r = found->second;
        return ImageRegion("Resources/UI/Inventory_v001/Atlas/items_atlas_v001.png",
                           {float(r[0]), float(r[1])},
                           {float(r[2]), float(r[3])},
                           {x, y},
                           {w, h});
    }
} // namespace tutorial
