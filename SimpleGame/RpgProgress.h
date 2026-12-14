#pragma once

#include <algorithm>
#include <array>
#include <string>
#include <utility>

namespace tutorial
{
    enum class ItemKind
    {
        Coin,
        Potion,
        Weapon,
        Armor
    };

    struct EquipmentItem
    {
        static constexpr int Variants = 6, LegendVariants = 3, LegendTier = 5;

        ItemKind kind = ItemKind::Weapon;
        int tier = 0;
        int variant = 0;
        int attack = 0, defense = 0, strength = 0, vitality = 0, agility = 0;

        bool Empty() const
        {
            return tier == 0;
        }

        int Slot() const
        {
            return kind == ItemKind::Weapon ? 0 : 1;
        }

        // Pieces that only the field bosses drop; variant is the boss (0 slime king, 1 shadow, 2 ember).
        bool Legendary() const
        {
            return tier == LegendTier;
        }

        std::string IconKey() const
        {
            if (Empty())
            {
                return {};
            }
            const char* variants[] = {"guardian", "tracker", "vanguard", "breaker", "warden", "wanderer"};
            const char* legends[] = {"king", "shadow", "ember"};
            return std::string(kind == ItemKind::Weapon ? "weapon_" : "armor_") +
                   (Legendary() ? legends[(std::max)(0, (std::min)(LegendVariants - 1, variant))]
                                : variants[(std::max)(0, (std::min)(Variants - 1, variant))]) +
                   "_t" + std::to_string(tier);
        }

        unsigned BorderColor() const
        {
            const unsigned colors[] = {0x44525c, 0xb5b8ad, 0x65bf82, 0x679fe7, 0xb47be2, 0xf2913a};
            return colors[(std::min)(LegendTier, (std::max)(0, tier))];
        }

        const wchar_t* TypeName() const
        {
            const wchar_t* weapons[] = {L"검", L"곡도", L"대검", L"도끼", L"철퇴", L"월도"};
            const wchar_t* armors[] = {L"갑옷", L"가죽옷", L"사슬 갑옷", L"비늘 갑옷", L"중갑", L"외투"};
            const wchar_t* legendWeapons[] = {L"홀", L"월광검", L"쌍날 도끼"};
            const wchar_t* legendArmors[] = {L"대관 갑옷", L"밤안개 갑옷", L"용암 갑옷"};
            if (Legendary())
            {
                return (kind == ItemKind::Weapon ? legendWeapons : legendArmors)[variant];
            }
            return (kind == ItemKind::Weapon ? weapons : armors)[variant];
        }

        std::wstring Name() const
        {
            const wchar_t* grades[] = {L"미장착", L"일반", L"고급", L"희귀", L"영웅", L"전설"};
            const wchar_t* makers[] =
                {L"수호자의", L"추적자의", L"선봉의", L"파쇄자의", L"집행자의", L"방랑자의"};
            const wchar_t* bosses[] = {L"슬라임 왕의", L"그림자 군주의", L"잿불 뿔왕의"};
            return Empty() ? L"빈 슬롯"
                           : std::wstring(grades[tier]) + L" " +
                                 (Legendary() ? bosses[variant] : makers[variant]) + L" " + TypeName();
        }

        // What a legendary piece does besides its numbers; empty for ordinary equipment.
        const wchar_t* Passive() const
        {
            const wchar_t* weapons[] = {L"입힌 피해의 6%만큼 체력 회복",
                                        L"20% 확률로 두 배 피해",
                                        L"맞은 적 주위에 폭발 (피해 35%)"};
            const wchar_t* armors[] = {L"체력이 조금씩 저절로 회복",
                                       L"회피 대기 25% 감소 · 이동 속도 8% 증가",
                                       L"받는 피해 15% 감소"};
            return !Legendary() ? L"" : (kind == ItemKind::Weapon ? weapons : armors)[variant];
        }

        static EquipmentItem Create(ItemKind kind, int tier, unsigned seed)
        {
            EquipmentItem item;
            item.kind = kind;
            item.tier = (std::min)(LegendTier - 1, (std::max)(1, tier));
            item.variant = static_cast<int>(seed % Variants);
            const bool weapon = kind == ItemKind::Weapon;
            const int t = item.tier, half = (t + 1) / 2;
            item.attack = weapon ? t * 4 : 0;
            item.defense = weapon ? 0 : t * 2;
            switch (item.variant)
            {
            case 0: // guardian
                item.vitality = t;
                break;
            case 1: // tracker
                item.agility = t;
                break;
            case 2: // vanguard
                item.strength = t;
                break;
            case 3: // breaker: raw numbers instead of attributes
                item.attack = weapon ? t * 6 : 0;
                item.defense = weapon ? 0 : t * 3;
                item.strength = half / 2;
                break;
            case 4: // warden
                item.strength = half;
                item.vitality = half;
                break;
            default: // wanderer
                item.agility = half;
                (weapon ? item.strength : item.vitality) = half;
                break;
            }
            return item;
        }

