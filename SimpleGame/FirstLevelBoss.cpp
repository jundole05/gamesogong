#include "stdafx.h"
#include "FirstLevel.h"
#include "GameAudio.h"
#include "MonsterGrowth.h"
#include "PerformanceProfiler.h"
#include <algorithm>
#include <cmath>

// Field bosses: one at a time appears somewhere in the wild, is announced and marked on the map, and
// leaves again if nobody defeats it. The boss is an Enemy at the end of `enemies`; what must survive a
// save (kind, place, health, time left) is mirrored in world. Also the daily growth of all monsters.
namespace tutorial
{
    namespace
    {
        constexpr float BossStaySeconds = 360;
        constexpr float BossSightRange = 13;    // pursues the hero from here
        constexpr float BossBarRange = 24;      // its health bar is on screen from here
        constexpr float BossForgetRange = 30;   // heals when the hero is further away
        constexpr float BossEnrage = .35f;      // attacks faster below this share of its health
        constexpr float BossVillageMargin = 26; // keeps away from village centres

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

    FirstLevel::Enemy* FirstLevel::Boss()
    {
        return !enemies.empty() && IsBoss(enemies.back().kind) ? &enemies.back() : nullptr;
    }

    const FirstLevel::Enemy* FirstLevel::Boss() const
    {
        return !enemies.empty() && IsBoss(enemies.back().kind) ? &enemies.back() : nullptr;
    }

    void FirstLevel::SetEnemyStrength(Enemy& enemy) const
    {
        int growth = MonsterGrowth(world.day, progress.level);
        enemy.level = MonsterLevel(enemy.kind, progress.level, growth);
        enemy.maxHealth = MonsterHealth(enemy.kind, enemy.level);
        enemy.health = enemy.maxHealth;
        enemy.speed = MonsterSpeed(enemy.kind, growth);
        enemy.size = MonsterSize(enemy.kind, growth);
    }

    void FirstLevel::UpdateMonsterGrowth()
    {
        int growth = MonsterGrowth(world.day, progress.level);
        if (growth <= world.monsterGrowth)
        {
            return;
        }
        world.monsterGrowth = growth;
        for (auto& enemy : enemies)
        {
            // Monsters that are fighting keep their strength until they next appear.
            if (!IsBoss(enemy.kind) && enemy.health == enemy.maxHealth &&
                Distance(enemy.GetPosition(), player.GetPosition()) > 12)
            {
                SetEnemyStrength(enemy);
            }
        }
        std::wstring message =
            L"세월과 함께 몬스터들이 자라났습니다. (성장 " + std::to_wstring(growth) + L"단계)";
        RecordWorld("MONSTERS_GROW", message, -1);
        Notify(message);
        PerformanceProfiler::Get().WorldEvent(
            "{\"event\":\"monster_growth\",\"step\":" + std::to_string(growth) +
            ",\"world_day\":" + std::to_string(world.day) + "}");
    }

    void FirstLevel::AddBoss(int kind, Vec2 position)
    {
        RemoveBoss();
        Enemy boss;
        boss.kind = kind;
        boss.home = boss.firstSpawn = position;
        boss.hasSpawned = true;
        boss.SetPosition(position);
        boss.SetName(MonsterName(kind));
        boss.SetRenderHalfExtent({190, 190});
        SetEnemyStrength(boss);
        boss.cooldown = 2;
        enemies.push_back(boss);
    }

    void FirstLevel::RemoveBoss()
    {
        if (Boss())
        {
            enemies.pop_back();
        }
    }

