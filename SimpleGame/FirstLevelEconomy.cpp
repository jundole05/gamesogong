#include "stdafx.h"
#include "FirstLevel.h"
#include "GameAudio.h"
#include "PerformanceProfiler.h"
#include "VillageEconomy.h"
#include <algorithm>
#include <cmath>

namespace tutorial
{
    namespace
    {
        constexpr float TreasuryTouch = 2.6f;
        constexpr float TreasuryLeave = 3.8f;

        // Treasury panel layout shared by drawing and clicks.
        constexpr float PanelX = 270, PanelY = 34, PanelW = 740, PanelH = 586;
        constexpr float RobX = 520, RobY = PanelY + PanelH - 80, RobW = 240, RobH = 34;

        bool OnRobButton(Vec2 p)
        {
            return p.x >= RobX && p.x < RobX + RobW && p.y >= RobY && p.y < RobY + RobH;
        }

        float Squared(Vec2 a, Vec2 b)
        {
            Vec2 d = a - b;
            return d.x * d.x + d.y * d.y;
        }
    } // namespace

    void FirstLevel::CreateTreasuries()
    {
        treasuries.clear();
        treasuryOpen = -1;
        for (const auto& site : worldSet.TreasurySites())
        {
            if (site.placed)
            {
                treasuries.push_back({Actor(ActorKind::Prop,
                                            site.position,
                                            std::wstring(VillageDefinitions()[site.village].name) + L" 금고"),
                                      site.village});
            }
        }
    }

    // The village's mayor, or an acting chief if the mayor is gone: the wisest adult living at home.
    const Resident* FirstLevel::VillageChief(int village) const
    {
        const Resident* acting = nullptr;
        for (const auto& npc : residents)
        {
            if (npc.homeVillage != village || npc.health <= 0 || !npc.IsActive())
            {
                continue;
            }
            if (npc.job == Profession::Mayor)
            {
                return &npc;
            }
            if (npc.staysAtHome && npc.job != Profession::Child && npc.job != Profession::Raider &&
                (!acting || npc.insight > acting->insight))
            {
                acting = &npc;
            }
        }
        return acting;
    }

    std::wstring FirstLevel::VillagePlanText(int index) const
    {
        const auto& village = world.villages[index];
        int goal = VillageTechGoal(village, index);
        if (goal < 0)
        {
            return L"모든 기술을 발전시켰습니다.";
        }
        int cost = VillageTechCost(village.techs[goal]);
        return std::wstring(L"다음 목표: ") + VillageTechs()[goal].name + L" " +
               std::to_wstring(village.techs[goal] + 1) + L"단계 (금화 " + std::to_wstring(village.treasury) +
               L" / " + std::to_wstring(cost) + L")";
    }

    void FirstLevel::UpdateVillageEconomy()
    {
        if (world.day <= world.taxDay)
        {
            return;
        }
        world.taxDay = world.day; // one settlement even after a jump in time
        ReviveRaiders();
        for (int i = 0; i < int(world.villages.size()); ++i)
        {
            auto& village = world.villages[i];
            const Resident* chief = VillageChief(i);
            const Resident* shopkeeper = VillageBuyer(i);
            int collected = 0;
            for (auto& npc : residents)
            {
                if (npc.homeVillage != i || npc.health <= 0 || !npc.IsActive())
                {
                    continue;
                }
                npc.wealth += DailyIncome(npc.job, &npc == shopkeeper, village);
                if (chief && npc.job != Profession::Raider && npc.job != Profession::Child)
                {
                    int tax = DailyTax(npc.wealth, village);
                    npc.wealth -= tax;
                    collected += tax;
                }
            }
            // After taxes: recover, forgive a little, and buy a better weapon if the smiths offer one.
            int weaponSales = 0;
            for (auto& npc : residents)
            {
                if (npc.homeVillage != i || npc.health <= 0 || !npc.IsActive() ||
                    npc.job == Profession::Child)
                {
                    continue;
                }
                npc.health = (std::min)(ResidentHealthLimit(npc), npc.health + 10);
                npc.trust = npc.trust < 0 ? (std::min)(0, npc.trust + 5) : npc.trust;
                int cost = ResidentWeaponCost(npc.weaponTier + 1);
                if (npc.weaponTier < WeaponTierLimit(village) && npc.wealth >= cost + 10)
                {
                    npc.wealth -= cost;
                    ++npc.weaponTier;
                    weaponSales += cost;
                }
            }
            if (Resident* seller = VillageBuyer(i))
            {
                seller->wealth += weaponSales;
            }
            village.treasury += collected;
            village.lastTax = collected + village.salesTax;
            village.salesTax = 0;
            ApplyDailyTechEffects(village);

            int upgraded = -1;
            int goal = VillageTechGoal(village, i);
            int cost = goal >= 0 ? VillageTechCost(village.techs[goal]) : 0;
            if (chief && goal >= 0 && village.treasury >= cost)
            {
                village.treasury -= cost;
                ++village.techs[goal];
                upgraded = goal;
                std::wstring message = std::wstring(VillageDefinitions()[i].name) + L"의 " +
                                       chief->GetName() + L"이(가) 세금으로 " + VillageTechs()[goal].name +
                                       L" 기술을 " + std::to_wstring(village.techs[goal]) +
                                       L"단계로 발전시켰습니다.";
                PublishVillageNews("VILLAGE_TECH", message, i);
                if (VillageAt(player.GetPosition()) == i)
                {
                    GameAudio().Play("quest_complete");
                    Notify(message);
                }
            }
            else if (chief)
            {
                AdjustTaxRate(village, cost);
            }
            PerformanceProfiler::Get().WorldEvent(
                "{\"event\":\"village_tax_day\",\"village\":" + std::to_string(i) + ",\"world_day\":" +
                std::to_string(world.day) + ",\"tax_rate\":" + std::to_string(village.taxRate) +
                ",\"collected\":" + std::to_string(village.lastTax) + ",\"treasury\":" +
                std::to_string(village.treasury) + ",\"upgraded_tech\":" + std::to_string(upgraded) + "}");
        }
    }

