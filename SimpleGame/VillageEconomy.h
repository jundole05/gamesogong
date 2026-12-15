#pragma once

#include "OpenWorldState.h"
#include <algorithm>
#include <string>

// Village economy rules without any game object, so they can be tuned and tested on their own.
namespace tutorial
{
    constexpr int VillageTechMaxLevel = 3;

    struct VillageTechDefinition
    {
        const wchar_t* name;
        const wchar_t* effect;
    };

    inline const std::array<VillageTechDefinition, VillageTechCount>& VillageTechs()
    {
        static const std::array<VillageTechDefinition, VillageTechCount> techs{{
            {L"농경", L"매일 식량이 늘어납니다"},
            {L"의술", L"매일 의약 물자가 늘고 물약이 싸집니다"},
            {L"대장", L"상점에 더 좋은 장비가 들어옵니다"},
            {L"교역", L"주민 수입이 늘고 장비가 싸집니다"},
            {L"방비", L"매일 안전이 오르고 긴장이 풀립니다"},
        }};
        return techs;
    }

    inline int TechLevel(const VillageState& village, VillageTech tech)
    {
        return village.techs[static_cast<int>(tech)];
    }

    // Coins to raise a technology from `level` to the next one.
    inline int VillageTechCost(int level)
    {
        static const int costs[VillageTechMaxLevel] = {120, 260, 450};
        return level >= 0 && level < VillageTechMaxLevel ? costs[level] : 0;
    }

    // What the village chief saves for: an urgent shortage first, then the least developed technology,
    // starting from the one the village is known for. Returns -1 when everything is finished.
    inline int VillageTechGoal(const VillageState& village, int index)
    {
        auto open = [&](VillageTech tech)
        {
            return TechLevel(village, tech) < VillageTechMaxLevel;
        };
        if (village.food < 30 && open(VillageTech::Farming))
        {
            return static_cast<int>(VillageTech::Farming);
        }
        if (village.medicine < 20 && open(VillageTech::Medicine))
        {
            return static_cast<int>(VillageTech::Medicine);
        }
        if ((village.safety < 40 || village.tension > 75) && open(VillageTech::Guard))
        {
            return static_cast<int>(VillageTech::Guard);
        }
        static const VillageTech speciality[] = {VillageTech::Trade,
                                                 VillageTech::Guard,
                                                 VillageTech::Farming,
                                                 VillageTech::Medicine,
                                                 VillageTech::Smithing};
        int first = static_cast<int>(speciality[index % 5]);
        int goal = -1;
        for (int i = 0; i < VillageTechCount; ++i)
        {
            int tech = (first + i) % VillageTechCount;
            if (village.techs[tech] < VillageTechMaxLevel &&
                (goal < 0 || village.techs[tech] < village.techs[goal]))
            {
                goal = tech;
            }
        }
        return goal;
    }

    // A living resident's earnings for one day, before tax.
    inline int DailyIncome(Profession job, bool shopkeeper, const VillageState& village)
    {
        int base = 0;
        switch (job)
        {
        case Profession::Merchant:
            base = shopkeeper ? 60 : 12; // the shopkeeper also pays couriers and hunters
            break;
        case Profession::Artisan:
            base = 12;
            break;
        case Profession::Mayor:
        case Profession::Hunter:
        case Profession::Healer:
        case Profession::Investigator:
            base = 9;
            break;
        default: // children and raiders earn nothing
            break;
        }
        int percent = 70 + village.morale / 2 + TechLevel(village, VillageTech::Trade) * 12;
        return base * percent / 100;
    }

    inline int DailyTax(int wealth, const VillageState& village)
    {
        return wealth > 0 ? (wealth * village.taxRate + 99) / 100 : 0;
    }

    // The part of a taxed price that belongs to the treasury.
    inline int SalesTax(int price, int taxRate)
    {
        return price * taxRate / (100 + taxRate);
    }

    // The chief lowers taxes for an unhappy or finished village and raises them when people can bear it.
    inline void AdjustTaxRate(VillageState& village, int goalCost)
    {
        if (village.morale < 35 || goalCost == 0) // nothing left to buy: ease off
        {
            village.taxRate = (std::max)(5, village.taxRate - 1);
        }
        else if (village.morale >= 65 && village.treasury < goalCost)
        {
            village.taxRate = (std::min)(15, village.taxRate + 1);
        }
    }

    // Residents buy better weapons as their village's smiths improve: tier 1 to 4.
    inline int WeaponTierLimit(const VillageState& village)
    {
        return 1 + TechLevel(village, VillageTech::Smithing);
    }

    inline int ResidentWeaponCost(int tier)
    {
        static const int costs[] = {0, 0, 30, 50, 80};
        return costs[(std::max)(0, (std::min)(4, tier))];
    }

    inline std::wstring ResidentWeaponName(Profession job, int tier)
    {
        if (job == Profession::Child)
        {
            return L"없음";
        }
        static const wchar_t* grades[] = {L"낡은 ", L"쇠 ", L"강철 ", L"명장의 "};
        static const wchar_t* slings[] = {L"돌팔매", L"가죽 투석구", L"쇠구슬 투석구", L"명장의 투석구"};
        int grade = (std::max)(1, (std::min)(4, tier)) - 1;
        if (job != Profession::Hunter && job != Profession::Raider)
        {
            return slings[grade];
        }
        return std::wstring(grades[grade]) + (job == Profession::Hunter ? L"화살과 활" : L"단검");
    }

    inline int ResidentMaxHealth(Profession job, int weaponTier, const VillageState& village)
    {
        if (job == Profession::Raider) // raiders live off their loot, not off the village's skills
        {
            return 100 + (weaponTier - 1) * 10;
        }
        return 100 + TechLevel(village, VillageTech::Medicine) * 10 +
               TechLevel(village, VillageTech::Guard) * 5;
    }

    // Against raiders and thieves in the village.
    inline int VillagerDamage(Profession job, int weaponTier, const VillageState& village)
    {
        return (job == Profession::Hunter ? 10 : 4) + (weaponTier - 1) +
               TechLevel(village, VillageTech::Guard);
    }

    inline int HunterDamage(int weaponTier) // against monsters
    {
        return 22 + (weaponTier - 1) * 6;
    }

    // How tempting a treasury is to raiders: guarded and safe villages are left alone for longer.
    inline int RaidAppeal(const VillageState& village)
    {
        return village.treasury - TechLevel(village, VillageTech::Guard) * 50 - village.safety / 2;
    }

    inline int RaidHaul(const VillageState& village, int percent)
    {
        return (std::min)(village.treasury, (std::max)(10, village.treasury * percent / 100));
    }

    inline int RaiderHaul(const VillageState& village) // each raider
    {
        return RaidHaul(village, 24 - TechLevel(village, VillageTech::Guard) * 4);
    }

    inline int PlayerHaul(const VillageState& village)
    {
        return RaidHaul(village, 45 - TechLevel(village, VillageTech::Guard) * 8);
    }

    inline void ApplyDailyTechEffects(VillageState& village)
    {
        auto add = [](int& value, int amount)
        {
            value = (std::max)(0, (std::min)(100, value + amount));
        };
        add(village.food, TechLevel(village, VillageTech::Farming) * 8);
        add(village.medicine, TechLevel(village, VillageTech::Medicine) * 4);
        add(village.safety, TechLevel(village, VillageTech::Guard) * 2);
        add(village.tension, -TechLevel(village, VillageTech::Guard) * 2);
        add(village.morale, village.taxRate >= 13 ? -1 : 0);
    }
} // namespace tutorial
