#pragma once
#include <algorithm>
#include <string>

// Monster strength rules. Kinds 0-2 are the ordinary monsters, 3-5 the field bosses of the same families.
namespace tutorial
{
    constexpr int MonsterKinds = 3, EnemyKinds = 6;
    constexpr int GrowthDays = 4, GrowthMax = 12; // one step every four world days

    inline bool IsBoss(int kind)
    {
        return kind >= MonsterKinds;
    }

    // Monsters grow with the days, but never run far ahead of a hero who levels slowly.
    inline int MonsterGrowth(int day, int playerLevel)
    {
        int byTime = (std::max)(0, day - 1) / GrowthDays;
        return (std::min)({byTime, 2 + playerLevel / 2, GrowthMax});
    }

    inline int MonsterLevel(int kind, int playerLevel, int growth)
    {
        return IsBoss(kind) ? playerLevel + 1 + growth : (std::max)(1, playerLevel - 1 + kind) + growth;
    }

    inline int MonsterHealth(int kind, int level)
    {
        return IsBoss(kind) ? (34 + level * 8) * 14 : 34 + level * 8 + kind * 10;
    }

    inline int MonsterDamage(int kind, int level) // before the hero's defence
    {
        return 10 + level * 2 + (kind % MonsterKinds) * 3;
    }

    inline float MonsterSpeed(int kind, int growth)
    {
        return IsBoss(kind) ? 2.4f : 1.5f + kind * .23f + growth * .03f;
    }

    inline float MonsterSize(int kind, int growth)
    {
        return IsBoss(kind) ? 1 : 1 + growth * .02f;
    }

    inline int MonsterExperience(int kind, int level)
    {
        return IsBoss(kind) ? (20 + level * 5) * 6 : 20 + level * 5 + kind * 5;
    }

    inline int MonsterCoins(int kind, int level)
    {
        return IsBoss(kind) ? 60 + level * 12 : 4 + level * 2;
    }

    inline const wchar_t* MonsterName(int kind)
    {
        static const wchar_t* names[] =
            {L"슬라임", L"그림자 짐승", L"큰 그림자", L"슬라임 왕", L"그림자 군주", L"잿불 뿔왕"};
        return names[(std::max)(0, (std::min)(EnemyKinds - 1, kind))];
    }

    // Korean particle after a name: the first form follows a final consonant.
    inline std::wstring WithParticle(const std::wstring& name, const wchar_t* closed, const wchar_t* open)
    {
        unsigned last = name.empty() ? 0 : unsigned(name.back());
        bool consonant = last >= 0xAC00 && last <= 0xD7A3 && (last - 0xAC00) % 28 != 0;
        return name + (consonant ? closed : open);
    }

    // Boss attacks. The warning on the ground has exactly the size that hurts.
    enum class BossAttack
    {
        Bite,
        Slam,
        Charge
    };

    constexpr float BossBiteRadius = 1.6f, BossSlamRadius = 3.8f, BossChargeWidth = 1.3f;
    constexpr float BossChargeSpeed = 11;

    inline float BossWindup(BossAttack attack)
    {
        return attack == BossAttack::Slam ? 1.25f : attack == BossAttack::Charge ? 1.f : .72f;
    }

    inline int BossDamage(int kind, int level, BossAttack attack)
    {
        float power = attack == BossAttack::Slam ? 1.7f : attack == BossAttack::Charge ? 1.5f : 1.2f;
        return int(MonsterDamage(kind, level) * power);
    }
} // namespace tutorial