    bool FirstLevel::StartBoss(bool nearby)
    {
        if (world.bossKind >= 0 || Boss())
        {
            return false;
        }
        const auto& cells = map.SpawnCells();
        const float nearest = nearby ? 9.f : 40.f, farthest = nearby ? 18.f : 120.f;
        Vec2 spot;
        int bestRoom = 0;
        for (int attempt = 0, found = 0; attempt < 4000 && found < 24 && !cells.empty(); ++attempt)
        {
            Vec2 cell = cells[random() % cells.size()];
            float distance = Distance(cell, player.GetPosition());
            if (distance < nearest || distance > farthest || VillageAt(cell, BossVillageMargin) >= 0)
            {
                continue;
            }
            int room = 1; // the fight needs open ground
            for (int y = -5; y <= 5; ++y)
            {
                for (int x = -5; x <= 5; ++x)
                {
                    room += map.CanStand(cell + Vec2(float(x), float(y)));
                }
            }
            ++found;
            if (room > bestRoom)
            {
                bestRoom = room;
                spot = cell;
            }
        }
        if (bestRoom == 0)
        {
            return false;
        }
        world.bossKind = MonsterKinds + world.bossesSeen % (EnemyKinds - MonsterKinds);
        ++world.bossesSeen;
        world.bossUntil = world.elapsed + BossStaySeconds;
        AddBoss(world.bossKind, spot);
        const Enemy& boss = *Boss();
        world.bossHealth = boss.health;
        world.bossX = spot.x;
        world.bossY = spot.y;
        std::wstring message = L"레벨 " + std::to_wstring(boss.level) + L" " +
                               WithParticle(MonsterName(world.bossKind), L"이 ", L"가 ") + PlaceName(spot) +
                               L"에 나타났습니다!";
        RecordWorld("FIELD_BOSS_APPEARED", message, -1);
        Notify(message + L" 6분 안에 쓰러뜨리면 큰 보상을 얻습니다. 지도에서 위치를 확인하세요.");
        GameAudio().Play("level_up");
        PerformanceProfiler::Get().WorldEvent(
            "{\"event\":\"field_boss_start\",\"kind\":" + std::to_string(world.bossKind) +
            ",\"level\":" + std::to_string(boss.level) + ",\"health\":" + std::to_string(boss.health) + "}");
        return true;
    }

    void FirstLevel::EndBoss(const char* result)
    {
        PerformanceProfiler::Get().WorldEvent(
            "{\"event\":\"field_boss_end\",\"kind\":" + std::to_string(world.bossKind) + ",\"result\":\"" +
            result + "\"}");
        world.bossKind = -1;
        world.bossHealth = 0;
        world.nextBoss = world.elapsed + 420 + float(random() % 180);
    }

    void FirstLevel::UpdateBoss()
    {
        Enemy* boss = Boss();
        if (world.bossKind < 0)
        {
            if (boss && boss->deathElapsed >= MonsterDeathSeconds)
            {
                RemoveBoss();
            }
            if (world.elapsed > world.nextBoss + 600) // an older save, or a long jump in time
            {
                world.nextBoss = world.elapsed + 60;
            }
            if (world.elapsed >= world.nextBoss && !Boss() && !StartBoss(false))
            {
                world.nextBoss = world.elapsed + 20;
            }
            return;
        }
        if (!boss) // a loaded game: put the boss back where it stood
        {
            Vec2 spot(world.bossX, world.bossY);
            if (!map.CanStand(spot))
            {
                EndBoss("lost");
                return;
            }
            AddBoss(world.bossKind, spot);
            boss = Boss();
            boss->health = (std::max)(1, (std::min)(boss->maxHealth, world.bossHealth));
        }
        world.bossX = boss->GetPosition().x;
        world.bossY = boss->GetPosition().y;
        world.bossHealth = boss->health;

        float distance = Distance(boss->GetPosition(), player.GetPosition());
        if (world.elapsed < world.bossUntil || (recentCombat > 0 && distance < BossBarRange))
        {
            return;
        }
        int nearest = NearestVillage(boss->GetPosition());
        auto& village = world.villages[nearest];
        village.safety = Clamp(village.safety - 5);
        village.tension = Clamp(village.tension + 5);
        SyncStoryVillage(false);
        std::wstring message = WithParticle(boss->GetName(), L"이", L"가") + L" 자취를 감췄습니다. " +
                               VillageDefinitions()[nearest].name + L" 주민들이 불안해합니다.";
        RecordWorld("FIELD_BOSS_LEFT", message, nearest);
        Notify(message);
        AddHitFx("defeat_smoke", boss->GetPosition(), .5f);
        EndBoss("left");
        RemoveBoss();
    }

