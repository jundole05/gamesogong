#include "FirstLevel.h"
#include "VillageEconomy.h"
#include "GameAudio.h"
#include "PerformanceProfiler.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace tutorial
{
    namespace
    {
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

    Resident* FirstLevel::ResidentById(const std::string& id)
    {
        for (auto& npc : residents)
        {
            if (npc.storyId == id)
            {
                return &npc;
            }
        }
        return nullptr;
    }

    void FirstLevel::RecordWorld(const std::string& id,
                                 const std::wstring& message,
                                 int origin,
                                 Resident* witness)
    {
        world.memories.insert(id);
        PublishVillageNews(id, message, origin, witness);
        world.journal.push_front(L"[" + std::to_wstring(world.day) + L"일] " + message);
        if (world.journal.size() > 32)
        {
            world.journal.pop_back();
        }
        if ((witness && Distance(player.GetPosition(), witness->GetPosition()) < 10) ||
            (!witness && VillageAt(player.GetPosition()) == origin) || id == "HUNT_TRACKS" ||
            id == "RELIC_OBSERVED")
        {
            Notify(message);
        }
        std::ostringstream record;
        record << "{\"event\":\"world_state_change\",\"reason_id\":\"" << id
               << "\",\"world_day\":" << world.day << ",\"world_seconds\":" << int(world.elapsed)
               << ",\"region_safety_village\":" << world.safety << ",\"region_supply_food\":" << world.food
               << ",\"region_supply_medicine\":" << world.medicine
               << ",\"region_border_tension\":" << world.tension << ",\"event_herb_path_stage\":\""
               << world.events["EVENT_HERB_PATH"] << "\",\"path_access\":\"" << world.pathAccess
               << "\",\"festival_status\":\"" << world.festivalStatus << "\"}";
        PerformanceProfiler::Get().WorldEvent(record.str());
    }

    void FirstLevel::InitializeWorld()
    {
        world = OpenWorldState();
        residents.clear();
        talkingTo.clear();
        herbRegrow = 0;
        residents.emplace_back("NPC_MIRA", L"미라", Profession::Mayor, RiverfordPlace({8.5f, 18.5f}));
        residents.emplace_back("NPC_LEON", L"레온", Profession::Investigator, RiverfordPlace({11.5f, 10.5f}));
        residents.emplace_back("NPC_SAHA", L"사하", Profession::Hunter, RiverfordPlace({12.5f, 24.5f}));
        residents.emplace_back("NPC_YENA", L"예나", Profession::Healer, RiverfordPlace({5.5f, 24.5f}));
        residents.emplace_back("NPC_DORAN", L"도란", Profession::Merchant, RiverfordPlace({5.5f, 13.5f}));
        residents.emplace_back("NPC_NARI", L"나리", Profession::Child, RiverfordPlace({9.0f, 21.5f}));
        residents.emplace_back("NPC_OREN", L"오렌", Profession::Artisan, RiverfordPlace({5.5f, 8.5f}));
        residents.emplace_back("NPC_TRADER_A",
                               L"이동 상인 하민",
                               Profession::Merchant,
                               RiverfordPlace({11.5f, 14.5f}));
        residents.emplace_back("NPC_HUNTER_A",
                               L"사냥꾼 단우",
                               Profession::Hunter,
                               RiverfordPlace({11.5f, 22.5f}));
        residents.emplace_back("NPC_RAIDER_A",
                               L"약탈자 라크",
                               Profession::Raider,
                               RiverfordPlace({12.5f, 28.5f}));
        residents.back().raidIndex = 80;
        for (std::size_t i = 0; i < residents.size(); ++i)
        {
            residents[i].thinkTimer = float(i) * .3f;
            auto& npc = residents[i];
            npc.staysAtHome = npc.job == Profession::Mayor || npc.job == Profession::Healer ||
                              npc.job == Profession::Child || npc.job == Profession::Artisan ||
                              npc.storyId == "NPC_DORAN";
            if (npc.staysAtHome)
            {
                npc.activity = npc.job == Profession::Healer     ? L"진료소 앞 · 치료 대기"
                               : npc.job == Profession::Merchant ? L"빵집 앞 · 교역 대기"
                                                                 : L"거점에서 일상 업무";
            }
        }
        villageBuildings.clear();
        villageBuildings.emplace_back(ActorKind::Prop, RiverfordPlace({4.5f, 7.5f}), L"오렌의 공방");
        villageBuildings.emplace_back(ActorKind::Prop, RiverfordPlace({4.5f, 12.5f}), L"도란의 교역 빵집");
        villageBuildings.emplace_back(ActorKind::Prop, RiverfordPlace({4.5f, 23.5f}), L"예나의 진료소");
        villageBuildings.emplace_back(ActorKind::Prop, RiverfordPlace({10.5f, 9.5f}), L"공동 조사 숙소");
        villageBuildings.emplace_back(ActorKind::Prop, RiverfordPlace({11.5f, 27.5f}), L"여행자 숙소");
        InitializeExpandedVillages();
        if (worldSet.ready)
        {
            BuildWorldVisuals();
        }
        RecordWorld("INTRO_ARRIVAL", L"회복력 27년. 여울목은 아르켈과 바르카가 함께 머무는 중립 마을입니다.");
    }

    void FirstLevel::PlanRoute(Resident& npc, Vec2 destination)
    {
        if (npc.staysAtHome)
        {
            npc.route.clear();
            npc.routeIndex = 0;
            npc.destination = npc.home;
            return;
        }
        if (routeBudget <= 0)
        {
            return;
        }
        --routeBudget;
        npc.destination = destination;
        npc.route = map.FindPath(npc.GetPosition(), destination);
        npc.routeIndex = 0;
    }

    bool FirstLevel::IsChildActor(ActorId id) const
    {
        for (const auto& resident : residents)
        {
            if (resident.GetId() == id)
            {
                return resident.job == Profession::Child;
            }
        }
        return false;
    }

    void FirstLevel::StartResidentAttack(Resident& npc, Actor& target)
    {
        if (npc.job == Profession::Child || IsChildActor(target.GetId()))
        {
            npc.attack.active = false;
            return;
        }
        if (npc.reaction.IsStopped())
        {
            return;
        }
        npc.attackTarget = target.GetId();
        npc.attackAim = target.GetPosition();
        Vec2 delta = npc.attackAim - npc.GetPosition();
        float distance = Distance(npc.attackAim, npc.GetPosition());
        if (distance > .001f)
        {
            npc.heading = delta * (1.f / distance);
        }
        bool bow = npc.job == Profession::Hunter;
        npc.attack.Start(bow ? AttackWeapon::Bow : AttackWeapon::Dagger, bow ? .8f : .5f);
        if (!bow)
        {
            PlayWorldSound("sword_swing", npc.GetPosition());
        }
        npc.actionTimer = bow ? 1.5f : 3.f;
        npc.walking = false;
    }

    void FirstLevel::UpdateResidentAttacks(float dt)
    {
        for (auto& npc : residents)
        {
            float npcDt = npc.reaction.ActiveDelta(dt);
            if (npcDt <= 0)
            {
                continue;
            }
            if (npc.job == Profession::Child || npc.health <= 0 || !npc.IsActive() ||
                (npc.attack.active && IsChildActor(npc.attackTarget)))
            {
                npc.attack.active = false;
                continue;
            }
            if (npc.attack.active && npc.attack.weapon == AttackWeapon::Bow && npc.attack.Phase() < .5f)
            {
                if (Actor* target = FindActor(npc.attackTarget))
                {
                    npc.attackAim = target->GetPosition();
                    Vec2 delta = npc.attackAim - npc.GetPosition();
                    float length = Distance(npc.attackAim, npc.GetPosition());
                    if (length > .001f)
                    {
                        npc.heading = delta * (1 / length);
                    }
                }
            }
            if (npc.attack.Advance(npcDt))
            {
                if (npc.attack.weapon == AttackWeapon::Bow)
                {
                    PlayWorldSound("sword_swing", npc.GetPosition());
                }
                ResolveResidentAttack(npc);
            }
        }
    }

    void FirstLevel::ResolveResidentAttack(Resident& npc)
    {
        if (npc.job == Profession::Child || IsChildActor(npc.attackTarget))
        {
            npc.attack.active = false;
            return;
        }
        Actor* target = FindActor(npc.attackTarget);
        bool defender = npc.job != Profession::Raider;
        float range = npc.attack.weapon == AttackWeapon::Bow ? 7.5f : defender ? 6.5f : 1.8f;
        if (!target || !target->IsActive() || Distance(npc.GetPosition(), target->GetPosition()) > range ||
            !ClearLine(npc.GetPosition(), target->GetPosition()))
        {
            return;
        }
        // Villagers defending their treasury: a stone or arrow misses a target that moved away in time.
        if (defender && (Distance(npc.attackAim, target->GetPosition()) > .9f || ResolveDefenderHit(npc)))
        {
            return;
        }
        if (npc.attack.weapon == AttackWeapon::Bow)
        {
            if (Distance(npc.attackAim, target->GetPosition()) > .9f)
            {
                return;
            }
            for (auto& enemy : enemies)
            {
                if (enemy.GetId() != npc.attackTarget || enemy.health <= 0)
                {
                    continue;
                }
                int damage = (std::min)(enemy.health, HunterDamage(npc.weaponTier));
                enemy.health -= damage;
                AddDamageNumber(enemy,
                                enemy.health <= 0 ? DamageKind::Critical : DamageKind::Normal,
                                damage,
                                EnemyEffectHeight(enemy.kind));
                PlayWorldSound("hit_flesh", enemy.GetPosition());
                enemy.reaction.Flash();
                enemy.reaction.Push(enemy.GetPosition() - npc.GetPosition(), enemy.kind == 2 ? .175f : .35f);
                AddEnemyImpact(enemy);
                // Retain close-range retaliation only when the creature can actually reach the hunter.
                if (Distance(npc.GetPosition(), enemy.GetPosition()) < 1.8f)
                {
                    int retaliation = (std::min)(npc.health, 6);
                    npc.health -= retaliation;
                    AddDamageNumber(npc,
                                    npc.health <= 0 ? DamageKind::Critical : DamageKind::Normal,
                                    retaliation,
                                    worldSet.NpcLabelHeight(npc.GetId(), 92));
                    npc.reaction.Flash();
                    npc.reaction.Push(npc.GetPosition() - enemy.GetPosition(), .35f);
                    AddImpact(npc.GetPosition(), 1.08f, "burst_chip");
                }
                if (enemy.health <= 0)
                {
                    enemy.health = 0;
                    PlayWorldSound("enemy_defeat", enemy.GetPosition());
                    enemy.deathElapsed = 0;
                    enemy.SetVisible(!legacyRendering && worldSet.EnemyMeshEnabled(enemy.kind) &&
                                     MonsterDeathSeconds > 0);
                    enemy.windup = 0;
                    enemy.respawn = MonsterRespawnSeconds;
                    npc.goods += 2;
                    ++npc.insight;
                    if (auto* buyer = VillageBuyer(npc.homeVillage))
                    {
                        PlanRoute(npc, buyer->home);
                    }
                }
                return;
            }
        }
        else if (npc.attackTarget == player.GetId())
        {
            if (loadGrace > 0 || health <= 0 || invulnerable > 0)
            {
                if (health > 0 && dodgeProtection > 0)
                {
                    AddDamageNumber(player, DamageKind::Dodge, 0, 87);
                }
                return;
            }
            int stolen = (std::min)(5, progress.coins);
            progress.coins -= stolen;
            npc.wealth += stolen;
            int damage = (std::min)(health, progress.DamageTaken(9 + (npc.weaponTier - 1) * 2));
            health -= damage;
            PlayerTookHit(npc.GetPosition());
            GameAudio().Play("player_hurt");
            recentCombat = 4.f;
            invulnerable = .8f;
            npc.resentment = 100;
            AddDamageNumber(player, DamageKind::Player, damage, 87);
            Notify(L"약탈자의 습격! PK를 켜지 않아도 약탈자에게 반격할 수 있습니다.");
        }
        else
        {
            for (auto& victim : residents)
            {
                if (victim.job == Profession::Child || victim.GetId() != npc.attackTarget ||
                    victim.health <= 0)
                {
                    continue;
                }
                int stolen = (std::min)(8, victim.wealth);
                victim.wealth -= stolen;
                npc.wealth += stolen;
                // The village's training and weapons protect its people on the road as well.
                int guard = TechLevel(world.villages[victim.homeVillage], VillageTech::Guard);
                int damage =
                    (std::min)(victim.health, (std::max)(4, 12 + (npc.weaponTier - 1) * 3 - guard * 2));
                victim.health -= damage;
                AddDamageNumber(victim,
                                victim.health <= 0 ? DamageKind::Critical : DamageKind::Normal,
                                damage,
                                worldSet.NpcLabelHeight(victim.GetId(), 92));
                victim.reaction.Flash();
                victim.reaction.Push(victim.GetPosition() - npc.GetPosition(), .35f);
                AddImpact(victim.GetPosition(),
                          1.08f,
                          victim.job == Profession::Raider ? "burst_spark" : "burst_chip");
                PlayWorldSound(victim.job == Profession::Raider ? "hit_armour" : "hit_flesh",
                               victim.GetPosition());
                int retaliation = (std::min)(npc.health, 8 + (victim.weaponTier - 1) * 3);
                npc.health -= retaliation;
                AddDamageNumber(npc,
                                npc.health <= 0 ? DamageKind::Critical : DamageKind::Normal,
                                retaliation,
                                worldSet.NpcLabelHeight(npc.GetId(), 92));
                npc.reaction.Flash();
                npc.reaction.Push(npc.GetPosition() - victim.GetPosition(), .35f);
                AddImpact(npc.GetPosition(), 1.08f, "burst_spark");
                auto& village = world.villages[NearestVillage(victim.GetPosition())];
                village.safety = Clamp(village.safety - 1);
                SyncStoryVillage(false);
                victim.fear = Clamp(victim.fear + 5);
                RecordWorld("NPC_RAID",
                            victim.GetName() + L"의 교역 물자가 약탈당했습니다.",
                            NearestVillage(victim.GetPosition()),
                            &npc);
                if (victim.health == 0)
                {
                    victim.SetVisible(false);
                    AddHitFx("defeat_dust", victim.GetPosition(), .28f);
                    PlayWorldSound("enemy_defeat", victim.GetPosition());
                    victim.attack.active = false;
                }
                else
                {
                    PlanRoute(victim, victim.home);
                }
                return;
            }
        }
    }

    void FirstLevel::UpdateResidentMotion(float dt)
    {
        // Motion is frame-rate based; route planning and world decisions remain low frequency.
        for (auto& npc : residents)
        {
            float npcDt = npc.reaction.ActiveDelta(dt);
            if (npcDt <= 0 || !npc.IsActive())
            {
                continue;
            }
            npc.walking = false;
            if (npc.health <= 0)
            {
                npc.SetVisible(false);
            }
            if (npc.reaction.knockbackTime > 0)
            {
                npc.SetPosition(map.Move(npc.GetPosition(), npc.reaction.AdvanceKnockback(npcDt)));
                continue;
            }
            if (npc.health <= 0 || npc.attack.active)
            {
                continue;
            }

            Vec2 previous = npc.GetPosition();
            Vec2 look = npc.heading;
            if (!npc.staysAtHome)
            {
                float budget = (npc.raidPhase ? 2.9f : 2.2f) * npcDt;
                while (budget > 0 && npc.routeIndex < npc.route.size())
                {
                    Vec2 delta = npc.route[npc.routeIndex] - npc.GetPosition();
                    float distance = Distance(npc.route[npc.routeIndex], npc.GetPosition());
                    if (distance < .001f)
                    {
                        ++npc.routeIndex;
                        continue;
                    }
                    float travel = (std::min)(budget, distance);
                    Vec2 next = map.Move(npc.GetPosition(), delta * (travel / distance));
                    float moved = Distance(next, npc.GetPosition());
                    npc.SetPosition(next);
                    budget -= travel;
                    if (moved < .0001f)
                    {
                        break;
                    }
                    if (Distance(next, npc.route[npc.routeIndex]) < .001f)
                    {
                        ++npc.routeIndex;
                    }
                }
            }

            float moved = Distance(npc.GetPosition(), previous);
            npc.walking = moved > .0001f;
            if (npc.walking)
            {
                look = npc.GetPosition() - previous;
                npc.walkCycle = std::fmod(npc.walkCycle + moved * (10.f / 2.2f), 8.f);
            }
            else if (health > 0 && player.IsActive() &&
                     Distance(player.GetPosition(), npc.GetPosition()) < 6 &&
                     Distance(player.GetPosition(), npc.GetPosition()) > .2f)
            {
                look = player.GetPosition() - npc.GetPosition();
            }
            // Rotate by the shortest arc, including a 180-degree turn without a zero vector.
            float angle = std::atan2(npc.heading.y, npc.heading.x);
            float difference = std::atan2(std::sin(std::atan2(look.y, look.x) - angle),
                                          std::cos(std::atan2(look.y, look.x) - angle));
            float turn = 6.f * npcDt;
            angle += (std::max)(-turn, (std::min)(turn, difference));
            npc.heading = {std::cos(angle), std::sin(angle)};
        }
    }

    void FirstLevel::UpdateWorld(float dt)
    {
        ProfileScope scope(PerfStage::NPCSimulation);
        world.elapsed += dt;
        world.day = 1 + int(world.elapsed / 180);
        world.segment = int(world.elapsed / 36) % 5;
        world.region = RegionAt(player.GetPosition());
        routeBudget = 4;
        SyncStoryVillage(true);
        herbRegrow = (std::max)(0.f, herbRegrow - dt);
        UpdateResidentAttacks(dt);
        UpdateResidentMotion(dt);
        world.simulationAccumulator += dt;
        if (world.simulationAccumulator < .2f)
        {
            return;
        }
        float step = world.simulationAccumulator;
        world.simulationAccumulator = 0;
        UpdateVillageNetwork(step);
        UpdateTreasuryRaids();
        PerformanceProfiler::Get().Count(PerfCounter::ResidentDecisions, residents.size());
        for (auto& npc : residents)
        {
            if (npc.health <= 0 || !npc.IsActive() || npc.reaction.IsStopped())
            {
                continue;
            }
            npc.thinkTimer -= step;
            npc.actionTimer = (std::max)(0.f, npc.actionTimer - step);
            if (npc.attack.active || UpdateTreasuryRaider(npc, step) || DefendVillage(npc))
            {
                continue;
            }
            if (npc.staysAtHome)
            {
                npc.activity = npc.job == Profession::Healer     ? L"진료소 앞 · 치료 대기"
                               : npc.job == Profession::Merchant ? L"빵집 앞 · 교역 대기"
                                                                 : L"거점에서 일상 업무";
            }
            if (npc.health < 35 || (world.segment == 4 && !npc.courier))
            {
                npc.activity = npc.staysAtHome ? L"거점에서 휴식·회복" : L"귀가·회복";
                if (Distance(npc.destination, npc.home) > .1f)
                {
                    PlanRoute(npc, npc.home);
                }
                if (Distance(npc.GetPosition(), npc.home) < .8f && npc.actionTimer <= 0)
                {
                    npc.health = (std::min)(ResidentHealthLimit(npc), npc.health + 8);
                    npc.actionTimer = 3;
                }
                continue;
            }
            if (!npc.staysAtHome && npc.thinkTimer <= 0 && npc.routeIndex >= npc.route.size())
            {
                npc.thinkTimer = 5 + float(random() % 5);
                if (npc.job == Profession::Hunter || npc.job == Profession::Raider)
                {
                    if (npc.goods > 0)
                    {
                        if (auto* buyer = VillageBuyer(npc.homeVillage))
                        {
                            PlanRoute(npc, buyer->home);
                        }
                        npc.activity = L"마을에 전리품 판매";
                    }
                    else if (!map.SpawnCells().empty())
                    {
                        Vec2 target = map.SpawnCells()[random() % map.SpawnCells().size()];
                        float best = 1000;
                        if (npc.job == Profession::Hunter)
                        {
                            for (const auto& enemy : enemies)
                            {
                                float distance = Distance(npc.GetPosition(), enemy.GetPosition());
                                if (enemy.health > 0 && !IsBoss(enemy.kind) && distance < best)
                                {
                                    target = enemy.GetPosition();
                                    best = distance;
                                }
                            }
                        }
                        else
                        {
                            for (const auto& victim : residents)
                            {
                                float distance = Distance(npc.GetPosition(), victim.GetPosition());
                                if (&victim != &npc && victim.job != Profession::Child && victim.health > 0 &&
                                    victim.wealth > 0 && VillageAt(victim.GetPosition()) < 0 &&
                                    distance < best)
                                {
                                    target = victim.GetPosition();
                                    best = distance;
                                }
                            }
                        }
                        PlanRoute(npc, target);
                        npc.activity = npc.job == Profession::Hunter ? L"숲에서 사냥" : L"교역로 약탈 탐색";
                    }
                }
                else if (npc.courier)
                {
                    continue; // Travel and arrival decisions are owned by the village network.
                }
                else if (npc.job == Profession::Investigator)
                {
                    PlanRoute(npc, npc.insight % 2 ? npc.home : relicSite.GetPosition());
                    npc.activity = L"관측과 기록·깨달음";
                }
                else
                {
                    PlanRoute(npc,
                              Distance(npc.GetPosition(), npc.home) < 1
                                  ? VillageDefinitions()[npc.homeVillage].centre
                                  : npc.home);
                    npc.activity = npc.job == Profession::Merchant ? L"광장 교역" : L"주민 지원·일상";
                }
            }
            if (npc.actionTimer > 0)
            {
                continue;
            }
            if (npc.job == Profession::Hunter)
            {
                for (auto& enemy : enemies)
                {
                    if (enemy.health > 0 && enemy.IsActive() && !IsBoss(enemy.kind) &&
                        Distance(enemy.GetPosition(), npc.GetPosition()) <= 7.5f &&
                        ClearLine(npc.GetPosition(), enemy.GetPosition()))
                    {
                        StartResidentAttack(npc, enemy);
                        break;
                    }
                }
            }
            else if (npc.job == Profession::Raider && npc.raidIndex >= 60 && VillageAt(npc.GetPosition()) < 0)
            {
                for (auto& victim : residents)
                {
                    if (&victim != &npc && victim.health > 0 && victim.job != Profession::Child &&
                        victim.wealth > 0 && Distance(npc.GetPosition(), victim.GetPosition()) < 1.8f &&
                        ClearLine(npc.GetPosition(), victim.GetPosition()))
                    {
                        StartResidentAttack(npc, victim);
                        break;
                    }
                }
                if (!npc.attack.active && loadGrace <= 0 && health > 0 && player.IsActive() &&
                    Distance(npc.GetPosition(), player.GetPosition()) < 1.6f && invulnerable <= 0 &&
                    ClearLine(npc.GetPosition(), player.GetPosition()))
                {
                    StartResidentAttack(npc, player);
                }
            }
            if (npc.attack.active)
            {
                continue;
            }
            if (!npc.courier && VillageAt(npc.GetPosition()) >= 0 && npc.goods > 0)
            {
                int villageIndex = VillageAt(npc.GetPosition());
                Resident* buyer = VillageBuyer(villageIndex);
                if (buyer && buyer->health > 0 && buyer->wealth >= 6 &&
                    Distance(buyer->GetPosition(), npc.GetPosition()) < 2)
                {
                    buyer->wealth -= 6;
                    npc.wealth += 6;
                    --npc.goods;
                    world.villages[villageIndex].food = Clamp(world.villages[villageIndex].food + 2);
                    npc.actionTimer = 4;
                }
            }
            if (!npc.walking && npc.actionTimer <= 0)
            {
                npc.actionTimer = 12;
                ++npc.insight;
                if (npc.job == Profession::Artisan)
                {
                    auto& village = world.villages[npc.homeVillage];
                    village.safety = Clamp(village.safety + 1);
                }
                if (npc.job == Profession::Healer && world.villages[npc.homeVillage].medicine > 0)
                {
                    for (auto& patient : residents)
                    {
                        if (patient.health > 0 && patient.health < 90 &&
                            Distance(patient.GetPosition(), npc.GetPosition()) < 3)
                        {
                            --world.villages[npc.homeVillage].medicine;
                            patient.health = (std::min)(ResidentHealthLimit(patient), patient.health + 15);
                            break;
                        }
                    }
                }
            }
        }

        SyncStoryVillage(false);
        ProfileScope eventsScope(PerfStage::WorldEvents);
        auto& herbStage = world.events["EVENT_HERB_PATH"];
        if (herbStage == "inactive" && world.elapsed >= 36 && world.corruption >= 25 && world.medicine <= 50)
        {
            herbStage = "active";
            world.herbDeadline = world.elapsed + 360;
            RecordWorld("EVENT_HERB_PATH",
                        L"약초 수레가 오지 않았습니다. 예나와 사하가 대응을 고민합니다. 개입은 자유입니다.");
        }
        if (herbStage == "active" && world.elapsed >= world.herbDeadline)
        {
            auto* saha = ResidentById("NPC_SAHA");
            auto* leon = ResidentById("NPC_LEON");
            herbStage = "npc_resolved";
            if (saha && saha->health > 0 && leon && leon->health > 0 && world.tension < 55)
            {
                world.pathAccess = "community_rules";
                world.medicine = Clamp(world.medicine + 12);
                RecordWorld("HERB_NPC_AGREEMENT",
                            L"사하와 레온이 공동 표식을 합의했습니다. 주민이 약초를 운반했습니다.");
            }
            else if (saha && saha->health > 0)
            {
                world.pathAccess = "closed_temporarily";
                world.reopenAt = world.elapsed + 180;
                RecordWorld(
                    "HERB_NPC_CLOSURE",
                    L"사하가 채집을 하루 쉬기로 했습니다. 이동은 가능하지만 약초 채집은 잠시 중단됩니다.");
            }
            else
            {
                world.pathAccess = "restricted";
                world.medicine = Clamp(world.medicine - 10);
                world.morale = Clamp(world.morale - 10);
                RecordWorld(
                    "HERB_AFTERMATH",
                    L"약초 길 안내가 중단되었습니다. 진료소 물자가 줄었습니다. 직접 보급할 수 있습니다.");
            }
            if (world.promised && !world.promiseSettled)
            {
                world.promiseSettled = true;
                if (auto* yena = ResidentById("NPC_YENA"))
                {
                    yena->trust -= 10;
                }
                RecordWorld("PROMISE_MISSED",
                            L"약초 전달 약속의 기한이 지났습니다. 예나는 다음 약속을 경계합니다.");
            }
        }
        if (world.pathAccess == "closed_temporarily" && world.elapsed >= world.reopenAt)
        {
            world.pathAccess = "open";
            RecordWorld("PATH_REOPENED", L"약초 길의 채집 표식이 다시 열렸습니다.");
        }
        if ((world.festivalStatus == "preparing" || world.festivalStatus == "postponed") &&
            world.elapsed >= world.festivalDeadline)
        {
            bool later = world.festivalStatus == "postponed";
            auto* mira = ResidentById("NPC_MIRA");
            if (!mira || mira->health <= 0 || world.safety < 40 || world.food < 20 || world.morale < 25)
            {
                world.festivalStatus = "cancelled";
                RecordWorld("EVENT_LANTERN_FESTIVAL",
                            L"모이는 축제는 취소됐습니다. 미라가 있다면 물자를 보태 재예약할 수 있습니다.");
            }
            else if (world.food < 40)
            {
                world.festivalStatus = "postponed";
                world.festivalDeadline += 180;
                RecordWorld("EVENT_LANTERN_FESTIVAL", L"주민들이 보급을 기다리며 축제를 하루 미뤘습니다.");
            }
            else
            {
                world.festivalStatus = world.tension >= 60 ? "held_tense"
                                       : later             ? "held_later"
                                                           : "held_small";
                world.food -= 15;
                world.morale = Clamp(world.morale + 8);
                RecordWorld(
                    "EVENT_LANTERN_FESTIVAL",
                    world.tension >= 60
                        ? L"등불은 켜졌지만 주민들은 떨어져 앉습니다. 갈등은 남아 있습니다."
                        : L"작은 등불 축제가 열렸습니다. 내일도 사냥과 교역, 주민의 삶은 이어집니다.");
            }
            world.events["EVENT_LANTERN_FESTIVAL"] = world.festivalStatus;
        }
    }

    void FirstLevel::AttackResident()
    {
        for (auto& npc : residents)
        {
            if (npc.job == Profession::Child || npc.health <= 0 ||
                (!world.pkEnabled && npc.job != Profession::Raider) ||
                Distance(npc.GetPosition(), player.GetPosition()) > 1.9f ||
                !ClearLine(player.GetPosition(), npc.GetPosition()))
            {
                continue;
            }
            Vec2 offset = npc.GetPosition() - player.GetPosition();
            if (offset.x * facing.x + offset.y * facing.y < -.15f)
            {
                continue;
            }
            int damage = (std::min)(npc.health, progress.AttackPower());
            npc.health -= damage;
            AddDamageNumber(npc,
                            npc.health == 0 ? DamageKind::Critical : DamageKind::Normal,
                            damage,
                            worldSet.NpcLabelHeight(npc.GetId(), 92));
            PlayerLandedHit(npc.reaction, npc.health == 0);
            AddImpact(npc.GetPosition(), 1.08f, npc.job == Profession::Raider ? "burst_spark" : "burst_chip");
            PlayWorldSound(npc.job == Profession::Raider ? "hit_armour" : "hit_flesh", npc.GetPosition());
            recentCombat = 4.f;
            npc.resentment = Clamp(npc.resentment + 20);
            npc.trust = (std::max)(-100, npc.trust - 20);
            if (npc.job != Profession::Raider)
            {
                world.playerRaidIndex = Clamp(world.playerRaidIndex + 10);
                bool witnessed = false;
                for (auto& witness : residents)
                {
                    if (witness.health > 0 && Distance(witness.GetPosition(), npc.GetPosition()) < 6 &&
                        ClearLine(witness.GetPosition(), npc.GetPosition()))
                    {
                        witnessed = true;
                        witness.fear = Clamp(witness.fear + 10);
                        witness.trust = (std::max)(-100, witness.trust - 5);
                        world.memories.insert("WITNESSED_ASSAULT_" + witness.storyId);
                        if (witness.storyId == "NPC_LEON")
                        {
                            world.reputationArkhel = (std::max)(-100, world.reputationArkhel - 5);
                        }
                        if (witness.storyId == "NPC_SAHA")
                        {
                            world.reputationVarka = (std::max)(-100, world.reputationVarka - 5);
                        }
                    }
                }
                if (witnessed)
                {
                    auto& village = world.villages[NearestVillage(npc.GetPosition())];
                    village.tension = Clamp(village.tension + 3);
                    village.morale = Clamp(village.morale - 1);
                    SyncStoryVillage(false);
                    RecordWorld("WITNESSED_ASSAULT",
                                L"주민 공격을 목격한 사람들이 경계합니다. 국경 긴장이 높아졌습니다.",
                                NearestVillage(npc.GetPosition()),
                                &npc);
                }
            }
            if (npc.health == 0)
            {
                AddHitFx("defeat_dust", npc.GetPosition(), .28f);
                PlayWorldSound("enemy_defeat", npc.GetPosition());
                const bool raiding = npc.raidPhase > 0;
                SettleRaiderDeath(npc, true);
                const std::wstring raidNotice = raiding ? notice : std::wstring();
                loot.push_back({npc.GetPosition(), ItemKind::Coin, npc.wealth, 600});
                npc.wealth = 0;
                auto& village = world.villages[NearestVillage(npc.GetPosition())];
                village.safety = Clamp(village.safety - 5);
                SyncStoryVillage(false);
                RecordWorld("DEATH_" + npc.storyId,
                            npc.GetName() +
                                (npc.job == Profession::Raider && npc.storyId != "NPC_RAIDER_A"
                                     ? L"이 쓰러졌습니다. 며칠 뒤 다른 약탈자가 나타날 수 있습니다."
                                     : L"이 쓰러졌습니다. 맡던 활동은 중단되고 재등장하지 않습니다."),
                            NearestVillage(npc.GetPosition()),
                            &npc);
                if (raiding)
                {
                    Notify(raidNotice); // the rescued taxes matter more than the general message
                }
                if (talkingTo == npc.storyId)
                {
                    talkingTo.clear();
                }
            }
            else if (npc.raidPhase == 0)
            {
                PlanRoute(npc, npc.home);
            }
            break;
        }
    }

    void FirstLevel::CreateChests()
    {
        chests.clear();
        chestRegions.clear();
        for (const auto& site : worldSet.ChestSites())
        {
            chests.emplace_back(ActorKind::Prop, site.position, L"보물상자");
            chests.back().SetRotation(site.yaw);
            chestRegions.push_back(site.region);
        }
        chestOpened.assign(chests.size(), 0);
        for (size_t i = 0; i < chests.size() && i < chestState.size(); ++i)
        {
            chestOpened[i] = chestState[i] == '1';
        }
    }

    std::string FirstLevel::EncodeChests() const
    {
        std::string text;
        for (char opened : chestOpened)
        {
            text += opened ? '1' : '0';
        }
        return text.empty() ? chestState : text;
    }

    void FirstLevel::DecodeChests(const std::string& text)
    {
        chestState = text;
        for (size_t i = 0; i < chestOpened.size(); ++i)
        {
            chestOpened[i] = i < text.size() && text[i] == '1';
        }
    }

    bool FirstLevel::OpenNearbyChest()
    {
        size_t nearest = chests.size();
        float distance = 1.9f;
        for (size_t i = 0; i < chests.size(); ++i)
        {
            float d = Distance(player.GetPosition(), chests[i].GetPosition());
            if (!chestOpened[i] && d < distance && ClearLine(player.GetPosition(), chests[i].GetPosition()))
            {
                nearest = i;
                distance = d;
            }
        }
        if (nearest == chests.size())
        {
            return false;
        }
        chestOpened[nearest] = 1;
        chestState = EncodeChests();
        // Farther, harsher regions (seraph fall, ember highland) give a better tier.
        int region = chestRegions[nearest];
        int tier = (region == 1 || region == 3) ? 3 : 2;
        Vec2 at = chests[nearest].GetPosition(), toward = player.GetPosition() - at;
        float length = std::sqrt(toward.x * toward.x + toward.y * toward.y);
        toward = length > .01f ? toward * (1 / length) : Vec2(0, 1);
        Vec2 side(-toward.y, toward.x);
        Vec2 drop = at + toward * .9f;
        loot.push_back({drop + side * -.6f, ItemKind::Coin, 30 + tier * 10 + int(random() % 21), 600});
        loot.push_back({drop, ItemKind::Potion, 1 + int(nearest % 2), 600});
        loot.push_back({drop + side * .6f, nearest % 2 ? ItemKind::Armor : ItemKind::Weapon, tier, 600});
        GameAudio().Play("pickup_coin");
        autoSavePending = true;
        Notify(L"보물상자를 열었습니다! 쏟아진 전리품을 E로 주우세요.");
        PerformanceProfiler::Get().WorldEvent(
            "{\"event\":\"chest_opened\",\"index\":" + std::to_string(nearest) +
            ",\"region\":" + std::to_string(region) + "}");
        return true;
    }

    bool FirstLevel::WorldInteract()
    {
        if (Distance(player.GetPosition(), herbSite.GetPosition()) < 2)
        {
            if (world.pathAccess == "closed_temporarily")
            {
                Notify(L"오늘은 채집을 쉽니다. 통행과 사냥은 가능합니다.");
            }
            else if (herbRegrow > 0)
            {
                Notify(L"약초가 다시 자라려면 조금 기다려야 합니다.");
            }
            else
            {
                world.herbs += 2;
                GameAudio().Play("pickup_item");
                herbRegrow = 60;
                world.memories.insert("evidence_old_marker");
                RecordWorld("HUNT_TRACKS",
                            L"오래된 표식과 물을 피한 발자국을 관측했습니다. 약초 두 묶음을 채집했습니다.");
            }
            return true;
        }
        if (Distance(player.GetPosition(), relicSite.GetPosition()) < 2)
        {
            if (world.memories.insert("evidence_residue").second)
            {
                GameAudio().Play("pickup_item");
            }
            world.events["EVENT_RELIC_OBSERVATION"] = "observed";
            RecordWorld(
                "RELIC_OBSERVED",
                L"검은 표면에 은빛 결이 보입니다. 원인은 알 수 없습니다. 레온에게 관측을 전달할 수 있습니다.");
            return true;
        }
        Resident* nearest = nullptr;
        float distance = 2.5f;
        for (auto& npc : residents)
        {
            float d = Distance(player.GetPosition(), npc.GetPosition());
            if (npc.health > 0 && d < distance && ClearLine(player.GetPosition(), npc.GetPosition()))
            {
                nearest = &npc;
                distance = d;
            }
        }
        if (!nearest)
        {
            talkingTo.clear();
            return false;
        }
        GameAudio().Play(talkingTo == nearest->storyId ? "dialogue_next" : "dialogue_open");
        talkingTo = nearest->storyId;
        world.playerKnownNews.insert(nearest->knownNews.begin(), nearest->knownNews.end());
        conversation = nearest->GetName() + L": 내 일을 하며 살아가고 있어요. 이야기는 들을 수 있어요.";
        if (talkingTo == "NPC_MIRA")
        {
            conversation =
                L"미라: 서로의 의도를 대신 설명하지 맙시다. 여울목의 중립과 겨울 보급을 지켜야 해요.";
        }
        if (talkingTo == "NPC_LEON")
        {
            conversation = L"레온: 균열인지 잔류 마력인지 아직 답은 없습니다. 직접 본 관측만 기록하겠습니다.";
        }
        if (talkingTo == "NPC_SAHA")
        {
            conversation =
                L"사하: 발자국이 물가를 피하고 있어. 이유는 아직 몰라. 오래된 길 표식은 건드리지 마.";
        }
        if (talkingTo == "NPC_YENA")
        {
            conversation = L"예나: 약초가 오지 않았어요. 명령하진 않을게요. 다만 환자에게 약이 필요합니다.";
        }
        if (talkingTo == "NPC_DORAN")
        {
            conversation = L"도란: 밀 반, 보리 반이오. 어느 깃발 아래서 왔든 거래는 할 수 있지.";
        }
        if (talkingTo == "NPC_NARI")
        {
            conversation = world.tension >= 60 ? L"나리: 오늘은 엄마가 광장에 혼자 가지 말랬어요."
                                               : L"나리: 등불이 하나면 모두 같이 볼 수 있잖아요.";
        }
        if (talkingTo == "NPC_OREN")
        {
            conversation =
                L"오렌: 의자는 고치면 다시 앉을 수 있지. 사람은 그렇게 간단하지 않아. 동생을 업어 온 건 바르카 사람이었어.";
        }
        if (nearest->trust < -20)
        {
            conversation += L" 지금은 당신에게 중요한 물자를 맡기기 어렵습니다.";
        }
        if (nearest == VillageChief(nearest->homeVillage))
        {
            if (nearest->homeVillage > 0)
            {
                conversation = nearest->GetName() + L": 마을 살림과 금고를 맡고 있어요.";
            }
            conversation += L" " + VillagePlanText(nearest->homeVillage);
        }
        else if (nearest->courier || nearest->homeVillage > 0)
        {
            for (auto it = world.news.rbegin(); it != world.news.rend(); ++it)
            {
                if (nearest->knownNews.count(it->id))
                {
                    conversation += L" 들은 소식: " + it->title;
                    break;
                }
            }
        }
        ClearInput();
        world.memories.insert("DIALOGUE_" + talkingTo.substr(4) + "_ASK_TROUBLE");
        return true;
    }

    void FirstLevel::WorldChoice(int choice)
    {
        auto* npc = ResidentById(talkingTo);
        if (!npc || npc->health <= 0 || Distance(npc->GetPosition(), player.GetPosition()) > 3)
        {
            talkingTo.clear();
            return;
        }
        GameAudio().Play("dialogue_next");
        auto& village = world.villages[npc->homeVillage];
        int& supplyFood = npc->homeVillage == 0 ? world.food : village.food;
        int& supplyMedicine = npc->homeVillage == 0 ? world.medicine : village.medicine;
        if (choice == 4)
        {
            talkingTo.clear();
            return;
        }
        world.memories.insert("DIALOGUE_" + npc->storyId.substr(4) + "_CHOICE_" + std::to_string(choice));
        if (choice == 1)
        {
            if ((npc->storyId == "NPC_YENA" || npc->storyId == "NPC_SAHA") &&
                world.events["EVENT_HERB_PATH"] == "active")
            {
                if (!world.promised)
                {
                    GameAudio().Play("quest_accept");
                }
                world.promised = true;
                RecordWorld("HERB_PROMISE",
                            L"약초 길을 확인하기로 약속했습니다. 숲길의 표식에서 E로 채집하세요.");
            }
            else
            {
                Notify(conversation);
            }
        }
        if (choice == 2)
        {
            if (npc->job == Profession::Merchant)
            {
                if (npc->trust < -30)
                {
                    Notify(L"상인이 거래를 거절했습니다. 관계와 손해를 회복해야 합니다.");
                }
                else
                {
                    OpenShop(*npc);
                }
            }
            else if (npc->job == Profession::Healer)
            {
                if (health < progress.MaxHealth() && supplyMedicine > 0)
                {
                    --supplyMedicine;
                    health = progress.MaxHealth();
                    Notify(npc->GetName() + L"의 응급 치료를 받았습니다.");
                }
                else
                {
                    Notify(L"치료가 필요하지 않거나 치료 물자가 없습니다. 야영지에서도 회복할 수 있습니다.");
                }
            }
            else if (npc->storyId == "NPC_LEON" || npc->storyId == "NPC_SAHA")
            {
                std::string evidence =
                    npc->storyId == "NPC_LEON" ? "evidence_residue" : "evidence_old_marker";
                std::string shared =
                    npc->storyId == "NPC_LEON" ? "evidence_shared_with_leon" : "evidence_shared_with_saha";
                if (!world.memories.count(evidence))
                {
                    Notify(L"전달할 직접 관측이 없습니다. 표식이나 잔해를 살펴보세요.");
                }
                else if (!world.memories.count(shared))
                {
                    npc->trust += 10;
                    world.memories.insert(shared);
                    RecordWorld("HUNT_RETURN_REPORT",
                                L"직접 관측한 범위만 전달했습니다. 원인은 여전히 미확정입니다.");
                }
            }
            else
            {
                Notify(L"지금 맡은 일을 계속하겠습니다. 도움이 필요하면 다시 이야기하죠.");
            }
        }
        if (choice == 3)
        {
            if (npc->job == Profession::Merchant && world.herbs > 0 && npc->wealth >= 5)
            {
                --world.herbs;
                npc->wealth -= 5;
                progress.coins += 5;
                supplyMedicine = Clamp(supplyMedicine + 2);
                Notify(L"약초 한 묶음을 금화 5개에 팔았습니다.");
            }
            else if (npc->job == Profession::Healer && npc->storyId != "NPC_YENA" && world.herbs > 0)
            {
                --world.herbs;
                supplyMedicine = Clamp(supplyMedicine + 12);
                npc->trust += 4;
                Notify(L"이 마을의 진료소에 약초를 전달했습니다.");
            }
            else if (npc->storyId == "NPC_YENA" && world.herbs > 0)
            {
                --world.herbs;
                supplyMedicine = Clamp(supplyMedicine + 12);
                if (!world.memories.count("herbs_delivered"))
                {
                    autoSavePending = true;
                    GameAudio().Play("quest_complete");
                    npc->trust += 12;
                    npc->affinity += 8;
                }
                world.memories.insert("herbs_delivered");
                world.promiseSettled = true;
                world.events["EVENT_HERB_PATH"] = "player_resolved";
                RecordWorld("HERBS_DELIVERED",
                            L"약초를 전달했습니다. 환자는 안정을 찾지만 숲의 원인이 밝혀진 것은 아닙니다.");
            }
            else if (npc->storyId == "NPC_MIRA" && progress.coins >= 10)
            {
                progress.coins -= 10;
                npc->wealth += 10;
                supplyFood = Clamp(supplyFood + 10);
                world.morale = Clamp(world.morale + 3);
                if (world.festivalStatus == "cancelled")
                {
                    world.festivalStatus = "postponed";
                    world.festivalDeadline = world.elapsed + 180;
                }
                RecordWorld(
                    "FESTIVAL_SUPPLY",
                    L"마을 보급에 금화 10개를 보탰습니다. 축제는 날짜와 안전·보급에 따라 결정됩니다.");
            }
            else if (npc->storyId == "NPC_SAHA" && world.memories.count("evidence_shared_with_leon") &&
                     world.memories.count("evidence_shared_with_saha") && npc->trust >= 0)
            {
                auto* leon = ResidentById("NPC_LEON");
                if (leon && leon->health > 0 && leon->trust >= 0)
                {
                    if (world.pathAccess != "community_rules")
                    {
                        autoSavePending = true;
                        GameAudio().Play("quest_complete");
                    }
                    world.pathAccess = "community_rules";
                    world.tension = (std::min)(world.tension, 40);
                    world.events["EVENT_HERB_PATH"] = "player_resolved";
                    RecordWorld(
                        "JOINT_MARKERS",
                        L"관측을 공유한 두 사람이 공동 표식을 받아들였습니다. 모든 갈등이 사라진 것은 아닙니다.");
                }
                else
                {
                    Notify(L"레온의 동의를 얻을 수 없어 공동 관리를 정하지 못했습니다.");
                }
            }
            else
            {
                GameAudio().Play("ui_error");
                Notify(L"필요한 약초·금화·공유 관측 또는 상대의 동의가 부족합니다.");
            }
        }
    }

    void FirstLevel::DrawWorldActor(TutorialRenderer& renderer, int kind, int index, Vec2 p)
    {
        if (kind == 7)
        {
            const auto& npc = residents[index];
            static const CharacterAppearance roles[] = {CharacterAppearance::Mira,
                                                        CharacterAppearance::Leon,
                                                        CharacterAppearance::Hunter,
                                                        CharacterAppearance::Yena,
                                                        CharacterAppearance::Trader,
                                                        CharacterAppearance::Nari,
                                                        CharacterAppearance::Oren,
                                                        CharacterAppearance::Raider};
            CharacterAppearance appearance = roles[static_cast<int>(npc.job)];
            if (npc.storyId == "NPC_MIRA")
            {
                appearance = CharacterAppearance::Mira;
            }
            else if (npc.storyId == "NPC_LEON")
            {
                appearance = CharacterAppearance::Leon;
            }
            else if (npc.storyId == "NPC_SAHA")
            {
                appearance = CharacterAppearance::Saha;
            }
            else if (npc.storyId == "NPC_YENA")
            {
                appearance = CharacterAppearance::Yena;
            }
            else if (npc.storyId == "NPC_DORAN")
            {
                appearance = CharacterAppearance::Doran;
            }
            else if (npc.storyId == "NPC_NARI")
            {
                appearance = CharacterAppearance::Nari;
            }
            else if (npc.storyId == "NPC_OREN")
            {
                appearance = CharacterAppearance::Oren;
            }
            float angle = std::atan2((npc.heading.x + npc.heading.y) * .5f, npc.heading.x - npc.heading.y);
            int direction = (int(std::floor(angle * 4 / 3.14159265f + .5f)) + 8) % 8;
            float phase = npc.job == Profession::Child ? -1 : npc.attack.Phase();
            if (!worldSet.NpcMesh(npc.GetId()))
            {
                renderer.Character(p,
                                   0xb68e60,
                                   direction,
                                   npc.walking ? int(npc.walkCycle) % 8 : 0,
                                   1,
                                   appearance,
                                   phase,
                                   npc.reaction.FlashStrength());
            }
            renderer.TransparentEffect(true);
            bool weaponClip = worldSet.NpcWeaponAttack(npc.GetId());
            float bowRelease = weaponClip ? .64f : .5f;
            float daggerStrike = weaponClip ? .5f : .4f;
            if (npc.attack.weapon == AttackWeapon::Bow && phase >= bowRelease && phase < bowRelease + .15f)
            {
                Vec2 from = p + Vec2(0, -36), to = Project(npc.attackAim, 32);
                float travel = (phase - bowRelease) / .15f;
                Vec2 head = from + (to - from) * travel;
                Vec2 delta = to - from;
                float length = std::sqrt(delta.x * delta.x + delta.y * delta.y);
                if (length > .001f)
                {
                    Vec2 direction = delta * (1 / length);
                    Vec2 tail = head - direction * 15;
                    renderer.Line(tail, head, 2, Color(0xe6d5aa));
                    renderer.Line(head - direction * 4 + Vec2(-direction.y, direction.x) * 3,
                                  head,
                                  1,
                                  Color(0xe4eddf));
                }
            }
            else if (npc.attack.weapon == AttackWeapon::Dagger && npc.job != Profession::Raider &&
                     phase >= .2f && phase < daggerStrike + .05f) // a villager's thrown stone
            {
                Vec2 from = p + Vec2(0, -44), to = Project(npc.attackAim, 36);
                float travel = (std::min)(1.f, (phase - .2f) / (daggerStrike - .2f));
                Vec2 stone = from + (to - from) * travel - Vec2(0, std::sin(travel * 3.14159f) * 14);
                renderer.Ellipse(stone, 4, 4, Color(0x3a3a38));
                renderer.Ellipse(stone, 3, 3, Color(0xb4b0a4));
            }
            else if (npc.attack.weapon == AttackWeapon::Dagger && npc.job == Profession::Raider &&
                     phase >= daggerStrike && phase < daggerStrike + .3f)
            {
                EffectQuad(renderer,
                           p + Vec2(std::cos(angle) * 23, -30 + std::sin(angle) * 16),
                           {30, 18},
                           8,
                           Color(0xdabed0, .7f),
                           angle);
            }
            renderer.TransparentEffect(false);
            if (legacyRendering && npc.health > 0)
            {
                renderer.Rect(p.x - 20,
                              p.y - 80,
                              40.f * npc.health / ResidentHealthLimit(npc),
                              3,
                              Color(0x91c994));
            }
        }
        else if (kind == 8)
        {
            int villageIndex = NearestVillage(villageBuildings[index].GetPosition());
            if (!worldSet.HousePlaced(index))
            {
                renderer.Model(ModelKind::Shelter,
                               p,
                               {1.5f, 1.3f},
                               Color(VillageDefinitions()[villageIndex].tint));
                renderer.Rect(p.x - 32, p.y - 61, 64, 7, Color(0xc7a568));
            }
            if (villageIndex == 0 && world.festivalStatus.find("held_") == 0)
            {
                std::vector<Vec2> lanternOffsets;
                if (worldSet.LanternOffsets(index, lanternOffsets))
                {
                    for (Vec2 offset : lanternOffsets)
                    {
                        EffectQuad(renderer, p + offset, {10, 14}, 7, Color(0xffce87));
                    }
                    return;
                }
                if (worldSet.HousePlaced(index))
                {
                    p.y -= worldSet.RoofHeight(size_t(index)) * 47.76505f - 86;
                }
                renderer.Line(p + Vec2(-50, -86), p + Vec2(50, -86), 2, Color(0xd9be86));
                for (int lantern = -1; lantern <= 1; ++lantern)
                {
                    Vec2 centre = p + Vec2(float(lantern * 36), -78);
                    renderer.Ellipse(centre, 7, 10, Color(0xffd591), 12);
                    EffectQuad(renderer, centre, {10, 14}, 7, Color(0xffce87));
                }
            }
        }
        else if (kind == 9)
        {
            if (!worldSet.Enabled(WorldSet::Markers))
            {
                renderer.Model(ModelKind::Rock, p);
            }
            unsigned tint = world.pathAccess == "closed_temporarily" ? 0xc26e66
                            : world.pathAccess == "community_rules"  ? 0xe9d090
                                                                     : 0x87cbb7;
            EffectQuad(renderer,
                       p + (worldSet.Enabled(WorldSet::Markers) ? worldSet.GlowOffset(WorldSet::Herb)
                                                                : Vec2(0, -30)),
                       {20, 30},
                       9,
                       Color(tint));
        }
        else
        {
            if (!worldSet.Enabled(WorldSet::Markers))
            {
                renderer.Model(ModelKind::Rock, p, {1.7f, 1.7f});
            }
            EffectQuad(renderer,
                       p + (worldSet.Enabled(WorldSet::Markers) ? worldSet.GlowOffset(WorldSet::Relic)
                                                                : Vec2(0, -40)),
                       {38, 60},
                       7,
                       Color(0x99b9ff));
        }
    }

    void FirstLevel::WorldInterface(TutorialRenderer& renderer)
    {
        if (!sessionActive || Paused())
        {
            return;
        }
        // Full-screen panels (inventory, stats) cover the world, so the status bar stays hidden under them.
        if (screen != Screen::Play)
        {
            return;
        }
        DrawWorldStatus(renderer);
        auto* npc = ResidentById(talkingTo);
        if (npc && npc->health > 0)
        {
            DrawDialogue(renderer, *npc);
        }
        if (world.journalOpen)
        {
            DrawJournal(renderer);
        }
    }
} // namespace tutorial
