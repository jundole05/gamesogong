#include "stdafx.h"
#include "FirstLevel.h"
#include "GameAudio.h"
#include "PerformanceProfiler.h"
#include "VillageEconomy.h"
#include <algorithm>
#include <cmath>

// Treasury raids: bands of raiders march on a village treasury, villagers defend it, and the player can
// rob one too. What a raid needs to survive a save lives in world and in each resident.
namespace tutorial
{
    namespace
    {
        constexpr size_t RaidBand = 3;
        constexpr float RaidReach = 2.9f;       // a raider works on the treasury from this close
        constexpr float RaidBreakSeconds = 6;   // a raider needs this long at the treasury
        constexpr float RaidMarchSeconds = 300; // a raider who cannot arrive gives up
        constexpr float RaidFleeSeconds = 60;   // afterwards the stolen coins are theirs
        constexpr float RaidAlarmDistance = 22; // villagers notice raiders this close to the treasury
        constexpr float DefenderReach = 6;      // thrown stones; hunters use their bow range
        constexpr float PlayerLootReach = 2.9f;
        constexpr float PlayerLootSeconds = 5;
        constexpr float WantedSeconds = 120;

        float Distance(Vec2 a, Vec2 b)
        {
            Vec2 d = a - b;
            return std::sqrt(d.x * d.x + d.y * d.y);
        }

        int Clamp(int value)
        {
            return (std::max)(0, (std::min)(100, value));
        }
    } // namespace

    const FirstLevel::Treasury* FirstLevel::TreasuryOf(int village) const
    {
        for (const auto& treasury : treasuries)
        {
            if (treasury.village == village)
            {
                return &treasury;
            }
        }
        return nullptr;
    }

    // The closest place to stand beside a treasury (its own tiles are blocked).
    Vec2 FirstLevel::TreasurySpot(const Treasury& treasury) const
    {
        Vec2 centre = treasury.actor.GetPosition(), spot = centre;
        float nearest = 1e9f;
        for (int y = int(centre.y) - 3; y <= int(centre.y) + 3; ++y)
        {
            for (int x = int(centre.x) - 3; x <= int(centre.x) + 3; ++x)
            {
                Vec2 candidate(x + .5f, y + .5f);
                float distance = Distance(candidate, centre);
                if (distance < nearest && map.CanStand(candidate))
                {
                    nearest = distance;
                    spot = candidate;
                }
            }
        }
        return spot;
    }

    int FirstLevel::ResidentHealthLimit(const Resident& npc) const
    {
        return ResidentMaxHealth(npc.job, npc.weaponTier, world.villages[npc.homeVillage]);
    }

    int FirstLevel::DefenderDamage(const Resident& npc) const
    {
        return VillagerDamage(npc.job, npc.weaponTier, world.villages[npc.homeVillage]);
    }

    bool FirstLevel::PlayerWanted(int village) const
    {
        return village >= 0 && world.villages[village].wantedUntil > world.elapsed;
    }

    bool FirstLevel::StartTreasuryRaid(int village, bool nearby)
    {
        const Treasury* treasury = TreasuryOf(village);
        if (!treasury || world.raidVillage >= 0)
        {
            return false;
        }
        Vec2 centre = treasury->actor.GetPosition();
        std::vector<Resident*> band;
        for (auto& npc : residents)
        {
            if (npc.job == Profession::Raider && npc.health >= 60 && npc.IsActive() && npc.raidPhase == 0)
            {
                band.push_back(&npc);
            }
        }
        std::sort(band.begin(),
                  band.end(),
                  [&](const Resident* a, const Resident* b)
                  {
                      return Distance(a->GetPosition(), centre) < Distance(b->GetPosition(), centre);
                  });
        if (band.size() > RaidBand)
        {
            band.resize(RaidBand);
        }
        if (band.empty())
        {
            return false;
        }
        for (Resident* npc : band)
        {
            npc->raidPhase = 1;
            npc->raidVillage = village;
            npc->raidTimer = 0;
            npc->stolenTax = 0;
            npc->thinkTimer = 0;
            npc->route.clear();
            npc->routeIndex = 0;
            for (int attempt = 0; nearby && attempt < 200; ++attempt) // development key: skip the long walk
            {
                float angle = float(random() % 628) * .01f;
                Vec2 spot = centre + Vec2(std::cos(angle), std::sin(angle)) * (16.f + float(random() % 6));
                if (map.CanStand(spot) && !map.FindPath(spot, TreasurySpot(*treasury)).empty())
                {
                    npc->SetPosition(spot);
                    break;
                }
            }
        }
        world.raidVillage = village;
        world.raidStolen = 0;
        std::wstring message =
            std::wstring(VillageDefinitions()[village].name) + L"의 금고를 노리는 약탈자 무리가 움직입니다!";
        RecordWorld("TREASURY_RAID_START", message, village);
        Notify(message + L" 지도에 붉게 표시됩니다.");
        PerformanceProfiler::Get().WorldEvent(
            "{\"event\":\"treasury_raid_start\",\"village\":" + std::to_string(village) +
            ",\"raiders\":" + std::to_string(band.size()) +
            ",\"treasury\":" + std::to_string(world.villages[village].treasury) + "}");
        return true;
    }