    bool FirstLevel::TreasuryInteract()
    {
        for (const auto& treasury : treasuries)
        {
            if (Squared(player.GetPosition(), treasury.actor.GetPosition()) <= TreasuryTouch * TreasuryTouch)
            {
                treasuryOpen = treasury.village;
                uiHover = -1;
                GameAudio().Play("ui_open");
                return true;
            }
        }
        return false;
    }

    void FirstLevel::CloseTreasury()
    {
        if (treasuryOpen >= 0)
        {
            treasuryOpen = -1;
            GameAudio().Play("ui_close");
        }
    }

    void FirstLevel::UpdateTreasuryPanel()
    {
        if (treasuryOpen < 0)
        {
            return;
        }
        bool nearby = false;
        for (const auto& treasury : treasuries)
        {
            nearby = nearby || (treasury.village == treasuryOpen &&
                                Squared(player.GetPosition(), treasury.actor.GetPosition()) <=
                                    TreasuryLeave * TreasuryLeave);
        }
        if (!nearby || health <= 0)
        {
            CloseTreasury();
        }
    }

    void FirstLevel::TreasuryClick(Vec2 position)
    {
        if (position.x < PanelX || position.x >= PanelX + PanelW || position.y < PanelY ||
            position.y >= PanelY + PanelH)
        {
            CloseTreasury();
        }
        else if (OnRobButton(position))
        {
            StartPlayerRaid(treasuryOpen);
        }
    }

