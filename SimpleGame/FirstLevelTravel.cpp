#include "stdafx.h"
#include "FirstLevel.h"
#include "GameAudio.h"
#include "PerformanceProfiler.h"
#include <algorithm>
#include <cmath>

namespace tutorial
{
    namespace
    {
        constexpr int RegionQuestKillTarget = 6;
        constexpr float TouchDistance = 2.3f;

        struct RegionQuestText
        {
            const wchar_t* title;
            const wchar_t* offer;
            const wchar_t* found;
        };

        // Index = outer region (RegionDefinitions order).
        const RegionQuestText RegionQuests[] = {
            {L"성채 망루 정찰",
             L"옛 성채 폐허의 망루를 살피고, 근처에 들끓는 그림자 짐승을 몰아내 주세요.",
             L"망루 아래에서 꺼진 지 얼마 안 된 봉화 흔적을 찾았습니다."},
            {L"추락지 수정 조사",
             L"세라프 추락지의 잔해를 조사하고, 수정 곁을 맴도는 짐승들을 쫓아 주세요.",
             L"잔해 곁 수정이 희미하게 맥동합니다. 작은 조각을 떼어 냈습니다."},
            {L"옛 나루 확인",
             L"안개 늪지의 옛 나루가 아직 쓰이는지 확인하고, 늪의 짐승들을 줄여 주세요.",
             L"나루 기둥의 밧줄이 최근에 다시 묶였습니다. 누군가 이곳을 드나듭니다."},
            {L"잿불 동굴 정찰",
             L"잿불 고원의 동굴 입구를 살피고, 고원을 떠도는 짐승들을 물리쳐 주세요.",
             L"동굴 입구의 잿불이 아직 뜨겁습니다. 안쪽에서 바람이 불어 나옵니다."},
        };

        std::string QuestKey(int region)
        {
            return "REGION_QUEST_" + std::to_string(region);
        }

        float Squared(Vec2 a, Vec2 b)
        {
            Vec2 d = a - b;
            return d.x * d.x + d.y * d.y;
        }
    } // namespace

    void FirstLevel::CreateTravelSites()
    {
        waystones.clear();
        questBoards.clear();
        travelOpen = false;
        for (const auto& site : worldSet.WaystoneSites())
        {
            if (!site.placed)
            {
                continue;
            }
            std::wstring name = site.village >= 0 ? VillageDefinitions()[site.village].name
                                                  : RegionDefinitions()[site.region].name;
            waystones.push_back(
                {Actor(ActorKind::Prop, site.position, name + L" 표지석"), name, site.village, site.region});
        }
        for (const auto& site : worldSet.QuestBoardSites())
        {
            if (site.placed)
            {
                questBoards.push_back(
                    {Actor(ActorKind::Prop, site.position, L"지역 의뢰 게시판"), site.region});
            }
        }
    }

    bool FirstLevel::WaystoneActive(size_t index) const
    {
        const auto& stone = waystones[index];
        std::string key = stone.village >= 0 ? "waystone_village_" + std::to_string(stone.village)
                                             : "waystone_region_" + std::to_string(stone.region);
        return world.memories.count(key) > 0;
    }

    std::vector<size_t> FirstLevel::TravelDestinations() const
    {
        std::vector<size_t> result;
        for (size_t i = 0; i < waystones.size() && result.size() < 9; ++i)
        {
            if (WaystoneActive(i))
            {
                result.push_back(i);
            }
        }
        return result;
    }

