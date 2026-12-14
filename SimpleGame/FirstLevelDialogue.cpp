#include "FirstLevel.h"
#include "VillageEconomy.h"
#include <algorithm>
#include <cmath>

namespace tutorial
{
    namespace
    {
        struct DialogueRect
        {
            float x, y, w, h;

            bool Contains(Vec2 p) const
            {
                return p.x >= x && p.x < x + w && p.y >= y && p.y < y + h;
            }
        };

        const std::string DialogueArt = "Resources/UI/Dialogue_v001/";
        const std::string InventoryArt = "Resources/UI/Inventory_v001/Frames/";

        // Screen layout (1280 x 720). The click-blocking areas in FirstLevelUI.cpp use the same boxes.
        constexpr DialogueRect DialogueBox{150, 344, 980, 206};
        constexpr DialogueRect JournalBox{140, 96, 1000, 474};

        DialogueRect ChoiceRect(int index)
        {
            return {172.f + index * 236.f, 480, 222, 44};
        }

        std::string Art(const std::string& path)
        {
            return DialogueArt + path;
        }

        const wchar_t* JobTitle(Profession job)
        {
            static const wchar_t* names[] =
                {L"촌장", L"조사관", L"사냥꾼·길잡이", L"치료사", L"상인", L"주민", L"목수", L"약탈자"};
            return names[static_cast<int>(job)];
        }

        const char* JobEmblem(Profession job)
        {
            static const char* names[] =
                {"mayor", "investigator", "hunter", "healer", "merchant", "child", "artisan", "raider"};
            return names[static_cast<int>(job)];
        }

        std::wstring Minutes(float seconds)
        {
            int minutes = (std::max)(0, int(std::ceil(seconds / 60)));
            return minutes <= 1 ? L"1분 이내" : std::to_wstring(minutes) + L"분";
        }

        const char* StateIcon(int state)
        {
            static const char* icons[] = {"active", "turnin", "done", "failed"};
            return icons[state];
        }
    } // namespace

    const std::string& FirstLevel::EventStage(const char* id) const
    {
        static const std::string inactive = "inactive";
        auto found = world.events.find(id);
        return found != world.events.end() ? found->second : inactive;
    }

    std::vector<FirstLevel::QuestLine> FirstLevel::QuestLines() const
    {
        std::vector<QuestLine> lines;
        auto remembered = [&](const char* key)
        {
            return world.memories.count(key) > 0;
        };

        const auto& herb = EventStage("EVENT_HERB_PATH");
        if (herb == "active")
        {
            std::wstring left = L" · 남은 시간 " + Minutes(world.herbDeadline - world.elapsed);
            if (world.herbs > 0)
            {
                lines.push_back(
                    {L"약초 길", L"예나에게 약초를 전달하기 (대화 3)" + left, QuestState::TurnIn});
            }
            else if (!world.promised)
            {
                lines.push_back({L"약초 길",
                                 L"예나나 사하에게 약초 길 이야기를 듣기 (대화 1)" + left,
                                 QuestState::Active});
            }
            else
            {
                lines.push_back(
                    {L"약초 길", L"숲길의 오래된 표식에서 E로 약초 채집하기" + left, QuestState::Active});
            }
        }
        else if (herb == "player_resolved")
        {
            lines.push_back({L"약초 길", L"약초 길 문제를 도왔습니다", QuestState::Done});
        }
        else if (herb == "npc_resolved")
        {
            lines.push_back(
                {L"약초 길",
                 world.promised && !remembered("herbs_delivered") ? L"약속한 기한이 지났습니다"
                                                                  : L"주민들이 스스로 정리했습니다",
                 world.promised && !remembered("herbs_delivered") ? QuestState::Failed : QuestState::Done});
        }

        const auto& festival = world.festivalStatus;
        if (festival == "preparing" || festival == "postponed")
        {
            lines.push_back({L"등불 축제",
                             L"축제까지 " + Minutes(world.festivalDeadline - world.elapsed) +
                                 L" · 미라에게 보급을 보탤 수 있음 (대화 3, 10금화)",
                             QuestState::Active});
        }
        else if (festival == "cancelled")
        {
            lines.push_back({L"등불 축제",
                             L"축제가 취소됐습니다 · 미라에게 금화 10개로 재예약 (대화 3)",
                             QuestState::TurnIn});
        }
        else if (festival.rfind("held", 0) == 0)
        {
            lines.push_back({L"등불 축제", L"등불 축제가 열렸습니다", QuestState::Done});
        }

        bool residue = remembered("evidence_residue"), marker = remembered("evidence_old_marker");
        bool toldLeon = remembered("evidence_shared_with_leon"),
             toldSaha = remembered("evidence_shared_with_saha");
        if (!residue)
        {
            lines.push_back({L"잔해 관측", L"세라프 잔해 관측 지점을 E로 살펴보기", QuestState::Active});
        }
        else if (!toldLeon)
        {
            lines.push_back({L"잔해 관측", L"레온에게 잔해 관측을 전달하기 (대화 2)", QuestState::TurnIn});
        }
        else if (marker && !toldSaha)
        {
            lines.push_back({L"잔해 관측", L"사하에게 표식 관측을 전달하기 (대화 2)", QuestState::TurnIn});
        }
        else if (marker && world.pathAccess != "community_rules")
        {
            lines.push_back({L"잔해 관측", L"사하에게 공동 표식을 제안하기 (대화 3)", QuestState::TurnIn});
        }
        else
        {
            lines.push_back({L"잔해 관측", L"관측한 것을 전달했습니다", QuestState::Done});
        }

        AppendRegionQuestLines(lines);

        // Things to do first, finished lines last.
        std::stable_sort(lines.begin(),
                         lines.end(),
                         [](const QuestLine& a, const QuestLine& b)
                         {
                             auto rank = [](QuestState s)
                             {
                                 return s == QuestState::TurnIn ? 0 : s == QuestState::Active ? 1 : 2;
                             };
                             return rank(a.state) < rank(b.state);
                         });
        return lines;
    }

