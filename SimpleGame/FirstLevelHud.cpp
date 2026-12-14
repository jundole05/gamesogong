#include "stdafx.h"
#include "FirstLevel.h"
#include <algorithm>
#include <cmath>

namespace tutorial
{
    namespace
    {
        const std::string HudArt = "Resources/UI/Hud_v001/";

        std::string Art(const std::string& path)
        {
            return HudArt + path;
        }

        // Minimap area inside the frame (1040, 436, 224 x 206); it shows the tiles around the player.
        constexpr float MapX = 1054, MapY = 472, MapW = 196, MapH = 128;
        constexpr float MiniScale = 2.7f; // screen pixels per tile on the minimap

        unsigned GroundColour(Ground tile)
        {
            switch (tile)
            {
            case Ground::Water:
                return 0x3a7c93;
            case Ground::Path:
                return 0xb79c68;
            case Ground::Bridge:
                return 0x9a7a52;
            case Ground::Tree:
                return 0x34503b;
            case Ground::Rock:
                return 0x5a625d;
            default:
                return 0x6d8b5c;
            }
        }

        unsigned MixColour(unsigned a, unsigned b, float t)
        {
            auto channel = [&](int shift)
            {
                float x = float((a >> shift) & 255), y = float((b >> shift) & 255);
                return unsigned(x + (y - x) * t) << shift;
            };
            return channel(16) | channel(8) | channel(0);
        }
    } // namespace

    void FirstLevel::PlayerStatusFrame(TutorialRenderer& renderer)
    {
        // Logical 1280x720 coordinates; the portrait overlaps the bar plate like a unit frame.
        const Vec2 portrait(69, 606);
        if (!renderer.NineSlice(Art("status_frame_v001.png"), 92, 558, 334, 90, 24))
        {
            Panel(renderer, 92, 558, 334, 90);
        }
        renderer.Text(124, 565, player.GetName(), 15, Color(0xf1d39c));

        auto bar = [&](float y,
                       float height,
                       float ratio,
                       const char* fill,
                       unsigned fallback,
                       const std::wstring& value,
                       int textSize)
        {
            const float x = 106, width = 312;
            ratio = std::clamp(ratio, 0.f, 1.f);
            if (!renderer.NineSlice(Art("bar_trough_v001.png"), x, y, width, height, 8))
            {
                renderer.Rect(x, y, width, height, Color(0x080d12));
            }
            float inner = (width - 6) * ratio;
            if (inner > 0 && !renderer.Image(Art(fill), x + 3, y + 3, inner, height - 6))
            {
                renderer.Rect(x + 3, y + 3, inner, height - 6, Color(fallback));
            }
            float centre = x + width * .5f;
            float textY = y + (height - textSize - 6) * .5f;
            renderer.Text(centre + 1, textY + 1, value, textSize, Color(0x020506), true);
            renderer.Text(centre, textY, value, textSize, Color(0xf3f2dd), true);
        };

        int maxHealth = (std::max)(1, progress.MaxHealth());
        int currentHealth = (std::max)(0, (std::min)(health, maxHealth));
        bool lowHealth = currentHealth * 4 <= maxHealth;
        bar(586,
            29,
            float(currentHealth) / maxHealth,
            lowHealth ? "bar_health_low_v001.png" : "bar_health_v001.png",
            lowHealth ? 0x923f31 : 0x276b37,
            std::to_wstring(currentHealth) + L" / " + std::to_wstring(maxHealth),
            16);
        int nextExperience = (std::max)(1, progress.NextLevelExperience());
        bar(620,
            20,
            float(progress.experience) / nextExperience,
            "bar_exp_v001.png",
            0x435d8b,
            L"경험치 " + std::to_wstring(progress.experience) + L" / " + std::to_wstring(nextExperience),
            12);

        renderer.Ellipse(portrait + Vec2(3, 3), 48, 48, Color(0x000509, .55f), 64);
        renderer.Ellipse(portrait, 40, 40, Color(0x151d24), 64);
        renderer.PlayerPortrait(portrait, 37, progress.equipped[1].IconKey());
        if (!renderer.Image(Art("portrait_ring_v001.png"), portrait.x - 50, portrait.y - 50, 100, 100))
        {
            renderer.Ellipse(portrait, 43, 43, Color(0x9c8449, .6f), 64);
        }

        Vec2 badge = portrait + Vec2(-31, 31);
        if (!renderer.Image(Art("level_badge_v001.png"), badge.x - 20, badge.y - 20, 40, 40))
        {
            renderer.Ellipse(badge, 16, 16, Color(0xbda564), 40);
            renderer.Ellipse(badge, 13, 13, Color(0x182226), 40);
        }
        renderer.Text(badge.x + 1, badge.y - 9, std::to_wstring(progress.level), 15, Color(0x020506), true);
        renderer.Text(badge.x, badge.y - 10, std::to_wstring(progress.level), 15, Color(0xf5db70), true);
    }