    // Ends one raider's part in the raid. Coins they still carried go back to the treasury, less a reward
    // for the player who stopped them.
    void FirstLevel::SettleRaiderDeath(Resident& npc, bool byPlayer)
    {
        if (npc.raidPhase == 0)
        {
            return;
        }
        auto& village = world.villages[npc.raidVillage];
        int returned = byPlayer ? npc.stolenTax * 7 / 10 : npc.stolenTax;
        village.treasury += returned;
        village.raidLost = (std::max)(0, village.raidLost - returned);
        world.raidStolen = (std::max)(0, world.raidStolen - returned);
        if (byPlayer)
        {
            int reward = npc.stolenTax - returned + 15;
            npc.wealth += reward; // dropped on the ground with the raider's own purse
            village.safety = Clamp(village.safety + 5);
            for (auto& resident : residents)
            {
                if (resident.homeVillage == npc.raidVillage && resident.health > 0 &&
                    resident.job != Profession::Raider)
                {
                    resident.trust = (std::min)(100, resident.trust + 6);
                }
            }
            SyncStoryVillage(false);
            Notify(L"금고 약탈자를 막았습니다! " +
                   (returned > 0 ? L"세금 " + std::to_wstring(returned) + L"금화가 금고로 돌아갔습니다. "
                                 : std::wstring()) +
                   L"사례금 " + std::to_wstring(reward) + L"금화를 주우세요.");
        }
        npc.stolenTax = 0;
        npc.raidPhase = 0;
        npc.raidVillage = -1;
    }

    void FirstLevel::UpdateTreasuryRaids()
    {
        raidAlarm = false;
        if (treasuries.empty())
        {
            return; // the world set is still loading: keep a restored raid as it is
        }
        if (world.raidVillage < 0)
        {
            if (world.elapsed > world.nextRaid + 600) // an older save, or a long jump in time
            {
                world.nextRaid = world.elapsed + 90;
            }
            if (world.elapsed < world.nextRaid)
            {
                return;
            }
            world.nextRaid = world.elapsed + 300 + float(random() % 120);
            int target = -1, best = 60;
            for (int i = 0; i < int(world.villages.size()); ++i)
            {
                int appeal = RaidAppeal(world.villages[i]);
                if (TreasuryOf(i) && appeal > best)
                {
                    target = i;
                    best = appeal;
                }
            }
            if (target >= 0)
            {
                StartTreasuryRaid(target, false);
            }
            return;
        }

        const int index = world.raidVillage;
        const Treasury* treasury = TreasuryOf(index);
        bool active = false;
        for (auto& npc : residents)
        {
            if (npc.raidPhase == 0)
            {
                continue;
            }
            if (npc.health <= 0 || !treasury)
            {
                SettleRaiderDeath(npc, false);
                continue;
            }
            active = true;
            raidAlarm =
                raidAlarm || Distance(npc.GetPosition(), treasury->actor.GetPosition()) < RaidAlarmDistance;
        }
        if (active)
        {
            return;
        }
        auto& village = world.villages[index];
        std::wstring name = VillageDefinitions()[index].name;
        world.raidVillage = -1;
        world.nextRaid = (std::max)(world.nextRaid, world.elapsed + 240);
        bool lost = world.raidStolen > 0;
        village.safety = Clamp(village.safety + (lost ? -6 : 2));
        village.morale = Clamp(village.morale + (lost ? -4 : 3));
        village.tension = Clamp(village.tension + (lost ? 4 : 0));
        SyncStoryVillage(false);
        RecordWorld(lost ? "TREASURY_RAID_LOST" : "TREASURY_RAID_STOPPED",
                    lost ? name + L"의 금고에서 세금 " + std::to_wstring(world.raidStolen) +
                               L"금화가 약탈당했습니다."
                         : name + L"이(가) 금고 약탈을 막아 냈습니다.",
                    index);
        PerformanceProfiler::Get().WorldEvent(
            "{\"event\":\"treasury_raid_end\",\"village\":" + std::to_string(index) +
            ",\"stolen\":" + std::to_string(world.raidStolen) + "}");
    }

