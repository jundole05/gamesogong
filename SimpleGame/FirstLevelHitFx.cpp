#include "FirstLevel.h"
#include "GameAudio.h"
#include "ManifestJson.h"
#include "ResourceIO.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace tutorial
{
    namespace
    {
        constexpr size_t HitFxLimit = 64;
        constexpr float BillboardPixelsPerMetre = 47.76505f;
        constexpr float HurtVignetteSeconds = .45f;
    } // namespace

    void FirstLevel::InitializeHitFx(TutorialRenderer& renderer)
    {
        hitFx.reserve(HitFxLimit);
        try
        {
            auto manifest =
                ManifestJson::Parse(ReadResource("Resources/Effects/HitFx_v001/fx_manifest_v001.json"));
            for (const auto& entry : manifest.At("sheets").object)
            {
                try
                {
                    const auto& value = entry.second;
                    HitFxSheet sheet;
                    sheet.file = value.At("file").String();
                    float frames = value.At("frames").Number();
                    sheet.frameSize = {value.At("frame_w").Number(), value.At("frame_h").Number()};
                    sheet.fps = value.At("fps").Number();
                    sheet.loop = value.At("loop").boolean;
                    sheet.additive = value.At("blend").String() == "additive";
                    sheet.billboard = !value.Has("billboard") || value.At("billboard").boolean;
                    const auto& size = value.At("size_m").array;
                    sheet.sizeMetres = {size.at(0).Number(), size.at(1).Number()};
                    if (frames < 1 || frames > 256 || sheet.fps <= 0 || sheet.frameSize.x <= 0 ||
                        sheet.frameSize.y <= 0 || sheet.sizeMetres.x <= 0 || sheet.sizeMetres.y <= 0)
                    {
                        continue;
                    }
                    sheet.frames = int(frames);
                    Vec2 imageSize = renderer.PrepareImage(sheet.file);
                    if (sheet.frameSize.x * sheet.frames > imageSize.x || sheet.frameSize.y > imageSize.y)
                    {
                        continue;
                    }
                    hitFxSheets.emplace(entry.first, std::move(sheet));
                }
                catch (const std::exception&)
                {
                    // A malformed sheet uses the procedural effect without hiding the other sheets.
                }
            }
            InitializeDamageNumbers(renderer, manifest);
            hurtVignette = manifest.At("screen").At("hurt_vignette").At("file").String();
            renderer.PrepareImage(hurtVignette);
        }
        catch (const std::exception&)
        {
            // The world remains playable when the optional effects bundle is unavailable.
        }
    }

    void FirstLevel::UpdateHitFx(float dt)
    {
        hurtVignetteTime = (std::max)(0.f, hurtVignetteTime - dt);
        for (auto& effect : hitFx)
        {
            effect.AdvanceLifetime(dt);
        }
        hitFx.erase(std::remove_if(hitFx.begin(),
                                   hitFx.end(),
                                   [](const HitFx& effect)
                                   {
                                       return effect.IsDestroyed();
                                   }),
                    hitFx.end());
    }

    void FirstLevel::AddHitFx(const char* key, Vec2 position, float height, Vec2 direction, unsigned tint)
    {
        auto sheet = hitFxSheets.find(key);
        float duration = sheet == hitFxSheets.end() ? .22f : sheet->second.frames / sheet->second.fps;
        if (hitFx.size() >= HitFxLimit)
        {
            hitFx.erase(hitFx.begin());
        }
        hitFx.emplace_back(key, position, height, direction, duration, tint);
    }

    void FirstLevel::AddImpact(Vec2 position, float height, const char* burst)
    {
        AddHitFx("hit_flash", position, height);
        AddHitFx(burst, position, height);
    }

    const char* FirstLevel::EnemyBurst(int kind) const
    {
        if (worldSet.EnemyUsesWolf(kind))
        {
            return "burst_fur";
        }
        return kind % MonsterKinds == 0 ? "burst_jelly" : "burst_smoke";
    }

    void FirstLevel::AddEnemyImpact(const Enemy& enemy)
    {
        AddImpact(enemy.GetPosition(),
                  (EnemyEffectHeight(enemy.kind) - 12) * .57f / BillboardPixelsPerMetre,
                  EnemyBurst(enemy.kind));
        if (enemy.health <= 0)
        {
            bool shadow = enemy.kind % MonsterKinds != 0 && !worldSet.EnemyUsesWolf(enemy.kind);
            AddHitFx(shadow ? "defeat_smoke" : "defeat_dust", enemy.GetPosition(), .28f);
        }
    }

    void FirstLevel::PlayerTookHit(Vec2 from)
    {
        playerReaction.Flash();
        hurtVignetteTime = HurtVignetteSeconds;
        ShakeCamera(3, .12f);
        if (dash <= 0)
        {
            Vec2 direction = player.GetPosition() - from;
            if (std::hypot(direction.x, direction.y) <= .001f)
            {
                direction = facing * -1.f;
            }
            playerReaction.Push(direction, .2f);
        }
    }

    void FirstLevel::PlayerLandedHit(HitReaction& target, bool finalBlow, float weight)
    {
        // Final blows use the critical presentation because combat has no critical-hit roll.
        float stop = finalBlow ? .08f : .05f;
        target.Flash();
        target.Stop(stop);
        target.Push(facing, (finalBlow ? .6f : .35f) * weight);
        swingStop = (std::max)(swingStop, stop);
    }

    void FirstLevel::ShakeCamera(float pixels, float seconds)
    {
        bool stronger = pixels > shakePixels || (pixels == shakePixels && seconds >= shakeDuration);
        if (GameAudio().Settings().screenShake && (shakeTime <= 0 || stronger))
        {
            shakePixels = pixels;
            shakeDuration = shakeTime = seconds;
        }
    }

    void FirstLevel::UpdateShakeOffset(Vec2 canvasPerPixel)
    {
        shakeOffset = {};
        if (shakeTime > 0 && !Paused())
        {
            float phase = (shakeDuration - shakeTime) * 106.f;
            float amplitude = shakePixels * shakeTime / shakeDuration;
            float dx = std::cos(phase) * amplitude * canvasPerPixel.x;
            float dy = std::sin(phase) * amplitude * .65f * canvasPerPixel.y;
            // Invert Project's two ground-plane axes once per frame.
            shakeOffset = Vec2(dx / 78.f + dy / 39.f, dy / 39.f - dx / 78.f) * -1.f;
        }
    }

    Vec2 FirstLevel::ViewCamera() const
    {
        return shakeTime > 0 ? camera + shakeOffset : camera;
    }

    bool FirstLevel::DrawHitFxSheet(TutorialRenderer& renderer,
                                    const char* key,
                                    Vec2 position,
                                    float height,
                                    Vec2 direction,
                                    float elapsed,
                                    Color tint)
    {
        auto found = hitFxSheets.find(key);
        if (found == hitFxSheets.end())
        {
            return false;
        }
        const auto& sheet = found->second;
        float frameTime = elapsed * sheet.fps;
        if (!sheet.loop && frameTime >= sheet.frames)
        {
            return true;
        }
        int frame = int(sheet.loop ? std::fmod(frameTime, float(sheet.frames)) : frameTime);
        Vec2 source(frame * sheet.frameSize.x, 0);
        Vec2 size = sheet.sizeMetres * BillboardPixelsPerMetre;
        Vec2 pivot = Project(position);
        Vec2 centre = Project(position, height * BillboardPixelsPerMetre);
        if (!renderer.IsVisible(centre, size, {1, 1}, 0, {}))
        {
            return true;
        }

        Vec2 x(size.x * .5f, 0), y(0, size.y * .5f);
        bool ground = std::strcmp(key, "dodge_dust") == 0;
        if (ground)
        {
            // Orthogonal ground axes projected through the same camera as terrain.
            x = (Project(position + Vec2(.5f, -.5f)) - pivot) * (.70710678f * sheet.sizeMetres.x);
            y = (Project(position + Vec2(.5f, .5f)) - pivot) * (.70710678f * sheet.sizeMetres.y);
        }
        else if (!sheet.billboard)
        {
            x = (Project(position + direction) - pivot) * (sheet.sizeMetres.x * .5f);
        }
        // Place impacts just in front of the struck model while keeping the drawn centre on its chest.
        bool impact = std::strcmp(key, "hit_flash") == 0 || std::strncmp(key, "burst_", 6) == 0;
        renderer.PushActorTransform(pivot + Vec2(0, impact ? 13.f : 0.f), {1, 1}, 0, {});
        renderer.GroundEffects(ground);
        renderer.TransparentEffect(true);
        bool drawn = renderer.ImageQuad(sheet.file,
                                        source,
                                        sheet.frameSize,
                                        {centre - x - y, centre + x - y, centre + x + y, centre - x + y},
                                        tint,
                                        sheet.additive);
        renderer.TransparentEffect(false);
        renderer.GroundEffects(false);
        renderer.PopActorTransform();
        return drawn;
    }

    void FirstLevel::DrawHitFx(TutorialRenderer& renderer)
    {
        for (const auto& effect : hitFx)
        {
            Vec2 position = effect.GetPosition();
            if (DrawHitFxSheet(renderer,
                               effect.key,
                               position,
                               effect.height,
                               effect.direction,
                               (std::max)(0.f, effect.duration - effect.GetLifetime()),
                               Color(effect.tint)))
            {
                continue;
            }
            Vec2 feet = Project(position);
            Vec2 centre = Project(position, effect.height * BillboardPixelsPerMetre);
            if (renderer.IsVisible(centre, {72, 72}, {1, 1}, 0, {}))
            {
                bool slash = std::strcmp(effect.key, "slash_trail") == 0;
                Vec2 direction = Project(position + effect.direction) - feet;
                renderer.PushActorTransform(feet, {1, 1}, 0, {});
                EffectQuad(renderer,
                           centre,
                           slash ? Vec2(86, 55) : Vec2(26, 26),
                           slash ? 8 : 9,
                           Color(0xffd99a, effect.GetLifetime() / effect.duration),
                           slash ? std::atan2(direction.y, direction.x) : 0);
                renderer.PopActorTransform();
            }
        }

        size_t visibleEffects = hitFx.size();
        for (const auto& drop : loot)
        {
            Vec2 feet = Project(drop.GetPosition());
            if (visibleEffects >= HitFxLimit)
            {
                break;
            }
            if (!drop.IsActive() || !drop.IsVisible() || !renderer.IsVisible(feet, {28, 28}, {1, 1}, 0, {}) ||
                (drop.GetLifetime() < 5 && int(time * 8) % 2 == 0))
            {
                continue;
            }
            ++visibleEffects;
            Color tint(drop.equipment.Empty() || drop.equipment.tier <= 1 ? 0xffffff
                                                                          : drop.equipment.BorderColor(),
                       drop.equipment.Empty() || drop.equipment.tier <= 1 ? .5f : 1.f);
            float elapsed = time + float(drop.GetId() % 17) * .083f;
            float height = (8 + 2 * std::sin(elapsed * 3)) / BillboardPixelsPerMetre;
            if (!DrawHitFxSheet(renderer, "loot_sparkle", drop.GetPosition(), height, {1, 0}, elapsed, tint))
            {
                renderer.PushActorTransform(feet, {1, 1}, 0, {});
                EffectQuad(renderer, feet + Vec2(0, -8), {14, 14}, 9, tint);
                renderer.PopActorTransform();
            }
        }
    }

    void FirstLevel::DrawHurtVignette(TutorialRenderer& renderer)
    {
        float alpha = .85f * hurtVignetteTime / HurtVignetteSeconds;
        if (health > 0 && health * 4 <= progress.MaxHealth())
        {
            alpha = (std::max)(alpha, .325f + .075f * std::cos(time * (2 * skeletal::Pi / 1.2f)));
        }
        if (alpha <= 0 || !sessionActive)
        {
            return;
        }
        if (!hurtVignette.empty() && renderer.Image(hurtVignette, 0, 0, 1280, 720, Color(0xffffff, alpha)))
        {
            return;
        }
        Color edge(0xb41424, alpha * .11f);
        for (int inset = 0; inset < 48; inset += 8)
        {
            renderer.Rect(0, 0, 1280, 48 - inset, edge);
            renderer.Rect(0, 672 + inset, 1280, 48 - inset, edge);
            renderer.Rect(0, 0, 48 - inset, 720, edge);
            renderer.Rect(1232 + inset, 0, 48 - inset, 720, edge);
        }
    }
} // namespace tutorial