    void FirstLevel::EnsureMapTextures()
    {
        auto upload = [](unsigned& texture, int w, int h, const std::vector<unsigned char>& rgba)
        {
            if (!texture)
            {
                GLuint id = 0;
                glGenTextures(1, &id);
                texture = id;
                glBindTexture(GL_TEXTURE_2D, id);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            }
            glBindTexture(GL_TEXTURE_2D, texture);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
        };
        if (mapTextureDirty)
        {
            // One pixel per tile; each outer region tints its ground, village squares are lighter.
            std::vector<unsigned char> rgba(size_t(LevelMap::Width) * LevelMap::Height * 4);
            for (int y = 0; y < LevelMap::Height; ++y)
            {
                for (int x = 0; x < LevelMap::Width; ++x)
                {
                    Ground tile = map.At(x, y);
                    unsigned colour = GroundColour(tile);
                    Vec2 p(x + .5f, y + .5f);
                    int region = OuterRegionAt(p);
                    if (region >= 0 &&
                        (tile == Ground::Grass || tile == Ground::Tree || tile == Ground::Rock))
                    {
                        colour = MixColour(colour, RegionDefinitions()[region].tint, .35f);
                    }
                    if (VillageAt(p, 10) >= 0 && tile == Ground::Grass)
                    {
                        colour = MixColour(colour, 0xc8b88c, .25f);
                    }
                    size_t at = (size_t(y) * LevelMap::Width + x) * 4;
                    rgba[at] = (colour >> 16) & 255;
                    rgba[at + 1] = (colour >> 8) & 255;
                    rgba[at + 2] = colour & 255;
                    rgba[at + 3] = 255;
                }
            }
            upload(mapTexture, LevelMap::Width, LevelMap::Height, rgba);
            mapTextureDirty = false;
        }
        if (exploredDirty)
        {
            std::vector<unsigned char> rgba(size_t(ExploreColumns) * ExploreRows * 4);
            for (int i = 0; i < ExploreColumns * ExploreRows; ++i)
            {
                rgba[i * 4] = 10;
                rgba[i * 4 + 1] = 16;
                rgba[i * 4 + 2] = 22;
                rgba[i * 4 + 3] = explored[i] ? 0 : 236;
            }
            upload(fogTexture, ExploreColumns, ExploreRows, rgba);
            exploredDirty = false;
        }
    }

    void FirstLevel::MarkExplored()
    {
        constexpr float Radius = 16; // tiles revealed around the player
        Vec2 p = player.GetPosition();
        int c0 = (std::max)(0, int((p.x - Radius) / ExploreCell)),
            c1 = (std::min)(ExploreColumns - 1, int((p.x + Radius) / ExploreCell));
        int r0 = (std::max)(0, int((p.y - Radius) / ExploreCell)),
            r1 = (std::min)(ExploreRows - 1, int((p.y + Radius) / ExploreCell));
        for (int r = r0; r <= r1; ++r)
        {
            for (int c = c0; c <= c1; ++c)
            {
                Vec2 cell((c + .5f) * ExploreCell, (r + .5f) * ExploreCell);
                Vec2 d = cell - p;
                auto& seen = explored[r * ExploreColumns + c];
                if (!seen && d.x * d.x + d.y * d.y <= Radius * Radius)
                {
                    seen = 1;
                    exploredDirty = true;
                }
            }
        }
    }

    std::string FirstLevel::EncodeExplored() const
    {
        // Run-length text: "<count><0|1>" pairs, e.g. "120a3b" means 120 hidden then 3 revealed.
        std::string text;
        size_t i = 0;
        while (i < explored.size())
        {
            size_t run = 1;
            while (i + run < explored.size() && explored[i + run] == explored[i])
            {
                ++run;
            }
            text += std::to_string(run) + (explored[i] ? 'b' : 'a');
            i += run;
        }
        return text;
    }