    // Returns true while the raid decides what this raider does.
    bool FirstLevel::UpdateTreasuryRaider(Resident& npc, float step)
    {
        const Treasury* treasury = npc.raidPhase > 0 ? TreasuryOf(npc.raidVillage) : nullptr;
        if (!treasury)
        {
            return false;
        }
        npc.raidTimer += step;
        auto flee = [&]()
        {
            npc.raidPhase = 3;
            npc.raidTimer = 0;
            npc.thinkTimer = 0;
            npc.route.clear();
            npc.routeIndex = 0;
        };
        if (npc.raidPhase < 3)
        {
            if (npc.health < 30 || (npc.raidPhase == 1 && npc.raidTimer > RaidMarchSeconds))
            {
                flee();
            }
            else if (npc.actionTimer <= 0 && loadGrace <= 0 && health > 0 && player.IsActive() &&
                     invulnerable <= 0 && Distance(npc.GetPosition(), player.GetPosition()) < 1.6f &&
                     ClearLine(npc.GetPosition(), player.GetPosition()))
            {
                StartResidentAttack(npc, player); // also delays the robbery: standing in the way helps
                return true;
            }
        }
        if (npc.raidPhase == 1)
        {
            npc.activity = std::wstring(VillageDefinitions()[npc.raidVillage].name) + L" 금고로 가는 약탈자";
            if (Distance(npc.GetPosition(), treasury->actor.GetPosition()) <= RaidReach)
            {
                npc.raidPhase = 2;
                npc.raidTimer = 0;
                npc.route.clear();
                npc.routeIndex = 0;
                PlayWorldSound("door", npc.GetPosition());
                if (VillageAt(player.GetPosition()) == npc.raidVillage)
                {
                    Notify(L"약탈자가 금고를 부수고 있습니다! 쓰러뜨리면 사례금을 받습니다.");
                }
            }
            else if (npc.routeIndex >= npc.route.size() && npc.thinkTimer <= 0)
            {
                npc.thinkTimer = 2;
                PlanRoute(npc, TreasurySpot(*treasury));
            }
        }
        else if (npc.raidPhase == 2)
        {
            npc.activity = L"금고를 부수는 중";
            if (npc.raidTimer >= RaidBreakSeconds)
            {
                auto& village = world.villages[npc.raidVillage];
                int haul = RaiderHaul(village);
                village.treasury -= haul;
                village.raidLost += haul;
                world.raidStolen += haul;
                npc.stolenTax = haul;
                PlayWorldSound("pickup_coin", npc.GetPosition());
                flee();
            }
        }
        else
        {
            npc.activity = npc.stolenTax > 0 ? L"훔친 세금을 들고 도주" : L"약탈을 포기하고 도주";
            bool arrived = npc.raidTimer > 4 && npc.routeIndex >= npc.route.size() &&
                           Distance(npc.GetPosition(), treasury->actor.GetPosition()) > 25;
            if (arrived || npc.raidTimer > RaidFleeSeconds)
            {
                npc.wealth += npc.stolenTax;
                npc.stolenTax = 0;
                npc.raidPhase = 0;
                npc.raidVillage = -1;
            }
            else if (npc.routeIndex >= npc.route.size() && npc.thinkTimer <= 0 && !map.SpawnCells().empty())
            {
                npc.thinkTimer = 2;
                Vec2 hideout = npc.GetPosition();
                float best = 1e9f;
                for (int attempt = 0; attempt < 60; ++attempt)
                {
                    Vec2 cell = map.SpawnCells()[random() % map.SpawnCells().size()];
                    float distance = Distance(cell, npc.GetPosition());
                    if (distance > 30 && distance < best)
                    {
                        best = distance;
                        hideout = cell;
                    }
                }
                PlanRoute(npc, hideout);
            }
        }
        return true;
    }