    void FirstLevel::DrawTreasuryPanel(TutorialRenderer& renderer)
    {
        const auto& village = world.villages[treasuryOpen];
        const std::string root = "Resources/UI/Inventory_v001/";
        const float left = PanelX + 36, right = PanelX + PanelW - 36, width = right - left;
        renderer.Rect(0, 0, 1280, 720, Color(0x050a10, .5f));
        if (!renderer.NineSlice(root + "Frames/panel_frame.png", PanelX, PanelY, PanelW, PanelH, 40))
        {
            Panel(renderer, PanelX, PanelY, PanelW, PanelH);
        }
        if (!renderer.Image(root + "Frames/header_ribbon.png", 460, PanelY - 22, 360, 56))
        {
            renderer.Rect(482, PanelY - 18, 316, 40, Color(0x70462a));
        }
        renderer.Text(640, PanelY - 14, L"마을 금고", 26, Color(0xf1d39c), true);

        const Resident* chief = VillageChief(treasuryOpen);
        std::wstring chiefText =
            !chief ? std::wstring(L"촌장 공석 · 세금을 걷지 않습니다")
                   : (chief->job == Profession::Mayor ? L"촌장 " : L"촌장 대행 ") + chief->GetName();
        renderer.Text(left, PanelY + 46, VillageDefinitions()[treasuryOpen].name, 22, Color(0xece5d2));
        renderer.Text(left, PanelY + 76, chiefText, 14, Color(0xb9b7a8));
        if (!renderer.ItemIcon("coin", right - 190, PanelY + 44, 34, 34))
        {
            renderer.Ellipse({right - 173, PanelY + 61}, 14, 14, Color(0xe2b84c));
        }
        renderer.TextFit(right - 150,
                         PanelY + 46,
                         150,
                         30,
                         L"금화 " + std::to_wstring(village.treasury),
                         22,
                         Color(0xf1d39c),
                         true);
        renderer.TextFit(left + 250,
                         PanelY + 78,
                         width - 250,
                         20,
                         L"세율 " + std::to_wstring(village.taxRate) + L"% · 지난 세수 " +
                             std::to_wstring(village.lastTax) + L" · 오늘 상점 세금 " +
                             std::to_wstring(village.salesTax),
                         14,
                         Color(0xb9b7a8),
                         true);
        renderer.Line({left, PanelY + 106}, {right, PanelY + 106}, 1, Color(0x9c8556));

        int goal = VillageTechGoal(village, treasuryOpen);
        for (int i = 0; i < VillageTechCount; ++i)
        {
            const float y = PanelY + 118 + i * 66.f, height = 58;
            const bool next = i == goal;
            Color edge(next ? 0xf1d39c : 0x6d6246);
            renderer.Rect(left, y, width, height, Color(0x14212c, .92f));
            if (next)
            {
                renderer.Rect(left, y, width, height, Color(0xf1d39c, .08f));
            }
            renderer.Rect(left, y, width, 1, edge);
            renderer.Rect(left, y + height - 1, width, 1, edge);
            renderer.Rect(left, y, 1, height, edge);
            renderer.Rect(right - 1, y, 1, height, edge);
            int level = village.techs[i];
            renderer.Text(left + 18, y + 8, VillageTechs()[i].name, 19, Color(level ? 0xf1d39c : 0xb9b7a8));
            renderer.Text(left + 18, y + 34, VillageTechs()[i].effect, 13, Color(0x9a9c96));
            for (int pip = 0; pip < VillageTechMaxLevel; ++pip)
            {
                float x = right - 190 + pip * 26.f;
                renderer.Rect(x, y + 20, 20, 18, Color(0x6d6246));
                renderer.Rect(x + 2, y + 22, 16, 14, Color(pip < level ? 0xe2b84c : 0x0a121a));
            }
            std::wstring state =
                level >= VillageTechMaxLevel ? std::wstring(L"완성") : std::to_wstring(level) + L"단계";
            renderer.TextFit(right - 104, y + 20, 88, 20, state, 15, Color(0xece5d2), true);
        }

        const float barY = PanelY + 118 + VillageTechCount * 66.f + 6;
        renderer.Text(left, barY, VillagePlanText(treasuryOpen), 15, Color(0xece5d2));
        if (goal >= 0)
        {
            float filled = (std::min)(1.f, float(village.treasury) / VillageTechCost(village.techs[goal]));
            renderer.Rect(left, barY + 26, width, 12, Color(0x6d6246));
            renderer.Rect(left + 1, barY + 27, width - 2, 10, Color(0x0a121a));
            renderer.Rect(left + 1, barY + 27, (width - 2) * filled, 10, Color(0xe2b84c));
        }
        renderer.Text(640,
                      PanelY + PanelH - 104,
                      L"세금은 날마다 주민과 상점에서 걷고, 촌장이 하루에 한 번 기술에 씁니다.",
                      13,
                      Color(0x9a9c96),
                      true);
        const bool canRob = world.pkEnabled && village.treasury > 0 && village.playerRaidDay != world.day;
        const bool hover = canRob && pointerValid && OnRobButton(pointer);
        renderer.Rect(RobX, RobY, RobW, RobH, Color(canRob ? 0xb0553c : 0x4a4a46));
        renderer.Rect(RobX + 1,
                      RobY + 1,
                      RobW - 2,
                      RobH - 2,
                      Color(hover    ? 0x5a281e
                            : canRob ? 0x3a1c18
                                     : 0x141a20));
        renderer.Text(640, RobY + 7, L"R 금고 털기", 16, Color(canRob ? 0xf6c3a8 : 0x7c807a), true);
        renderer.Text(640,
                      PanelY + PanelH - 38,
                      world.pkEnabled ? L"훔치면 마을의 신뢰를 잃고 수배됩니다 · E / Esc 닫기"
                                      : L"금고를 털려면 먼저 P로 주민 공격을 켜야 합니다 · E / Esc 닫기",
                      13,
                      Color(0x9a9c96),
                      true);
    }
} // namespace tutorial