    void FirstLevel::DecodeExplored(const std::string& text)
    {
        std::fill(explored.begin(), explored.end(), 0);
        size_t at = 0, count = 0;
        for (char c : text)
        {
            if (c >= '0' && c <= '9')
            {
                count = count * 10 + size_t(c - '0');
                continue;
            }
            for (size_t k = 0; k < count && at < explored.size(); ++k)
            {
                explored[at++] = c == 'b' ? 1 : 0;
            }
            count = 0;
        }
        exploredDirty = true;
    }

    void FirstLevel::DrawMapLayer(TutorialRenderer& renderer, const MapView& view, bool full)
    {
        EnsureMapTextures();
        // Visible part of the map texture.
        Vec2 uv0(view.origin.x / LevelMap::Width, view.origin.y / LevelMap::Height);
        Vec2 uv1((view.origin.x + view.w / view.scale) / LevelMap::Width,
                 (view.origin.y + view.h / view.scale) / LevelMap::Height);
        renderer.Rect(view.x, view.y, view.w, view.h, Color(0x0a1016));
        renderer.TextureQuad(mapTexture, view.x, view.y, view.w, view.h, Color(), uv0, uv1);
        renderer.TextureQuad(fogTexture, view.x, view.y, view.w, view.h, Color(), uv0, uv1);

        auto revealed = [&](Vec2 world)
        {
            int c = int(world.x) / ExploreCell, r = int(world.y) / ExploreCell;
            return c >= 0 && r >= 0 && c < ExploreColumns && r < ExploreRows &&
                   explored[r * ExploreColumns + c];
        };
        auto icon = [&](const char* name, Vec2 world, float size, unsigned fallback)
        {
            Vec2 p = view.Screen(world);
            if (!view.Inside(p))
            {
                return;
            }
            if (!renderer.Image(Art(std::string("Map/map_") + name + "_v001.png"),
                                p.x - size / 2,
                                p.y - size / 2,
                                size,
                                size))
            {
                renderer.Ellipse(p, size / 3, size / 3, Color(fallback), 12);
            }
        };
        auto dot = [&](Vec2 world, float radius, unsigned colour)
        {
            Vec2 p = view.Screen(world);
            if (view.Inside(p) && revealed(world))
            {
                renderer.Ellipse(p, radius, radius, Color(colour), 8);
            }
        };
        if (!full) // living things only on the close-up minimap
        {
            for (const auto& npc : residents)
            {
                if (npc.health > 0 && npc.IsVisible() && QuestMarker(npc) == 0)
                {
                    dot(npc.GetPosition(), 1.6f, npc.job == Profession::Raider ? 0xdc6980 : 0x8cdef0);
                }
            }
            for (const auto& enemy : enemies)
            {
                if (enemy.IsVisible() && enemy.health > 0)
                {
                    dot(enemy.GetPosition(), 1.6f, 0xee7f7e);
                }
            }
            for (const auto& item : loot)
            {
                if (item.IsVisible())
                {
                    dot(item.GetPosition(), 2, 0xf5d884);
                }
            }
        }
        float villageIcon = full ? 18.f : 14.f;
        int nameSize = full ? 14 : 9;
        for (const auto& place : VillageDefinitions())
        {
            Vec2 p = view.Screen(place.centre);
            icon("village", place.centre, villageIcon, 0xf0d287);
            if (view.Inside(p) && revealed(place.centre))
            {
                float lift = villageIcon + 4;
                renderer.Text(p.x + 1, p.y - lift + 1, place.name, nameSize, Color(0x05080b), true);
                renderer.Text(p.x, p.y - lift, place.name, nameSize, Color(0xf2e0aa), true);
            }
        }
        if (full) // outer regions: names are always shown, only the land itself stays hidden
        {
            for (const auto& region : RegionDefinitions())
            {
                Vec2 p = view.Screen(region.centre);
                std::wstring name = region.name;
                renderer.Text(p.x + 2, p.y + 2, name, 20, Color(0x05080b, .8f), true);
                renderer.Text(p.x, p.y, name, 20, Color(0xe8d8b4, .9f), true);
            }
        }
        // Region landmarks appear once their spot has been seen.
        static const char* landmarkIcons[] = {"landmark_fortress",
                                              "landmark_seraph",
                                              "landmark_marsh",
                                              "landmark_ember"};
        for (size_t i = 0; i < LandmarkSites().size() && i < 4; ++i)
        {
            Vec2 site = LandmarkSites()[i].position;
            if (revealed(site))
            {
                icon(landmarkIcons[i], site, full ? 18.f : 14.f, 0xd8c08a);
            }
        }
        for (size_t i = 0; i < waystones.size(); ++i) // waystones, once their spot is seen
        {
            Vec2 at = waystones[i].actor.GetPosition();
            if (revealed(at))
            {
                icon(WaystoneActive(i) ? "waystone" : "waystone_off", at, full ? 14.f : 11.f, 0x62e4ff);
            }
        }
        for (const auto& treasury : treasuries)
        {
            const bool raided = treasury.village == world.raidVillage;
            Vec2 mark = view.Screen(treasury.actor.GetPosition());
            if (raided && view.Inside(mark)) // an alarm: shown even where the map is still dark
            {
                float pulse = .5f + .5f * std::sin(time * 6);
                float radius = (full ? 12.f : 9.f) + pulse * 4;
                renderer.Ellipse(mark, radius, radius, Color(0xe0442e, .35f + pulse * .3f), 20);
            }
            if (raided || revealed(treasury.actor.GetPosition()))
            {
                icon("treasury", treasury.actor.GetPosition(), full ? 14.f : 11.f, 0xe2b84c);
            }
        }
        if (const Enemy* boss = Boss(); boss && boss->health > 0)
        {
            Vec2 mark = view.Screen(boss->GetPosition()); // at the map's edge when it is further away
            const float margin = full ? 12.f : 10.f;
            mark.x = (std::max)(view.x + margin, (std::min)(view.x + view.w - margin, mark.x));
            mark.y = (std::max)(view.y + margin, (std::min)(view.y + view.h - margin, mark.y));
            float pulse = .5f + .5f * std::sin(time * 5);
            float radius = (full ? 12.f : 9.f) + pulse * 4;
            renderer.Ellipse(mark, radius, radius, Color(0xb03ae0, .3f + pulse * .3f), 20);
            float size = full ? 18.f : 15.f;
            if (!renderer
                     .Image(Art("Map/map_boss_v001.png"), mark.x - size / 2, mark.y - size / 2, size, size))
            {
                renderer.Ellipse(mark, size / 3, size / 3, Color(0xe25a7a), 12);
            }
        }
        for (const auto& board : questBoards) // region quests: offer and report at the board
        {
            const auto& stage = RegionQuestStage(board.region);
            if (stage == "inactive" || RegionQuestReady(board.region))
            {
                icon(stage == "inactive" ? "quest" : "turnin",
                     board.actor.GetPosition(),
                     full ? 14.f : 12.f,
                     0xf1d39c);
            }
            else if (stage == "active" &&
                     !world.memories.count("region_quest_" + std::to_string(board.region) + "_found") &&
                     board.region < int(LandmarkSites().size()))
            {
                icon("quest", LandmarkSites()[board.region].position, full ? 14.f : 12.f, 0xf1d39c);
            }
        }
        for (size_t i = 0; i < chests.size(); ++i) // unopened reward chests, once their spot is seen
        {
            if (!chestOpened[i] && revealed(chests[i].GetPosition()))
            {
                icon("chest", chests[i].GetPosition(), full ? 13.f : 11.f, 0xe9bd4c);
            }
        }
        icon("camp", LevelMap::Camp(), full ? 14.f : 12.f, 0x9dd9c2);

        // Quest targets: places to visit and people to talk to.
        bool gather = EventStage("EVENT_HERB_PATH") == "active" && world.promised && world.herbs == 0;
        if (gather)
        {
            icon("quest", herbSite.GetPosition(), 12, 0xf1d39c);
        }
        else
        {
            dot(herbSite.GetPosition(), 2.5f, 0x8ee38f);
        }
        if (!world.memories.count("evidence_residue"))
        {
            icon("quest", relicSite.GetPosition(), 12, 0xf1d39c);
        }
        else
        {
            dot(relicSite.GetPosition(), 2.5f, 0xc49cf2);
        }
        for (const auto& npc : residents)
        {
            int marker = npc.health > 0 ? QuestMarker(npc) : 0;
            if (marker != 0)
            {
                icon(marker == 1 ? "quest" : "turnin", npc.GetPosition(), 12, 0x6edeec);
            }
        }

        if (player.IsVisible())
        {
            Vec2 p = view.Screen(player.GetPosition());
            Vec2 f = facing;
            float length = std::hypot(f.x, f.y);
            f = length > .001f ? f * (1 / length) : Vec2{1, 0};
            Vec2 side{-f.y, f.x};
            float size = full ? 9.f : 7.f;
            auto corner = [&](float along, float across)
            {
                return p + f * along + side * across;
            };
            if (!renderer.ImageQuad(
                    Art("Map/map_player_v001.png"),
                    {0, 0},
                    {16, 16},
                    {corner(-size, -size), corner(size, -size), corner(size, size), corner(-size, size)}))
            {
                renderer.Ellipse(p, 3, 3, Color(0xffffff), 8);
            }
        }
    }

