#pragma once

namespace tutorial
{
    constexpr int CharacterCellWidth = 96;
    constexpr int CharacterCellHeight = 120;
    constexpr int CharacterSheetWidth = CharacterCellWidth * 8;
    constexpr int CharacterSheetHeight = CharacterCellHeight * 8;
    constexpr float CharacterRasterScale = 1.5f;
    constexpr int PlayerAttackCellWidth = 168;
    constexpr int PlayerAttackCellHeight = 144;
    constexpr float PlayerAttackPaddingX = 24;
    constexpr float PlayerAttackPaddingY = 16;

    // Stable appearance IDs are part of the disk-cache key, not narrative identity.
    enum class CharacterAppearance : unsigned
    {
        Adventurer,
        Mira,
        Leon,
        Saha,
        Yena,
        Doran,
        Nari,
        Oren,
        Trader,
        Hunter,
        Raider,
        Keeper,
        Count
    };
    enum class AttackWeapon
    {
        Sword,
        Bow,
        Dagger
    };

    inline AttackWeapon AppearanceWeapon(CharacterAppearance appearance)
    {
        return appearance == CharacterAppearance::Saha || appearance == CharacterAppearance::Hunter
                   ? AttackWeapon::Bow
               : appearance == CharacterAppearance::Raider ? AttackWeapon::Dagger
                                                           : AttackWeapon::Sword;
    }

    struct AttackAnimation
    {
        float elapsed = 0;
        float duration = .4f;
        bool active = false;
        bool hitApplied = false;
        AttackWeapon weapon = AttackWeapon::Sword;

        void Start(AttackWeapon nextWeapon, float seconds)
        {
            weapon = nextWeapon;
            duration = seconds;
            elapsed = 0;
            active = true;
            hitApplied = false;
        }

        float Phase() const
        {
            return active ? elapsed / duration : -1.f;
        }

        bool Advance(float dt)
        {
            if (!active)
            {
                return false;
            }
            elapsed += dt;
            float hitPhase = weapon == AttackWeapon::Bow ? .65f : .45f;
            bool hit = !hitApplied && elapsed >= duration * hitPhase;
            if (hit)
            {
                hitApplied = true;
            }
            if (elapsed >= duration)
            {
                active = false;
            }
            return hit;
        }
    };
} // namespace tutorial