    void FirstLevel::UpdateWaystones()
    {
        Vec2 hero = player.GetPosition();
        for (size_t i = 0; i < waystones.size(); ++i)
        {
            const auto& stone = waystones[i];
            if (Squared(hero, stone.actor.GetPosition()) > 3.2f * 3.2f || WaystoneActive(i))
            {
                continue;
            }
            world.memories.insert(stone.village >= 0 ? "waystone_village_" + std::to_string(stone.village)
                                                     : "waystone_region_" + std::to_string(stone.region));
            GameAudio().Play("pickup_item");
            Notify(L"빠른 이동 표지석 활성화: " + stone.name +
                   L". 표지석에서 E를 누르면 이동할 수 있습니다.");
            PerformanceProfiler::Get().WorldEvent(
                "{\"event\":\"waystone_activated\",\"index\":" + std::to_string(i) + "}");
        }
        if (travelOpen)
        {
            bool nearby = false;
            for (const auto& stone : waystones)
            {
                nearby = nearby || Squared(hero, stone.actor.GetPosition()) <= 3.5f * 3.5f;
            }
            travelOpen = nearby;
        }
    }

    bool FirstLevel::TravelInteract()
    {
        Vec2 hero = player.GetPosition();
        for (size_t i = 0; i < waystones.size(); ++i)
        {
            if (Squared(hero, waystones[i].actor.GetPosition()) > TouchDistance * TouchDistance)
            {
                continue;
            }
            if (TravelDestinations().size() < 2)
            {
                Notify(L"다른 표지석을 하나 더 활성화하면 이곳에서 빠르게 이동할 수 있습니다.");
            }
            else
            {
                travelOpen = true;
                uiHover = -1;
                GameAudio().Play("ui_open");
            }
            return true;
        }
        return false;
    }

    void FirstLevel::TravelKey(unsigned char key)
    {
        if (key == 27 || key == 'e')
        {
            travelOpen = false;
            GameAudio().Play("ui_close");
            return;
        }
        auto destinations = TravelDestinations();
        if (key >= '1' && key <= '9' && size_t(key - '1') < destinations.size())
        {
            TravelTo(destinations[key - '1']);
        }
    }

    namespace
    {
        // Shared layout of the fast-travel panel (DrawTravelMenu and TravelRowAt).
        struct TravelLayout
        {
            float x, y, w, h;

            explicit TravelLayout(size_t rows) : x(440), y(0), w(400), h(96 + rows * 34.f)
            {
                y = 360 - h / 2;
            }

            float Row(size_t n) const
            {
                return y + 60 + n * 34.f;
            }
        };
    } // namespace

    int FirstLevel::TravelRowAt(Vec2 position) const
    {
        auto destinations = TravelDestinations();
        TravelLayout layout(destinations.size());
        if (position.x < layout.x || position.x >= layout.x + layout.w || position.y < layout.y ||
            position.y >= layout.y + layout.h)
        {
            return -2;
        }
        for (size_t n = 0; n < destinations.size(); ++n)
        {
            float row = layout.Row(n);
            if (position.x >= layout.x + 20 && position.x < layout.x + layout.w - 20 &&
                position.y >= row - 7 && position.y < row + 27)
            {
                return int(n);
            }
        }
        return -1;
    }

    void FirstLevel::TravelTo(size_t index)
    {
        Vec2 stone = waystones[index].actor.GetPosition();
        Vec2 destination;
        float nearest = 1e12f;
        for (int y = int(stone.y) - 4; y <= int(stone.y) + 4; ++y)
        {
            for (int x = int(stone.x) - 4; x <= int(stone.x) + 4; ++x)
            {
                Vec2 candidate(x + .5f, y + .5f);
                float distance = Squared(candidate, stone);
                if (distance < 2.2f * 2.2f || distance >= nearest || !map.CanStand(candidate))
                {
                    continue;
                }
                destination = candidate;
                nearest = distance;
            }
        }
        travelOpen = false;
        if (nearest == 1e12f)
        {
            Notify(L"표지석 주변에 설 자리가 없어 이동하지 못했습니다.");
            return;
        }
        ArriveAt(destination);
        GameAudio().Play("level_up");
        Notify(L"빠른 이동: " + waystones[index].name);
        PerformanceProfiler::Get().WorldEvent(
            "{\"event\":\"fast_travel\",\"index\":" + std::to_string(index) + "}");
    }

