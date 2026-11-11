#include "FirstLevel.h"
#include "GameAudio.h"
#include "ManifestJson.h"
#include <algorithm>
#include <cmath>

namespace tutorial
{
    namespace
    {
        constexpr size_t DamageNumberLimit = 64;
        constexpr float Lifetime = .7f;
        constexpr float HorizontalSpread[] = {0, -.15f, .15f, -.075f, .075f};
    } // namespace

    FirstLevel::DamageNumber::DamageNumber(const Actor& actor,
                                           DamageKind kind,
                                           int amount,
                                           float height,
                                           size_t lane)
        : Actor(ActorKind::Effect, actor.GetPosition(), L"전투 숫자"), target(actor.GetId()), kind(kind),
          height(height), lane(lane)
    {
        SetLifetime(Lifetime);
        if (kind != DamageKind::Dodge)
        {
            digits = std::to_string(amount);
            if (kind == DamageKind::Player || kind == DamageKind::Heal)
            {
                digits.insert(digits.begin(), kind == DamageKind::Heal ? '+' : '-');
            }
        }
    }

    void FirstLevel::InitializeDamageNumbers(TutorialRenderer& renderer, const ManifestJson& manifest)
    {
        static constexpr const char* keys[] = {"normal", "critical", "player", "heal"};
        damageNumbers.reserve(DamageNumberLimit);
        for (size_t i = 0; i < damageFonts.size(); ++i)
        {
            try
            {
                const auto& entry = manifest.At("font").At(keys[i]);
                DamageFont font;
                font.file = entry.At("file").String();
                Vec2 size = renderer.PrepareImage(font.file);
                for (char ch : std::string("0123456789+-"))
                {
                    const auto& v = entry.At("glyphs").At(std::string(1, ch));
                    DamageGlyph glyph{{v.At("x").Number(), v.At("y").Number()},
                                      {v.At("w").Number(), v.At("h").Number()},
                                      v.At("advance").Number()};
                    if (glyph.origin.x < 0 || glyph.origin.y < 0 || glyph.size.x <= 0 || glyph.size.y <= 0 ||
                        glyph.origin.x + glyph.size.x > size.x || glyph.origin.y + glyph.size.y > size.y ||
                        glyph.advance <= 0)
                    {
                        throw std::runtime_error("damage glyph bounds");
                    }
                    font.glyphs.emplace(ch, glyph);
                }
                damageFonts[i] = std::move(font);
            }
            catch (const std::exception&)
            {
                // Each damaged or missing atlas independently falls back to the game font.
            }
        }
        auto word = [&](const char* key, DamageWord& target)
        {
            try
            {
                auto file = manifest.At("font_words").At(key).At("file").String();
                target = {file, renderer.PrepareImage(file)};
            }
            catch (const std::exception&)
            {
            }
        };
        word("critical_word", criticalWord);
        word("dodge_word", dodgeWord);
    }

    void FirstLevel::AddDamageNumber(const Actor& actor, DamageKind kind, int amount, float height)
    {
        if (!GameAudio().Settings().damageNumbers || (amount <= 0 && kind != DamageKind::Dodge))
        {
            return;
        }
        auto previous = std::find_if(damageNumbers.rbegin(),
                                     damageNumbers.rend(),
                                     [&](const DamageNumber& number)
                                     {
                                         return number.target == actor.GetId();
                                     });
        size_t lane =
            previous == damageNumbers.rend() ? 0 : (previous->lane + 1) % std::size(HorizontalSpread);
        if (damageNumbers.size() >= DamageNumberLimit)
        {
            damageNumbers.erase(damageNumbers.begin());
        }
        damageNumbers.emplace_back(actor, kind, amount, height, lane);
    }

    void FirstLevel::UpdateDamageNumbers(float dt)
    {
        for (auto& number : damageNumbers)
        {
            number.AdvanceLifetime(dt);
        }
        damageNumbers.erase(std::remove_if(damageNumbers.begin(),
                                           damageNumbers.end(),
                                           [](const DamageNumber& number)
                                           {
                                               return number.IsDestroyed();
                                           }),
                            damageNumbers.end());
    }

    void FirstLevel::DrawDamageNumbers(TutorialRenderer& renderer)
    {
        if (!GameAudio().Settings().damageNumbers)
        {
            return;
        }
        static constexpr unsigned fallbackColors[] = {0xffedbc, 0xffce55, 0xff8785, 0x95eab0};
        for (const auto& number : damageNumbers)
        {
            if (!number.IsVisible() || !number.IsActive())
            {
                continue;
            }
            float remaining = number.GetLifetime();
            float elapsed = Lifetime - remaining;
            float alpha = (std::min)(1.f, remaining / .25f);
            float pop = 1 + .3f * (std::max)(0.f, 1 - elapsed / .08f);
            float spread = HorizontalSpread[number.lane] * .70710678f;
            Vec2 at = Project(number.GetPosition() + Vec2(spread, -spread),
                              number.height + .6f * 47.76505f * elapsed / Lifetime);
            if (!renderer.IsVisible(at, {88, 64}, {1, 1}, 0, {}))
            {
                continue;
            }
            auto drawWord = [&](const DamageWord& word, const wchar_t* fallback, float y, unsigned color)
            {
                if (word.size.y > 0)
                {
                    float height = 22 * pop;
                    float width = height * word.size.x / word.size.y;
                    if (renderer.Image(word.file,
                                       at.x - width * .5f,
                                       y - height,
                                       width,
                                       height,
                                       Color(0xffffff, alpha)))
                    {
                        return;
                    }
                }
                renderer.Text(at.x, y - 22 * pop, fallback, 22, Color(color, alpha), true);
            };
            if (number.kind == DamageKind::Dodge)
            {
                drawWord(dodgeWord, L"회피", at.y, 0xd6f2ff);
                continue;
            }

            size_t index = static_cast<size_t>(number.kind);
            const auto& font = damageFonts[index];
            float height = (number.kind == DamageKind::Critical ? 35.f : 28.f) * pop;
            if (number.kind == DamageKind::Critical)
            {
                drawWord(criticalWord, L"치명타", at.y - height, fallbackColors[index]);
            }
            if (font.glyphs.empty())
            {
                renderer.Text(at.x,
                              at.y - height,
                              std::wstring(number.digits.begin(), number.digits.end()),
                              int(std::lround(height)),
                              Color(fallbackColors[index], alpha),
                              true);
                continue;
            }
            float scale = height / font.glyphs.at(number.digits.front()).size.y;
            float width = 0;
            for (char ch : number.digits)
            {
                width += font.glyphs.at(ch).advance;
            }
            const auto& last = font.glyphs.at(number.digits.back());
            width += last.size.x - last.advance;
            float x = at.x - width * scale * .5f;
            for (char ch : number.digits)
            {
                const auto& glyph = font.glyphs.at(ch);
                renderer.ImageRegion(font.file,
                                     glyph.origin,
                                     glyph.size,
                                     {x, at.y - height},
                                     glyph.size * scale,
                                     Color(0xffffff, alpha));
                x += glyph.advance * scale;
            }
        }
    }
} // namespace tutorial