    std::wstring FirstLevel::GrowthObjective() const
    {
        if (progress.level >= 5 && allocatedPoint)
        {
            return L"성장 목표 달성 · 계속 사냥할 수 있습니다";
        }
        std::wstring text = L"성장: 레벨 " + std::to_wstring((std::min)(progress.level, 5)) + L"/5";
        text += allocatedPoint ? L" · 능력치 배분 완료" : L" · 능력치 배분하기 (C)";
        return text;
    }

    int FirstLevel::QuestMarker(const Resident& npc) const
    {
        const auto& id = npc.storyId;
        const auto& herb = EventStage("EVENT_HERB_PATH");
        bool residue = world.memories.count("evidence_residue") > 0;
        bool marker = world.memories.count("evidence_old_marker") > 0;
        bool toldLeon = world.memories.count("evidence_shared_with_leon") > 0;
        bool toldSaha = world.memories.count("evidence_shared_with_saha") > 0;
        // 2: waiting for a report or delivery, 1: has something new to offer.
        if (id == "NPC_YENA" && herb == "active" && world.herbs > 0)
        {
            return 2;
        }
        if (id == "NPC_LEON" && residue && !toldLeon)
        {
            return 2;
        }
        if (id == "NPC_SAHA" && marker && (!toldSaha || (toldLeon && world.pathAccess != "community_rules")))
        {
            return 2;
        }
        if (id == "NPC_MIRA" && world.festivalStatus == "cancelled")
        {
            return 1;
        }
        if ((id == "NPC_YENA" || id == "NPC_SAHA") && herb == "active" && !world.promised && world.herbs == 0)
        {
            return 1;
        }
        return 0;
    }

    std::array<std::wstring, 4> FirstLevel::DialogueChoices(const Resident& npc,
                                                            std::array<bool, 4>& enabled) const
    {
        enabled = {true, true, true, true};
        if (npc.storyId == "NPC_MIRA")
        {
            enabled[2] = progress.coins >= 10;
            return {L"마을 사정", L"이야기", L"보급 기부·축제 재예약 (10금화)", L"닫기"};
        }
        if (npc.job == Profession::Merchant)
        {
            enabled[1] = npc.trust >= -30;
            enabled[2] = world.herbs > 0 && npc.wealth >= 5;
            return {L"이야기", L"상점 (물약·장비 사고팔기)", L"약초 판매 (5금화)", L"닫기"};
        }
        if (npc.job == Profession::Healer)
        {
            enabled[1] = health < progress.MaxHealth();
            enabled[2] = world.herbs > 0;
            return {L"약초 약속", L"치료 (의약 1)", L"약초 전달 (1묶음)", L"닫기"};
        }
        return {L"이야기 / 약초 약속", L"관측 전달", L"공동 표식 제안", L"닫기"};
    }

    int FirstLevel::DialogueChoiceAt(Vec2 position) const
    {
        if (talkingTo.empty() || screen != Screen::Play)
        {
            return -1;
        }
        for (int i = 0; i < 4; ++i)
        {
            if (ChoiceRect(i).Contains(position))
            {
                return i;
            }
        }
        return -1;
    }