    void FirstLevel::DrawMinimap(TutorialRenderer& renderer)
    {
        if (!renderer.NineSlice(Art("minimap_frame_v001.png"), 1040, 436, 224, 206, 40))
        {
            Panel(renderer, 1040, 436, 224, 206);
        }
        renderer.Text(1054, 446, L"지도", 14, Color(0xf1d39c));
        renderer.TextFit(1090, 447, 160, 16, PlaceName(player.GetPosition()), 12, Color(0xe8d8b4), true);

        // A window centred on the player, kept inside the map at the edges.
        float spanX = MapW / MiniScale, spanY = MapH / MiniScale;
        Vec2 hero = player.GetPosition();
        Vec2 origin((std::max)(0.f, (std::min)(LevelMap::Width - spanX, hero.x - spanX / 2)),
                    (std::max)(0.f, (std::min)(LevelMap::Height - spanY, hero.y - spanY / 2)));
        DrawMapLayer(renderer, {MapX, MapY, MapW, MapH, origin, MiniScale}, false);

        // Legend under the map.
        float lx = 1056, ly = 606;
        auto legend = [&](const char* name, unsigned colour, const wchar_t* text)
        {
            if (name)
            {
                renderer.Image(Art(std::string("Map/map_") + name + "_v001.png"), lx + 1, ly + 2, 11, 11);
            }
            else
            {
                renderer.Ellipse({lx + 6, ly + 7}, 2.5f, 2.5f, Color(colour), 8);
            }
            renderer.Text(lx + 14, ly + 1, text, 10, Color(0xc4d6cc));
            lx += 14 + renderer.MeasureText(text, 10).x + 6;
        };
        legend("quest", 0xf1d39c, L"할 일");
        legend(nullptr, 0xf5d884, L"전리품");
        legend(nullptr, 0xee7f7e, L"적");
        // Right-aligned key hint, never drawn over the legend entries.
        const wchar_t* hint = L"M 지도";
        renderer.Text((std::max)(lx + 4, 1250 - renderer.MeasureText(hint, 10).x),
                      ly + 1,
                      hint,
                      10,
                      Color(0x9a9c96));
    }