    void FirstLevel::DrawTravelMenu(TutorialRenderer& renderer)
    {
        auto destinations = TravelDestinations();
        TravelLayout layout(destinations.size());
        float x = layout.x, y = layout.y, w = layout.w, h = layout.h;
        renderer.Rect(0, 0, 1280, 720, Color(0x050a10, .45f));
        if (!renderer.NineSlice("Resources/UI/Inventory_v001/Frames/panel_frame.png", x, y, w, h, 32))
        {
            Panel(renderer, x, y, w, h);
        }
        renderer.Text(640, y + 20, L"빠른 이동", 22, Color(0xf1d39c), true);
        Vec2 hero = player.GetPosition();
        for (size_t n = 0; n < destinations.size(); ++n)
        {
            const auto& stone = waystones[destinations[n]];
            bool here = Squared(hero, stone.actor.GetPosition()) <= 3.5f * 3.5f;
            float row = layout.Row(n);
            if (uiHover == 600 + int(n))
            {
                renderer.Rect(x + 20, row - 7, w - 40, 34, Color(0xf1d39c, here ? .06f : .14f));
            }
            renderer.Text(x + 34, row, std::to_wstring(n + 1), 17, Color(0xf1d39c));
            renderer.Text(x + 64,
                          row,
                          stone.name + (here ? L" (현재 위치)" : L""),
                          17,
                          Color(here ? 0x8a9290 : (stone.region >= 0 ? 0xc4f0f4 : 0xece5d2)));
        }
        renderer.Text(640, y + h - 30, L"숫자 키나 클릭으로 이동 · E / Esc 닫기", 13, Color(0x9a9c96), true);
    }

    std::string FirstLevel::RegionQuestStage(int region) const
    {
        auto found = world.events.find(QuestKey(region));
        return found != world.events.end() ? found->second : "inactive";
    }

    int FirstLevel::RegionQuestKills(int region) const
    {
        auto found = world.events.find(QuestKey(region) + "_KILLS");
        return found != world.events.end() ? std::atoi(found->second.c_str()) : 0;
    }

    bool FirstLevel::RegionQuestReady(int region) const
    {
        return RegionQuestStage(region) == "active" &&
               world.memories.count("region_quest_" + std::to_string(region) + "_found") > 0 &&
               RegionQuestKills(region) >= RegionQuestKillTarget;
    }