    // Villagers drive raiders (and a player who robbed them) away. Returns true if this decided the turn.
    bool FirstLevel::DefendVillage(Resident& npc)
    {
        if (npc.job == Profession::Child || npc.job == Profession::Raider || npc.health < 20)
        {
            return false;
        }
        const bool hunter = npc.job == Profession::Hunter;
        const float reach = hunter ? 7.5f : DefenderReach;
        int at = VillageAt(npc.GetPosition());
        if (npc.actionTimer <= 0 && at >= 0)
        {
            for (auto& raider : residents)
            {
                if (!raidAlarm || at != world.raidVillage)
                {
                    break;
                }
                if (raider.raidPhase > 0 && raider.health > 0 &&
                    Distance(raider.GetPosition(), npc.GetPosition()) < reach &&
                    ClearLine(npc.GetPosition(), raider.GetPosition()))
                {
                    StartResidentAttack(npc, raider);
                    return true;
                }
            }
            if (PlayerWanted(at) && loadGrace <= 0 && health > 0 && player.IsActive() &&
                Distance(player.GetPosition(), npc.GetPosition()) < reach &&
                ClearLine(npc.GetPosition(), player.GetPosition()))
            {
                StartResidentAttack(npc, player);
                return true;
            }
        }
        // The village's hunters hurry back while raiders are at the treasury.
        const Treasury* treasury = hunter && raidAlarm && npc.homeVillage == world.raidVillage
                                       ? TreasuryOf(world.raidVillage)
                                       : nullptr;
        float distance = treasury ? Distance(npc.GetPosition(), treasury->actor.GetPosition()) : 0;
        if (npc.health < 35 || distance <= 5 || distance >= 60)
        {
            return false;
        }
        npc.activity = L"금고를 지키러 가는 중";
        if (npc.thinkTimer <= 0)
        {
            npc.thinkTimer = 3;
            PlanRoute(npc, TreasurySpot(*treasury));
        }
        return true;
    }

    // A villager's stone or arrow lands. Returns false if the target is neither a raider nor the player.
    bool FirstLevel::ResolveDefenderHit(Resident& npc)
    {
        if (npc.attackTarget == player.GetId())
        {
            if (loadGrace > 0 || health <= 0 || invulnerable > 0)
            {
                if (health > 0 && dodgeProtection > 0)
                {
                    AddDamageNumber(player, DamageKind::Dodge, 0, 87);
                }
                return true;
            }
            int damage =
                (std::min)(health, progress.DamageTaken(DefenderDamage(npc) + 3 - progress.Defense()));
            health -= damage;
            PlayerTookHit(npc.GetPosition());
            GameAudio().Play("player_hurt");
            recentCombat = 4.f;
            invulnerable = .8f;
            AddDamageNumber(player, DamageKind::Player, damage, 87);
            return true;
        }
        for (auto& raider : residents)
        {
            if (raider.GetId() != npc.attackTarget || raider.job != Profession::Raider)
            {
                continue;
            }
            if (raider.health <= 0)
            {
                return true;
            }
            int damage = (std::min)(raider.health, DefenderDamage(npc));
            raider.health -= damage;
            AddDamageNumber(raider,
                            raider.health <= 0 ? DamageKind::Critical : DamageKind::Normal,
                            damage,
                            worldSet.NpcLabelHeight(raider.GetId(), 92));
            raider.reaction.Flash();
            AddImpact(raider.GetPosition(), 1.08f, "burst_spark");
            PlayWorldSound("hit_armour", raider.GetPosition());
            if (raider.health <= 0)
            {
                raider.attack.active = false;
                AddHitFx("defeat_dust", raider.GetPosition(), .28f);
                PlayWorldSound("enemy_defeat", raider.GetPosition());
                SettleRaiderDeath(raider, false);
            }
            return true;
        }
        return false;
    }

    // Raiders are never wiped out for good: a new one may take an empty place each day.
    void FirstLevel::ReviveRaiders()
    {
        for (auto& npc : residents)
        {
            if (npc.job != Profession::Raider || npc.health > 0 || npc.storyId == "NPC_RAIDER_A" ||
                map.SpawnCells().empty() || random() % 2)
            {
                continue;
            }
            for (int attempt = 0; attempt < 40; ++attempt)
            {
                Vec2 cell = map.SpawnCells()[random() % map.SpawnCells().size()];
                if (Distance(cell, player.GetPosition()) < 30 || !map.CanStand(cell))
                {
                    continue;
                }
                npc.SetPosition(cell);
                npc.SetVisible(true);
                npc.health = 100;
                npc.wealth = 20;
                npc.weaponTier = 1;
                npc.trust = npc.fear = npc.resentment = npc.affinity = 0;
                npc.raidPhase = npc.stolenTax = 0;
                npc.raidVillage = -1;
                npc.attack = AttackAnimation();
                npc.reaction = {};
                npc.route.clear();
                npc.routeIndex = 0;
                npc.activity = L"새로 나타난 약탈자";
                break;
            }
        }
    }

