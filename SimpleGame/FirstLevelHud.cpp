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

        // Minimap area inside the frame (1040, 436, 224 x 206): 98 x 64 cells of 2 px.
        constexpr float MapX = 1054, MapY = 472, MapW = 196, MapH = 128;
        constexpr int MapColumns = 98, MapRows = 64;

        Vec2 MiniPosition(Vec2 position)
        {
            return {MapX + position.x * (MapW / LevelMap::Width),
                    MapY + position.y * (MapH / LevelMap::Height)};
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
        renderer.PlayerPortrait(portrait, 37);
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

    void FirstLevel::DrawMinimap(TutorialRenderer& renderer)
    {
        if (!renderer.NineSlice(Art("minimap_frame_v001.png"), 1040, 436, 224, 206, 40))
        {
            Panel(renderer, 1040, 436, 224, 206);
        }
        int village = VillageAt(player.GetPosition());
        renderer.Text(1054, 446, L"지도", 14, Color(0xf1d39c));
        renderer.TextFit(1090,
                         447,
                         160,
                         16,
                         village >= 0 ? std::wstring(VillageDefinitions()[village].name) : L"마을 사이 숲길",
                         12,
                         Color(0xe8d8b4),
                         true);

        for (int y = 0; y < MapRows; ++y)
        {
            for (int x = 0; x < MapColumns; ++x)
            {
                int tx = x * LevelMap::Width / MapColumns, ty = y * LevelMap::Height / MapRows;
                unsigned colour = 0x6d8b5c;
                switch (map.At(tx, ty))
                {
                case Ground::Water:
                    colour = 0x3a7c93;
                    break;
                case Ground::Path:
                    colour = 0xb79c68;
                    break;
                case Ground::Bridge:
                    colour = 0x9a7a52;
                    break;
                case Ground::Tree:
                    colour = 0x34503b;
                    break;
                case Ground::Rock:
                    colour = 0x5a625d;
                    break;
                default:
                    break;
                }
                renderer.Rect(MapX + x * 2.f, MapY + y * 2.f, 2, 2, Color(colour));
            }
        }

        auto icon = [&](const char* name, Vec2 p, float size, unsigned fallback)
        {
            if (!renderer.Image(Art(std::string("Map/map_") + name + "_v001.png"),
                                p.x - size / 2,
                                p.y - size / 2,
                                size,
                                size))
            {
                renderer.Ellipse(p, size / 3, size / 3, Color(fallback), 12);
            }
        };
        for (const auto& npc : residents)
        {
            if (npc.health > 0 && npc.IsVisible() && QuestMarker(npc) == 0)
            {
                renderer.Ellipse(MiniPosition(npc.GetPosition()),
                                 1.5f,
                                 1.5f,
                                 Color(npc.job == Profession::Raider ? 0xdc6980 : 0x8cdef0),
                                 8);
            }
        }
        for (const auto& enemy : enemies)
        {
            if (enemy.IsVisible() && enemy.health > 0)
            {
                renderer.Ellipse(MiniPosition(enemy.GetPosition()), 1.5f, 1.5f, Color(0xee7f7e), 8);
            }
        }
        for (const auto& item : loot)
        {
            if (item.IsVisible())
            {
                renderer.Ellipse(MiniPosition(item.GetPosition()), 2, 2, Color(0xf5d884), 8);
            }
        }
        for (const auto& place : VillageDefinitions())
        {
            Vec2 p = MiniPosition(place.centre);
            icon("village", p, 14, 0xf0d287);
            renderer.Text(p.x + 1, p.y - 18, place.name, 9, Color(0x05080b), true);
            renderer.Text(p.x, p.y - 19, place.name, 9, Color(0xf2e0aa), true);
        }
        icon("camp", MiniPosition(LevelMap::Camp()), 12, 0x9dd9c2);

        // Quest targets: places to visit and people to talk to.
        bool gather = EventStage("EVENT_HERB_PATH") == "active" && world.promised && world.herbs == 0;
        if (gather)
        {
            icon("quest", MiniPosition(herbSite.GetPosition()), 12, 0xf1d39c);
        }
        else
        {
            renderer.Ellipse(MiniPosition(herbSite.GetPosition()), 2.5f, 2.5f, Color(0x8ee38f), 8);
        }
        if (!world.memories.count("evidence_residue"))
        {
            icon("quest", MiniPosition(relicSite.GetPosition()), 12, 0xf1d39c);
        }
        else
        {
            renderer.Ellipse(MiniPosition(relicSite.GetPosition()), 2.5f, 2.5f, Color(0xc49cf2), 8);
        }
        for (const auto& npc : residents)
        {
            int marker = npc.health > 0 ? QuestMarker(npc) : 0;
            if (marker != 0)
            {
                icon(marker == 1 ? "quest" : "turnin", MiniPosition(npc.GetPosition()), 12, 0x6edeec);
            }
        }

        if (player.IsVisible())
        {
            Vec2 p = MiniPosition(player.GetPosition());
            Vec2 f = facing;
            float length = std::hypot(f.x, f.y);
            f = length > .001f ? f * (1 / length) : Vec2{1, 0};
            Vec2 side{-f.y, f.x};
            auto corner = [&](float along, float across)
            {
                return p + f * along + side * across;
            };
            if (!renderer.ImageQuad(Art("Map/map_player_v001.png"),
                                    {0, 0},
                                    {16, 16},
                                    {corner(-7, -7), corner(7, -7), corner(7, 7), corner(-7, 7)}))
            {
                renderer.Ellipse(p, 3, 3, Color(0xffffff), 8);
            }
        }

        // Legend under the map.
        float lx = 1056, ly = 606;
        auto legend = [&](const char* name, unsigned dot, const wchar_t* text)
        {
            if (name)
            {
                icon(name, {lx + 6, ly + 7}, 11, dot);
            }
            else
            {
                renderer.Ellipse({lx + 6, ly + 7}, 2.5f, 2.5f, Color(dot), 8);
            }
            renderer.Text(lx + 14, ly + 1, text, 10, Color(0xc4d6cc));
            lx += 14 + renderer.MeasureText(text, 10).x + 10;
        };
        legend("quest", 0xf1d39c, L"할 일");
        legend("turnin", 0x6edeec, L"보고");
        legend(nullptr, 0xf5d884, L"전리품");
        legend(nullptr, 0xee7f7e, L"적");
    }
} // namespace tutorial