    bool FirstLevel::RegionQuestInteract()
    {
        Vec2 hero = player.GetPosition();
        for (const auto& board : questBoards)
        {
            if (Squared(hero, board.actor.GetPosition()) > TouchDistance * TouchDistance)
            {
                continue;
            }
            int region = board.region;
            const auto& text = RegionQuests[region];
            const auto& stage = RegionQuestStage(region);
            if (stage == "inactive")
            {
                world.events[QuestKey(region)] = "active";
                world.events[QuestKey(region) + "_KILLS"] = "0";
                GameAudio().Play("ui_open");
                Notify(L"의뢰 수락 · " + std::wstring(text.title) + L": " + text.offer);
                autoSavePending = true;
            }
            else if (RegionQuestReady(region))
            {
                world.events[QuestKey(region)] = "done";
                bool remote = region == 1 || region == 3;
                int coins = remote ? 90 : 60;
                progress.coins += coins;
                progress.potions += 2;
                bool levelUp = progress.GainExperience(remote ? 180 : 140);
                Vec2 drop = board.actor.GetPosition() + (hero - board.actor.GetPosition()) * .5f;
                loot.push_back({drop, region % 2 ? ItemKind::Armor : ItemKind::Weapon, remote ? 4 : 3, 600});
                GameAudio().Play(levelUp ? "level_up" : "pickup_coin");
                if (levelUp)
                {
                    health = progress.MaxHealth();
                }
                Notify(L"의뢰 완료 · " + std::wstring(text.title) + L": 금화 " + std::to_wstring(coins) +
                       L", 물약 2개, 장비 보상(바닥)을 받았습니다.");
                autoSavePending = true;
                PerformanceProfiler::Get().WorldEvent(
                    "{\"event\":\"region_quest_done\",\"region\":" + std::to_string(region) + "}");
            }
            else if (stage == "active")
            {
                bool found = world.memories.count("region_quest_" + std::to_string(region) + "_found") > 0;
                Notify(std::wstring(text.title) + L" 진행 중 · " + RegionDefinitions()[region].name +
                       (found ? L" 표지물 조사 완료" : L" 표지물 조사 전") + L" · 처치 " +
                       std::to_wstring((std::min)(RegionQuestKills(region), RegionQuestKillTarget)) + L"/" +
                       std::to_wstring(RegionQuestKillTarget));
            }
            else
            {
                Notify(L"게시판: " + std::wstring(text.title) + L" 의뢰는 이미 마쳤습니다. 고맙습니다!");
            }
            return true;
        }
        // Investigating a landmark for an accepted quest.
        for (int region = 0; region < int(LandmarkSites().size()) && region < 4; ++region)
        {
            std::string found = "region_quest_" + std::to_string(region) + "_found";
            if (RegionQuestStage(region) != "active" || world.memories.count(found) ||
                Squared(hero, LandmarkSites()[region].position) > 9.f * 9.f)
            {
                continue;
            }
            world.memories.insert(found);
            GameAudio().Play("pickup_item");
            Notify(std::wstring(RegionQuests[region].title) + L" · " + RegionQuests[region].found);
            autoSavePending = true;
            return true;
        }
        return false;
    }

    const wchar_t* FirstLevel::RegionQuestTitle(int region)
    {
        return region >= 0 && region < int(std::size(RegionQuests)) ? RegionQuests[region].title : L"";
    }

    int FirstLevel::RegionQuestTarget()
    {
        return RegionQuestKillTarget;
    }

    void FirstLevel::AppendRegionQuestLines(std::vector<QuestLine>& lines) const
    {
        for (int region = 0; region < 4 && region < int(RegionDefinitions().size()); ++region)
        {
            const auto& stage = RegionQuestStage(region);
            const wchar_t* title = RegionQuests[region].title;
            if (stage == "done")
            {
                lines.push_back({title, L"의뢰를 마쳤습니다", QuestState::Done});
                continue;
            }
            if (stage != "active")
            {
                continue;
            }
            std::wstring village = VillageDefinitions()[RegionDefinitions()[region].fromVillage].name;
            if (RegionQuestReady(region))
            {
                lines.push_back({title, village + L" 게시판에 보고하기 (E)", QuestState::TurnIn});
                continue;
            }
            bool found = world.memories.count("region_quest_" + std::to_string(region) + "_found") > 0;
            std::wstring kills =
                L"처치 " + std::to_wstring((std::min)(RegionQuestKills(region), RegionQuestKillTarget)) +
                L"/" + std::to_wstring(RegionQuestKillTarget);
            lines.push_back(
                {title,
                 found ? std::wstring(RegionDefinitions()[region].name) + L"의 짐승 " + kills
                       : std::wstring(RegionDefinitions()[region].name) + L" 표지물을 E로 조사 · " + kills,
                 QuestState::Active});
        }
    }

    void FirstLevel::RegionQuestKill(Vec2 position)
    {
        int region = OuterRegionAt(position);
        if (region < 0 || region >= 4 || RegionQuestStage(region) != "active")
        {
            return;
        }
        int kills = RegionQuestKills(region);
        if (kills >= RegionQuestKillTarget)
        {
            return;
        }
        world.events[QuestKey(region) + "_KILLS"] = std::to_string(++kills);
        if (kills == RegionQuestKillTarget)
        {
            Notify(std::wstring(RegionQuests[region].title) + L" · 짐승을 충분히 몰아냈습니다.");
        }
    }
} // namespace tutorial
