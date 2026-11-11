#pragma once
#include "GameMath.h"
#include <algorithm>
#include <cmath>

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

    struct HitReaction
    {
        void BeginFrame(float dt)
        {
            elapsedStopped = (std::min)(stop, dt);
            stop -= elapsedStopped;
            justStopped = false;
            flash = (std::max)(0.f, flash - dt);
        }

        void Stop(float seconds)
        {
            stop = (std::max)(stop, seconds);
            justStopped = seconds > 0;
        }

        float ActiveDelta(float dt) const
        {
            return justStopped ? 0.f : (std::max)(0.f, dt - elapsedStopped);
        }

        bool IsStopped() const
        {
            return justStopped || stop > 0;
        }

        float FlashStrength() const
        {
            return .6f * (std::min)(1.f, flash / .06f);
        }

        void Flash()
        {
            flash = .14f;
        }

        void Push(Vec2 direction, float metres)
        {
            float length = std::hypot(direction.x, direction.y);
            knockback = length > .001f ? direction * (metres / length) : Vec2();
            knockbackTime = .12f;
        }

        Vec2 AdvanceKnockback(float dt)
        {
            constexpr float duration = .12f;
            float before = knockbackTime / duration;
            knockbackTime = (std::max)(0.f, knockbackTime - dt);
            float after = knockbackTime / duration;
            return knockback * (before * before - after * after);
        }

        float knockbackTime = 0;

    private:
        float stop = 0;
        float elapsedStopped = 0;
        float flash = 0;
        bool justStopped = false;
        Vec2 knockback;
    };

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