    // Called by Defeat for the boss, after the ordinary experience and coins.
    void FirstLevel::BossDefeated(const Enemy& enemy)
    {
        const int tier = 2 + enemy.level / 4;
        Vec2 at = enemy.GetPosition();
        auto drop = [&](Vec2 offset, ItemKind kind, int value)
        {
            Vec2 spot = at + offset;
            loot.push_back({map.CanStand(spot) ? spot : at, kind, value, 600});
        };
        drop({1, 0}, ItemKind::Weapon, tier);
        drop({-1, 0}, ItemKind::Armor, tier);
        drop({.8f, -1}, ItemKind::Potion, 1);
        drop({-.8f, -1}, ItemKind::Potion, 1);
        // Always one of the boss's own legendary pieces, first the one the player does not have yet.
        const int legend = enemy.kind - MonsterKinds;
        const bool hasWeapon = progress.OwnsLegend(ItemKind::Weapon, legend);
        const bool hasArmor = progress.OwnsLegend(ItemKind::Armor, legend);
        const bool weapon = hasWeapon == hasArmor ? random() % 2 == 0 : !hasWeapon;
        drop({0, 1}, weapon ? ItemKind::Weapon : ItemKind::Armor, Loot::LegendValue + legend);
        const std::wstring prize = loot.back().equipment.Name();

        int nearest = NearestVillage(at);
        auto& village = world.villages[nearest];
        village.safety = Clamp(village.safety + 8);
        village.morale = Clamp(village.morale + 8);
        for (auto& npc : residents)
        {
            if (npc.homeVillage == nearest && npc.health > 0 && npc.job != Profession::Raider)
            {
                npc.trust = (std::min)(100, npc.trust + 5);
            }
        }
        world.reputationArkhel = (std::min)(100, world.reputationArkhel + 3);
        world.reputationVarka = (std::min)(100, world.reputationVarka + 3);
        SyncStoryVillage(false);
        ++world.bossesDefeated;
        EndBoss("defeated");
        autoSavePending = true;
        ShakeCamera(6, .35f);
        for (int i = 0; i < 6; ++i)
        {
            float angle = i * 1.0472f;
            AddHitFx("defeat_dust", at + Vec2(std::cos(angle), std::sin(angle)) * 1.6f, .28f);
        }
        std::wstring message = WithParticle(enemy.GetName(), L"을", L"를") + L" 쓰러뜨렸습니다! " +
                               VillageDefinitions()[nearest].name + L"이(가) 안도합니다.";
        RecordWorld("FIELD_BOSS_DEFEATED", message, nearest);
        Notify(message + L" " + WithParticle(prize, L"을", L"를") + L" 떨어뜨렸습니다. E로 주우세요.");
    }

    // Ordinary monsters of the boss's family are drawn from far away to its side.
    void FirstLevel::BossSummon(Enemy& boss)
    {
        int called = 0;
        for (auto& minion : enemies)
        {
            if (called == 3)
            {
                break;
            }
            if (minion.kind != boss.kind - MonsterKinds || minion.health <= 0 ||
                Distance(minion.GetPosition(), player.GetPosition()) < 30)
            {
                continue;
            }
            for (int attempt = 0; attempt < 20; ++attempt)
            {
                float angle = float(random() % 628) * .01f;
                Vec2 spot = boss.GetPosition() + Vec2(std::cos(angle), std::sin(angle)) * 2.6f;
                if (!map.CanStand(spot) || !ClearLine(boss.GetPosition(), spot))
                {
                    continue;
                }
                minion.SetPosition(spot);
                minion.home = spot;
                minion.cooldown = 1.2f;
                minion.windup = 0;
                SetEnemyStrength(minion);
                AddHitFx("defeat_smoke", spot, .4f);
                ++called;
                break;
            }
        }
        if (called > 0)
        {
            PlayWorldSound("enemy_defeat", boss.GetPosition());
            Notify(WithParticle(boss.GetName(), L"이", L"가") + L" 부하들을 불러냈습니다!");
        }
    }

    void FirstLevel::BossHitPlayer(const Enemy& boss, BossAttack attack)
    {
        if (loadGrace > 0 || health <= 0 || !player.IsActive() || VillageAt(player.GetPosition()) >= 0)
        {
            return;
        }
        if (invulnerable > 0)
        {
            if (dodgeProtection > 0)
            {
                AddDamageNumber(player, DamageKind::Dodge, 0, 87);
            }
            return;
        }
        int damage = progress.DamageTaken(BossDamage(boss.kind, boss.level, attack) - progress.Defense());
        damage = (std::min)(damage, health);
        health -= damage;
        PlayerTookHit(boss.GetPosition());
        GameAudio().Play("player_hurt");
        ShakeCamera(4, .16f);
        recentCombat = 4.f;
        invulnerable = .7f;
        AddDamageNumber(player, DamageKind::Player, damage, 87);
    }