    void FirstLevel::StartPlayerRaid(int index)
    {
        if (index < 0)
        {
            return;
        }
        auto& village = world.villages[index];
        if (!world.pkEnabled || village.treasury <= 0 || village.playerRaidDay == world.day)
        {
            GameAudio().Play("ui_error");
            Notify(!world.pkEnabled        ? L"금고를 털려면 창을 닫고 P로 주민 공격을 켜야 합니다."
                   : village.treasury <= 0 ? L"금고가 비어 있습니다."
                                           : L"오늘은 이미 이 금고를 털었습니다.");
            return;
        }
        treasuryOpen = -1;
        playerRaidVillage = index;
        playerRaidTime = 0;
        village.wantedUntil = (std::max)(village.wantedUntil, world.elapsed + 40);
        GameAudio().Play("door");
        Notify(L"금고를 부수는 중입니다. 금고 곁을 떠나면 중단됩니다. 주민들이 막으려 합니다!");
    }

    void FirstLevel::UpdatePlayerRaid(float dt)
    {
        for (int i = 0; i < int(world.villages.size()); ++i)
        {
            auto& village = world.villages[i];
            if (health <= 0 && PlayerWanted(i)) // caught: what is left of the loot goes back
            {
                int returned = (std::min)(progress.coins, village.playerLoot);
                progress.coins -= returned;
                village.treasury += returned;
                village.raidLost = (std::max)(0, village.raidLost - returned);
                village.wantedUntil = 0;
                if (returned > 0)
                {
                    Notify(std::wstring(VillageDefinitions()[i].name) + L" 금고에서 훔친 금화 " +
                           std::to_wstring(returned) + L"개를 도로 빼앗겼습니다.");
                }
            }
            if (!PlayerWanted(i))
            {
                village.playerLoot = 0;
            }
        }
        if (playerRaidVillage < 0)
        {
            return;
        }
        const int index = playerRaidVillage;
        const Treasury* treasury = TreasuryOf(index);
        if (!treasury || health <= 0 ||
            Distance(player.GetPosition(), treasury->actor.GetPosition()) > PlayerLootReach)
        {
            playerRaidVillage = -1;
            if (health > 0)
            {
                Notify(L"금고에서 멀어져 약탈을 그만두었습니다.");
            }
            return;
        }
        playerRaidTime += dt;
        if (playerRaidTime < PlayerLootSeconds)
        {
            return;
        }
        playerRaidVillage = -1;
        auto& village = world.villages[index];
        int haul = PlayerHaul(village);
        village.treasury -= haul;
        village.raidLost += haul;
        village.playerLoot += haul;
        village.playerRaidDay = world.day;
        village.wantedUntil = world.elapsed + WantedSeconds;
        SyncStoryVillage(true);
        village.safety = Clamp(village.safety - 6);
        village.morale = Clamp(village.morale - 6);
        village.tension = Clamp(village.tension + 10);
        SyncStoryVillage(false);
        progress.coins += haul;
        world.karma -= 10;
        world.playerRaidIndex = Clamp(world.playerRaidIndex + 25);
        world.reputationArkhel = (std::max)(-100, world.reputationArkhel - 5);
        world.reputationVarka = (std::max)(-100, world.reputationVarka - 5);
        for (auto& npc : residents)
        {
            if (npc.homeVillage == index && npc.health > 0 && npc.job != Profession::Raider)
            {
                npc.trust = (std::max)(-100, npc.trust - 40);
                npc.resentment = Clamp(npc.resentment + 20);
            }
        }
        GameAudio().Play("pickup_coin");
        std::wstring name = VillageDefinitions()[index].name;
        RecordWorld("PLAYER_TREASURY_RAID",
                    name + L"의 금고가 털렸습니다. 세금 " + std::to_wstring(haul) + L"금화가 사라졌습니다.",
                    index);
        Notify(name + L" 금고에서 금화 " + std::to_wstring(haul) +
               L"개를 훔쳤습니다. 2분 동안 수배되며, 쓰러지면 빼앗깁니다!");
        PerformanceProfiler::Get().WorldEvent(
            "{\"event\":\"player_treasury_raid\",\"village\":" + std::to_string(index) +
            ",\"stolen\":" + std::to_string(haul) + "}");
    }

    void FirstLevel::DrawPlayerRaid(TutorialRenderer& renderer)
    {
        if (playerRaidVillage < 0)
        {
            return;
        }
        Vec2 p = Project(player.GetPosition(), 118);
        renderer.Text(p.x, p.y - 22, L"금고 약탈 중", 15, Color(0xf0b08a), true);
        renderer.Rect(p.x - 41, p.y - 1, 82, 9, Color(0x05080b, .85f));
        renderer.Rect(p.x - 40,
                      p.y,
                      80 * (std::min)(1.f, playerRaidTime / PlayerLootSeconds),
                      7,
                      Color(0xe2845c));
    }
} // namespace tutorial