        static EquipmentItem Legend(ItemKind kind, int boss)
        {
            //                    attack/defense, strength, vitality, agility
            const int weapons[LegendVariants][4] = {{26, 3, 6, 0}, {24, 3, 0, 8}, {30, 7, 0, 0}};
            const int armors[LegendVariants][4] = {{13, 0, 9, 0}, {11, 0, 3, 8}, {16, 4, 4, 0}};
            EquipmentItem item;
            item.kind = kind;
            item.tier = LegendTier;
            item.variant = (std::max)(0, (std::min)(LegendVariants - 1, boss));
            const int* stats = (kind == ItemKind::Weapon ? weapons : armors)[item.variant];
            (kind == ItemKind::Weapon ? item.attack : item.defense) = stats[0];
            item.strength = stats[1];
            item.vitality = stats[2];
            item.agility = stats[3];
            return item;
        }
    };

    struct RpgProgress
    {
        int level = 1;
        int experience = 0;
        int totalExperience = 0;
        int points = 0;
        int strength = 0;
        int vitality = 0;
        int agility = 0;
        int coins = 0;
        int potions = 3;
        static constexpr int BagSize = 24;
        std::array<EquipmentItem, BagSize> bag{};
        std::array<EquipmentItem, 2> equipped{};
        int kills = 0;
        int shopSpent = 0, shopEarned = 0, shopTrades = 0; // coins paid to / received from shops

        int EmptyBagSlot() const
        {
            for (int i = 0; i < BagSize; ++i)
            {
                if (bag[i].Empty())
                {
                    return i;
                }
            }
            return -1;
        }

        bool Store(const EquipmentItem& item)
        {
            int index = EmptyBagSlot();
            if (index < 0 || item.Empty())
            {
                return false;
            }
            bag[index] = item;
            return true;
        }

        bool Equip(int index)
        {
            if (index < 0 || index >= BagSize || bag[index].Empty())
            {
                return false;
            }
            int slot = bag[index].Slot();
            std::swap(bag[index], equipped[slot]);
            return true;
        }

        bool Unequip(int slot, int index = -1)
        {
            if (slot < 0 || slot >= 2 || equipped[slot].Empty())
            {
                return false;
            }
            if (index < 0)
            {
                index = EmptyBagSlot();
            }
            if (index < 0 || index >= BagSize)
            {
                return false;
            }
            if (!bag[index].Empty() && bag[index].Slot() != slot)
            {
                return false;
            }
            std::swap(equipped[slot], bag[index]);
            return true;
        }

        int Bonus(int EquipmentItem::* member) const
        {
            return (equipped[0].*member) + (equipped[1].*member);
        }

        bool Wears(ItemKind kind, int legend) const
        {
            const auto& item = equipped[kind == ItemKind::Weapon ? 0 : 1];
            return item.Legendary() && item.variant == legend;
        }

        bool OwnsLegend(ItemKind kind, int legend) const
        {
            auto same = [&](const EquipmentItem& item)
            {
                return item.Legendary() && item.kind == kind && item.variant == legend;
            };
            return Wears(kind, legend) || std::any_of(bag.begin(), bag.end(), same);
        }

        // Damage the hero really takes once defence has been subtracted.
        int DamageTaken(int damage) const
        {
            damage = (std::max)(1, damage);
            return Wears(ItemKind::Armor, 2) ? (std::max)(1, (damage * 85 + 50) / 100) : damage;
        }

        unsigned BodyColor() const
        {
            const unsigned colors[] = {0x517b7c, 0x8a8271, 0x507c60, 0x4e6f9a, 0x805e96, 0x9a5a30};
            return colors[(std::min)(5, (std::max)(0, equipped[1].tier))];
        }

        int NextLevelExperience() const
        {
            return 60 + (level - 1) * 35;
        }

        bool GainExperience(int amount)
        {
            totalExperience += amount;
            experience += amount;
            bool leveled = false;

            while (level < 50 && experience >= NextLevelExperience())
            {
                experience -= NextLevelExperience();
                ++level;
                points += 3;
                leveled = true;
            }

            if (level == 50)
            {
                experience = (std::min)(experience, NextLevelExperience());
            }

            return leveled;
        }

        bool Allocate(int index)
        {
            if (points <= 0 || index < 0 || index > 2)
            {
                return false;
            }

            if (index == 0)
            {
                ++strength;
            }
            else if (index == 1)
            {
                ++vitality;
            }
            else
            {
                ++agility;
            }

            --points;
            return true;
        }

        int MaxHealth() const
        {
            return 100 + (level - 1) * 8 + (vitality + Bonus(&EquipmentItem::vitality)) * 15;
        }

        int AttackPower() const
        {
            return 18 + (level - 1) * 2 + (strength + Bonus(&EquipmentItem::strength)) * 3 +
                   Bonus(&EquipmentItem::attack);
        }

        int Defense() const
        {
            return 2 + (vitality + Bonus(&EquipmentItem::vitality)) / 2 + Bonus(&EquipmentItem::defense);
        }

        float MoveSpeed() const
        {
            return (std::min)(7.5f, 4.8f + (agility + Bonus(&EquipmentItem::agility)) * .08f) *
                   (Wears(ItemKind::Armor, 1) ? 1.08f : 1.f);
        }

        float AttackInterval() const
        {
            return (std::max)(.18f, .44f - (agility + Bonus(&EquipmentItem::agility)) * .01f);
        }

        float DodgeInterval() const
        {
            return (std::max)(.55f, 1.1f - (agility + Bonus(&EquipmentItem::agility)) * .012f) *
                   (Wears(ItemKind::Armor, 1) ? .75f : 1.f);
        }
    };
} // namespace tutorial