    void FirstLevel::DrawWorldStatus(TutorialRenderer& renderer)
    {
        static const wchar_t* segments[] = {L"새벽", L"아침", L"낮", L"저녁", L"밤"};
        if (!renderer.NineSlice(Art("tracker_frame_v001.png"), 376, 22, 548, 88, 20))
        {
            Panel(renderer, 376, 22, 548, 88);
        }
        renderer.TextFit(394,
                         34,
                         512,
                         26,
                         L"휴전 27년 · " + std::to_wstring(world.day) + L"일째 " + segments[world.segment] +
                             L" · " + PlaceName(player.GetPosition()),
                         18,
                         Color(0xf1d39c));
        renderer.Image(Art("divider_v001.png"), 394, 60, 512, 12);
        std::wstring wanted;
        for (int i = 0; i < int(world.villages.size()); ++i)
        {
            if (PlayerWanted(i))
            {
                wanted = L"   수배 " + std::wstring(VillageDefinitions()[i].name) + L" " +
                         std::to_wstring(int(world.villages[i].wantedUntil - world.elapsed) + 1) + L"초";
            }
        }
        renderer.Text(394,
                      76,
                      L"P 주민 공격 " + std::wstring(world.pkEnabled ? L"켜짐" : L"꺼짐") + L"   약탈 " +
                          std::to_wstring(world.playerRaidIndex) + wanted,
                      14,
                      Color(world.pkEnabled ? 0xdc9682 : 0xc4d6cc));
        if (!renderer.ItemIcon("herb", 742, 72, 22, 22))
        {
            renderer.Ellipse({753, 83}, 7, 4, Color(0x70b785));
        }
        renderer.Text(768, 76, std::to_wstring(world.herbs), 14);
        renderer.Text(800, 76, L"B 세계 수첩", 14, Color(0xd8c5a3));
    }

    void FirstLevel::DrawQuestTracker(TutorialRenderer& renderer)
    {
        // Rows: title 32, quests 54 and 78, growth 102, totals 128, purse 148 (frame 22..200).
        if (!renderer.NineSlice(Art("tracker_frame_v001.png"), 938, 22, 318, 178, 20))
        {
            Panel(renderer, 938, 22, 318, 178);
        }
        renderer.Text(954, 32, L"진행 중인 일", 15, Color(0xf1d39c));
        renderer.TextFit(1100, 33, 140, 18, L"B 수첩", 13, Color(0x9a9c96), true);
        float y = 54;
        int shown = 0;
        for (const auto& line : QuestLines())
        {
            if (line.state == QuestState::Done || line.state == QuestState::Failed || shown == 2)
            {
                continue;
            }
            const char* icon = StateIcon(static_cast<int>(line.state));
            if (!renderer.Image(Art(std::string("Icons/quest_") + icon + "_v001.png"), 952, y, 20, 20))
            {
                renderer.Ellipse({962, y + 10}, 5, 5, Color(0xf1d39c));
            }
            renderer.TextFit(978,
                             y + 2,
                             264,
                             18,
                             std::wstring(line.title) + L" · " + line.objective,
                             13,
                             Color(line.state == QuestState::TurnIn ? 0xc4f0f4 : 0xece5d2));
            y += 24;
            ++shown;
        }
        renderer.Image(Art("Icons/quest_growth_v001.png"), 952, 102, 20, 20);
        renderer.TextFit(978, 104, 264, 18, GrowthObjective(), 13, Color(0xc4d6cc));
        renderer.Image(Art("divider_v001.png"), 952, 122, 290, 6);
        renderer.TextFit(954,
                         130,
                         290,
                         16,
                         L"처치 " + std::to_wstring(progress.kills) + L"   누적 경험치 " +
                             std::to_wstring(progress.totalExperience) + L"   미배분 " +
                             std::to_wstring(progress.points),
                         12,
                         Color(0x9db7ae));
        auto purse = [&](const char* icon, float x, int value, unsigned fallback, unsigned colour)
        {
            if (!renderer.ItemIcon(icon, x, 150, 24, 24))
            {
                renderer.Ellipse({x + 12, 162}, 7, 7, Color(fallback));
            }
            renderer.Text(x + 28, 154, std::to_wstring(value), 14, Color(colour));
        };
        purse("coin", 955, progress.coins, 0xe6bb54, 0xe9d19e);
        purse("potion", 1043, progress.potions, 0xd15e67, 0xece5d2);
        purse("herb", 1131, world.herbs, 0x70b785, 0xece5d2);
    }