    void FirstLevel::UpdateBossAttack(Enemy& boss, float dt)
    {
        boss.cooldown = (std::max)(0.f, boss.cooldown - dt);
        const bool enraged = boss.health < boss.maxHealth * BossEnrage;
        const float distance = Distance(boss.GetPosition(), player.GetPosition());

        if (boss.charge > 0) // rushing along the line that was marked
        {
            boss.charge -= dt;
            Vec2 before = boss.GetPosition();
            Vec2 next = map.Move(before, boss.chargeDirection * (BossChargeSpeed * dt));
            if (VillageAt(next) < 0)
            {
                boss.SetPosition(next);
            }
            if (!boss.chargeHit && Distance(boss.GetPosition(), player.GetPosition()) < BossChargeWidth)
            {
                boss.chargeHit = true;
                BossHitPlayer(boss, BossAttack::Charge);
            }
            if (Distance(before, boss.GetPosition()) < BossChargeSpeed * dt * .3f) // ran into something
            {
                boss.charge = 0;
                AddHitFx("defeat_dust", boss.GetPosition(), .28f);
                boss.cooldown += .6f;
            }
            return;
        }
        if (boss.windup > 0)
        {
            boss.windup -= dt;
            if (boss.windup > 0)
            {
                return;
            }
            boss.windup = 0;
            boss.cooldown = enraged ? .7f : 1.3f;
            if (boss.attack == BossAttack::Charge)
            {
                Vec2 line = boss.aim - boss.GetPosition();
                float length = (std::max)(.01f, Distance(boss.aim, boss.GetPosition()));
                boss.chargeDirection = line * (1 / length);
                boss.charge = length / BossChargeSpeed;
                boss.chargeHit = false;
                PlayWorldSound("sword_swing", boss.GetPosition());
                return;
            }
            const bool slam = boss.attack == BossAttack::Slam;
            if (slam)
            {
                PlayWorldSound("hit_armour", boss.GetPosition());
                if (distance < BossBarRange)
                {
                    ShakeCamera(5, .22f);
                }
                for (int i = 0; i < 8; ++i)
                {
                    float angle = i * .7854f;
                    AddHitFx("defeat_dust",
                             boss.aim + Vec2(std::cos(angle), std::sin(angle)) * (BossSlamRadius * .75f),
                             .2f);
                }
            }
            if (Distance(player.GetPosition(), boss.aim) < (slam ? BossSlamRadius : BossBiteRadius) &&
                ClearLine(boss.GetPosition(), player.GetPosition()))
            {
                BossHitPlayer(boss, boss.attack);
            }
            return;
        }

        if (health <= 0 || !player.IsActive() || distance > BossForgetRange)
        {
            boss.heal += dt * boss.maxHealth * .03f; // the fight starts over for a hero who fled
            int healed = int(boss.heal);
            boss.heal -= healed;
            boss.health = (std::min)(boss.maxHealth, boss.health + healed);
            if (boss.health == boss.maxHealth)
            {
                boss.summons = 0;
            }
            return;
        }
        if (loadGrace > 0 || VillageAt(player.GetPosition()) >= 0 || distance > BossSightRange)
        {
            return;
        }
        if (boss.health < boss.maxHealth * (boss.summons == 0 ? .65f : .3f) && boss.summons < 2)
        {
            ++boss.summons;
            BossSummon(boss);
            boss.cooldown = (std::max)(boss.cooldown, .8f);
            return;
        }
        const bool clear = ClearLine(boss.GetPosition(), player.GetPosition());
        if (boss.cooldown <= 0 && clear)
        {
            // The slime king slams, the shadow lord charges, the ember horn does both.
            const int family = boss.kind - MonsterKinds, roll = int(random() % 100);
            const int slamChance = family == 0 ? 55 : family == 1 ? 15 : 35;
            const int chargeChance = family == 0 ? 25 : family == 1 ? 75 : 55;
            bool attacking = false;
            if (distance < 3.2f)
            {
                boss.attack = roll < slamChance ? BossAttack::Slam : BossAttack::Bite;
                boss.aim = boss.attack == BossAttack::Slam ? boss.GetPosition() : player.GetPosition();
                attacking = true;
            }
            else if (distance > 4.5f && distance < 11)
            {
                attacking = roll < chargeChance;
                boss.attack = BossAttack::Charge;
                Vec2 line = player.GetPosition() - boss.GetPosition();
                boss.aim = boss.GetPosition() + line * ((distance + 2.5f) / distance);
                boss.cooldown = attacking ? 0 : .8f; // closes in before trying again
            }
            if (attacking)
            {
                boss.windupTotal = BossWindup(boss.attack) * (enraged ? .85f : 1.f);
                boss.windup = boss.windupTotal;
                return;
            }
        }
        if (distance > 2.1f || !clear)
        {
            ChasePlayer(boss, boss.speed * (enraged ? 1.25f : 1.f), dt);
        }
    }

