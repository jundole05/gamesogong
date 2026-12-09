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

        std::string IconKey() const
        {
            if (Empty())
            {
                return {};
            }
            const char* variants[] = {"guardian", "tracker", "vanguard"};
            return std::string(kind == ItemKind::Weapon ? "weapon_" : "armor_") +
                   variants[(std::max)(0, (std::min)(2, variant))] + "_t" +
                   std::to_string((std::max)(1, (std::min)(4, tier)));
        }

        unsigned BorderColor() const
        {
            const unsigned colors[] = {0x44525c, 0xb5b8ad, 0x65bf82, 0x679fe7, 0xb47be2};
            return colors[(std::min)(4, (std::max)(0, tier))];
        }

        std::wstring Name() const
        {
            const wchar_t* grades[] = {L"미장착", L"일반", L"고급", L"희귀", L"영웅"};
            const wchar_t* weapons[] = {L"수호자의 검", L"추적자의 검", L"선봉의 검"};
            const wchar_t* armors[] = {L"수호자의 갑옷", L"추적자의 갑옷", L"선봉의 갑옷"};
            return Empty() ? L"빈 슬롯"
                           : std::wstring(grades[tier]) + L" " +
                                 (kind == ItemKind::Weapon ? weapons[variant] : armors[variant]);
        }

        static EquipmentItem Create(ItemKind kind, int tier, unsigned seed)
        {
            EquipmentItem item;
            item.kind = kind;
            item.tier = (std::min)(4, (std::max)(1, tier));
            item.variant = seed % 3;
            item.attack = kind == ItemKind::Weapon ? item.tier * 4 : 0;
            item.defense = kind == ItemKind::Armor ? item.tier * 2 : 0;
            item.vitality = item.variant == 0 ? item.tier : 0;
            item.agility = item.variant == 1 ? item.tier : 0;
            item.strength = item.variant == 2 ? item.tier : 0;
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

        unsigned BodyColor() const
        {
            const unsigned colors[] = {0x517b7c, 0x8a8271, 0x507c60, 0x4e6f9a, 0x805e96};
            return colors[equipped[1].tier];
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
            return (std::min)(7.5f, 4.8f + (agility + Bonus(&EquipmentItem::agility)) * .08f);
        }

        float AttackInterval() const
        {
            return (std::max)(.18f, .44f - (agility + Bonus(&EquipmentItem::agility)) * .01f);
        }

        float DodgeInterval() const
        {
            return (std::max)(.55f, 1.1f - (agility + Bonus(&EquipmentItem::agility)) * .012f);
        }
    };
} // namespace tutorial