    void FirstLevel::DrawJournal(TutorialRenderer& renderer)
    {
        const auto& box = JournalBox;
        renderer.Rect(0, 0, 1280, 720, Color(0x050a10, .45f));
        if (!renderer.NineSlice(InventoryArt + "panel_frame.png", box.x, box.y, box.w, box.h, 40))
        {
            Panel(renderer, box.x, box.y, box.w, box.h);
        }
        if (!renderer.Image(InventoryArt + "header_ribbon.png", 460, 74, 360, 56))
        {
            renderer.Rect(482, 78, 316, 40, Color(0x70462a));
        }
        renderer.Text(640, 86, L"세계 수첩", 24, Color(0xf1d39c), true);

        // Left column: quests.
        renderer.Text(176, 140, L"진행 중인 일", 18, Color(0xf1d39c));
        renderer.Image(Art("divider_v001.png"), 176, 164, 420, 12);
        float y = 182;
        for (const auto& line : QuestLines())
        {
            const char* icon = StateIcon(static_cast<int>(line.state));
            bool finished = line.state == QuestState::Done || line.state == QuestState::Failed;
            renderer.Image(Art(std::string("Icons/quest_") + icon + "_v001.png"), 178, y + 1, 24, 24);
            renderer.Text(210, y + 3, line.title, 17, Color(finished ? 0x9a9c96 : 0xece5d2));
            renderer.TextBlock(210,
                               y + 28,
                               386,
                               line.objective,
                               14,
                               Color(line.state == QuestState::TurnIn ? 0xc4f0f4
                                     : finished                       ? 0x8a8c86
                                                                      : 0xc4d6cc),
                               40);
            y += 74;
        }
        renderer.Image(Art("Icons/quest_growth_v001.png"), 178, y + 1, 24, 24);
        renderer.Text(210, y + 3, L"모험가의 성장", 17);
        renderer.TextFit(210, y + 28, 386, 20, GrowthObjective(), 14, Color(0xc4d6cc));

        // Right column: village gauges and heard news.
        renderer.Text(650, 140, L"마을 지표", 18, Color(0xf1d39c));
        renderer.Image(Art("divider_v001.png"), 650, 164, 460, 12);

        struct Gauge
        {
            const wchar_t* label;
            int value;
            unsigned colour;
            bool lowIsGood;
        };

        const Gauge gauges[] = {{L"안전", world.safety, 0x86c6a0, false},
                                {L"식량", world.food, 0xe0bc6a, false},
                                {L"의약", world.medicine, 0x8ccfe0, false},
                                {L"사기", world.morale, 0xd9a0d0, false},
                                {L"긴장", world.tension, 0xd98a6c, true},
                                {L"오염", world.corruption, 0xa78bd0, true}};
        for (int i = 0; i < 6; ++i)
        {
            float gx = 650.f + (i % 2) * 236, gy = 184.f + (i / 2) * 34;
            const auto& g = gauges[i];
            int value = std::clamp(g.value, 0, 100);
            bool warn = g.lowIsGood ? value >= 60 : value < 30;
            renderer.Text(gx, gy + 1, g.label, 14, Color(warn ? 0xdc9682 : 0xd8c5a3));
            float bx = gx + 46, bw = 140;
            if (!renderer.NineSlice(Art("gauge_frame_v001.png"), bx, gy + 2, bw, 14, 6))
            {
                renderer.Rect(bx, gy + 2, bw, 14, Color(0x0a0f14));
            }
            if (value > 0)
            {
                float fill = (bw - 6) * value / 100.f;
                if (!renderer.Image(Art("gauge_fill_v001.png"), bx + 3, gy + 5, fill, 8, Color(g.colour)))
                {
                    renderer.Rect(bx + 3, gy + 5, fill, 8, Color(g.colour));
                }
            }
            renderer.TextFit(bx + bw + 4, gy + 1, 36, 18, std::to_wstring(value), 13, Color(0xece5d2), true);
        }

        renderer.Text(650, 292, L"들은 소식", 18, Color(0xf1d39c));
        renderer.Image(Art("divider_v001.png"), 650, 316, 460, 12);
        float ny = 334;
        int shown = 0;
        for (auto it = world.news.rbegin(); it != world.news.rend() && shown < 4; ++it)
        {
            if (!world.playerKnownNews.count(it->id))
            {
                continue;
            }
            renderer.Image(Art("Icons/quest_active_v001.png"), 652, ny + 2, 14, 14);
            renderer.TextBlock(672, ny, 438, it->title, 14, Color(0xece5d2), 40);
            ny += 52;
            ++shown;
        }
        if (shown == 0)
        {
            renderer.TextBlock(652,
                               ny,
                               458,
                               L"아직 직접 듣거나 확인한 소식이 없습니다. 주민과 이야기하면 소식이 쌓입니다.",
                               14,
                               Color(0x9a9c96),
                               40);
        }
        renderer.Text(640, 540, L"B 수첩 닫기", 13, Color(0x9a9c96), true);
    }