    void FirstLevel::DrawFullMap(TutorialRenderer& renderer)
    {
        renderer.Rect(0, 0, 1280, 720, Color(0x050a10, .62f));
        const std::string frames = "Resources/UI/Inventory_v001/Frames/";
        if (!renderer.NineSlice(frames + "panel_frame.png", 110, 56, 1060, 620, 40))
        {
            Panel(renderer, 110, 56, 1060, 620);
        }
        if (!renderer.Image(frames + "header_ribbon.png", 460, 34, 360, 56))
        {
            renderer.Rect(482, 38, 316, 40, Color(0x70462a));
        }
        renderer.Text(640, 46, L"에르마린 지도", 24, Color(0xf1d39c), true);
        float scale = (std::min)(1000.f / LevelMap::Width, 540.f / LevelMap::Height);
        float w = LevelMap::Width * scale, h = LevelMap::Height * scale;
        float x = 640 - w / 2, y = 100 + (540 - h) / 2;
        renderer.Rect(x - 3, y - 3, w + 6, h + 6, Color(0x60482c));
        DrawMapLayer(renderer, {x, y, w, h, {0, 0}, scale}, true);
        renderer.Text(640, 650, L"가 본 곳만 지도에 밝혀집니다 · M / Esc 닫기", 13, Color(0x9a9c96), true);
    }
} // namespace tutorial