    // The place an attack will hit, filling up until it lands.
    void FirstLevel::DrawEnemyWarning(TutorialRenderer& renderer, const Enemy& enemy) const
    {
        const float fill = 1 - enemy.windup / enemy.windupTotal;
        // One tile on the ground is 55 x 27.5 canvas units in every direction.
        const Vec2 tile(55.2f, 27.6f);
        if (!IsBoss(enemy.kind) || enemy.attack != BossAttack::Charge)
        {
            const bool slam = IsBoss(enemy.kind) && enemy.attack == BossAttack::Slam;
            float radius = !IsBoss(enemy.kind) ? 1.232f : slam ? BossSlamRadius : BossBiteRadius;
            Vec2 p = Project(enemy.aim);
            renderer.Ellipse(p, tile.x * radius, tile.y * radius, Color(0xed7869, .22f), slam ? 40 : 24);
            renderer.Ellipse(p,
                             tile.x * radius * fill,
                             tile.y * radius * fill,
                             Color(0xffab7a, .4f),
                             slam ? 40 : 24);
            return;
        }
        // A charge: a lane of circles so its width is right in every direction of the slanted view.
        Vec2 from = enemy.GetPosition(), line = enemy.aim - from;
        const int steps = (std::max)(2, int(Distance(enemy.aim, from) / 1.1f));
        for (int i = 0; i <= steps; ++i)
        {
            float t = float(i) / steps;
            renderer.Ellipse(Project(from + line * t),
                             tile.x * BossChargeWidth * .8f,
                             tile.y * BossChargeWidth * .8f,
                             t <= fill ? Color(0xffab7a, .3f) : Color(0xed7869, .16f));
        }
    }

    void FirstLevel::DrawBossBar(TutorialRenderer& renderer)
    {
        const Enemy* boss = Boss();
        if (!boss || boss->health <= 0 || Distance(boss->GetPosition(), player.GetPosition()) > BossBarRange)
        {
            return;
        }
        const float x = 400, y = 120, w = 500, h = 50; // below the world status
        if (!renderer.NineSlice("Resources/UI/Dialogue_v001/tracker_frame_v001.png", x, y, w, h, 20))
        {
            renderer.Rect(x, y, w, h, Color(0x0d1318, .9f));
        }
        const bool enraged = boss->health < boss->maxHealth * BossEnrage;
        renderer.Text(x + 18,
                      y + 7,
                      boss->GetName() + L"  레벨 " + std::to_wstring(boss->level) +
                          (enraged ? L"  격노" : L""),
                      15,
                      Color(enraged ? 0xff9a6a : 0xf1d39c));
        int left = (std::max)(0, int(world.bossUntil - world.elapsed));
        std::wstring status = std::to_wstring(boss->health) + L" / " + std::to_wstring(boss->maxHealth) +
                              (left > 0 && left < 60 ? L"   " + std::to_wstring(left) + L"초 뒤 떠남" : L"");
        renderer.TextFit(x + w - 238, y + 8, 220, 18, status, 13, Color(0xd8d2c2), true);
        renderer.Rect(x + 17, y + 29, w - 34, 12, Color(0x05080b, .9f));
        renderer.Rect(x + 18,
                      y + 30,
                      (w - 36) * boss->health / boss->maxHealth,
                      10,
                      Color(enraged ? 0xe2583a : 0xb8404c));
    }
} // namespace tutorial