    void FirstLevel::DrawDialogue(TutorialRenderer& renderer, const Resident& npc)
    {
        const auto& box = DialogueBox;
        if (!renderer.NineSlice(Art("dialogue_frame_v001.png"), box.x, box.y, box.w, box.h, 36))
        {
            Panel(renderer, box.x, box.y, box.w, box.h);
        }

        // Speaker: job emblem in a medallion and a name ribbon.
        if (!renderer.Image(Art("emblem_frame_v001.png"), 162, 312, 88, 88))
        {
            renderer.Ellipse({206, 356}, 44, 44, Color(0x60482c));
        }
        renderer.Image(Art(std::string("Jobs/job_") + JobEmblem(npc.job) + "_v001.png"), 178, 328, 56, 56);
        std::wstring name = npc.GetName();
        float plateWidth = (std::max)(180.f, renderer.MeasureText(name, 20).x + 150);
        if (!renderer.NineSlice(Art("name_plate_v001.png"), 254, 326, plateWidth, 44, 22))
        {
            renderer.Rect(254, 326, plateWidth, 38, Color(0x70462a));
        }
        renderer.Text(282, 335, name, 20, Color(0xfff1d0));
        renderer.TextFit(282 + renderer.MeasureText(name, 20).x + 12,
                         340,
                         plateWidth - renderer.MeasureText(name, 20).x - 48,
                         18,
                         JobTitle(npc.job),
                         13,
                         Color(0xe9cf9c));
        renderer.TextFit(860, 360, 250, 18, L"멀어지면 대화가 닫힙니다", 12, Color(0x8a8c86), true);

        renderer.TextBlock(272, 384, 838, conversation, 18, Color(0xece5d2), 56);
        renderer.TextFit(272,
                         446,
                         838,
                         20,
                         npc.activity + L"   체력 " + std::to_wstring(npc.health) + L"/" +
                             std::to_wstring(ResidentHealthLimit(npc)) + L"   무기 " +
                             ResidentWeaponName(npc.job, npc.weaponTier) + L"   금화 " +
                             std::to_wstring(npc.wealth) + L"   깨달음 " + std::to_wstring(npc.insight) +
                             L"   신뢰 " + std::to_wstring(npc.trust),
                         13,
                         Color(0x9db7ae));

        std::array<bool, 4> enabled{};
        auto labels = DialogueChoices(npc, enabled);
        for (int i = 0; i < 4; ++i)
        {
            auto r = ChoiceRect(i);
            bool hover = pointerValid && r.Contains(pointer);
            bool pressed = pressedChoice == i;
            const char* state = pressed ? "pressed" : !enabled[i] ? "disabled" : hover ? "hover" : "normal";
            if (!renderer
                     .NineSlice(Art(std::string("choice_") + state + "_v001.png"), r.x, r.y, r.w, r.h, 16))
            {
                renderer.Rect(r.x, r.y, r.w, r.h, Color(hover ? 0xd6b475 : 0x74634c));
                renderer.Rect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, Color(0x202e39));
            }
            renderer.Image(Art("key_badge_v001.png"), r.x + 8, r.y + 8, 28, 28);
            renderer.Text(r.x + 22, r.y + 13, std::to_wstring(i + 1), 16, Color(0xf1d39c), true);
            unsigned colour = !enabled[i] ? 0x7c7e7a : hover ? 0xffecbe : 0xece5d2;
            renderer.TextFit(r.x + 46, r.y + 13, r.w - 62, 20, labels[i], 15, Color(colour));
        }
    }

    void FirstLevel::DrawQuestMarker(TutorialRenderer& renderer, const Resident& npc, float height)
    {
        int marker = QuestMarker(npc);
        if (marker == 0 || talkingTo == npc.storyId || !npc.IsVisible())
        {
            return;
        }
        Vec2 p = Project(npc.GetPosition(), height + 22);
        float bob = std::sin(time * 2.6f + float(npc.GetId() % 7)) * 3;
        if (!renderer.Image(Art(marker == 1 ? "marker_new_v001.png" : "marker_turnin_v001.png"),
                            p.x - 13,
                            p.y - 38 + bob,
                            26,
                            38))
        {
            renderer.Text(p.x,
                          p.y - 30 + bob,
                          marker == 1 ? L"!" : L"?",
                          26,
                          Color(marker == 1 ? 0xffcc60 : 0x6edeec),
                          true);
        }
    }
} // namespace tutorial
