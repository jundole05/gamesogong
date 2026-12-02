#include "FirstLevel.h"
#include "GameAudio.h"
#include <algorithm>
#include <cmath>

namespace tutorial
{
    namespace
    {
        constexpr float WalkScale = .45f; // walking pace during the cutscene (fraction of run speed)
        constexpr float NewGameSeconds = 9.f, ContinueSeconds = 3.8f;

        float Length(Vec2 v)
        {
            return std::sqrt(v.x * v.x + v.y * v.y);
        }

        Vec2 Unit(Vec2 v)
        {
            float length = Length(v);
            return length > .0001f ? v * (1 / length) : Vec2{};
        }

        float Ease(float t)
        {
            t = std::clamp(t, 0.f, 1.f);
            return t * t * (3 - 2 * t);
        }

        float Window(float t, float start, float end, float fade)
        {
            // 0 before start, ramps to 1 over `fade`, back to 0 at end.
            if (t <= start || t >= end)
            {
                return 0;
            }
            return (std::min)(1.f, (std::min)((t - start) / fade, (end - t) / fade));
        }

        Vec2 Lerp(Vec2 a, Vec2 b, float t)
        {
            return a + (b - a) * t;
        }

        Vec2 ClampToMap(Vec2 p)
        {
            return {std::clamp(p.x, 10.f, LevelMap::Width - 10.f),
                    std::clamp(p.y, 8.f, LevelMap::Height - 8.f)};
        }
    } // namespace

    void FirstLevel::StartCutscene(bool newGame)
    {
        cutscene = {};
        if (!GameAudio().Settings().cutscenes || legacyRendering)
        {
            return;
        }
        // 1: new game "잔광 강하" (light flash, glide over the valley, walk in, title).
        // 11: continue "암전 다가가기" (fade from black, camera closes in, title).
        cutscene.kind = newGame ? 1 : 11;
        Vec2 start = player.GetPosition();
        cutscene.walkTo = cutscene.walkFrom = start;
        cutscene.lookFacing = facing;
        if (newGame)
        {
            // Find a clear approach so the hero can walk in to the start position.
            const Vec2 directions[] = {{1, 0}, {0, 1}, {1, 1}, {-1, 0}, {0, -1}, {1, -1}, {-1, 1}, {-1, -1}};
            for (Vec2 d : directions)
            {
                Vec2 from = start + Unit(d) * 6.f;
                if (map.CanStand(from) && ClearLine(from, start))
                {
                    cutscene.walkFrom = from;
                    break;
                }
            }
            player.SetPosition(cutscene.walkFrom);
            if (Length(start - cutscene.walkFrom) > .1f)
            {
                facing = Unit(start - cutscene.walkFrom);
                player3D.ResetPose(facing);
            }
            cutscene.lookFacing = facing;
            cutscene.duration = NewGameSeconds;
            cutscene.cameraFrom = ClampToMap(cutscene.walkFrom + Vec2(26, -14));
        }
        else
        {
            cutscene.duration = ContinueSeconds;
            cutscene.cameraFrom = ClampToMap(start + Vec2(-6, -6));
        }

        int village = VillageAt(start);
        cutscene.title = village >= 0 ? std::wstring(VillageDefinitions()[village].name) : L"마을 사이 숲길";
        static const wchar_t* segments[] = {L"새벽", L"아침", L"낮", L"저녁", L"밤"};
        cutscene.subtitle = newGame ? L"휴전 27년, 두 진영 사이의 여울목"
                                    : std::to_wstring(world.day) + L"일째 " + segments[world.segment];
        camera = cutscene.cameraFrom;
        loadGrace = (std::max)(loadGrace, cutscene.duration + 1.5f);
        talkingTo.clear();
        world.journalOpen = false;
        ClearInput();
    }

    Vec2 FirstLevel::CutsceneStep(float dt, float& walkScale)
    {
        cutscene.t += dt;
        if (cutscene.t >= cutscene.duration)
        {
            EndCutscene();
            return {};
        }
        // Scripted walk-in for the new game.
        if (cutscene.kind == 1 && cutscene.t >= 4.6f)
        {
            Vec2 left = cutscene.walkTo - player.GetPosition();
            if (Length(left) > .15f)
            {
                walkScale = WalkScale;
                return Unit(left);
            }
            player.SetPosition(cutscene.walkTo);
        }
        return {};
    }

    Vec2 FirstLevel::CutsceneCamera() const
    {
        float t = cutscene.t;
        Vec2 hero = player.GetPosition();
        if (cutscene.kind == 1)
        {
            return t < 5 ? Lerp(cutscene.cameraFrom, cutscene.walkFrom, Ease(t / 5)) : hero;
        }
        return Lerp(cutscene.cameraFrom, hero, Ease(t / 2.4f));
    }

    void FirstLevel::EndCutscene()
    {
        if (cutscene.kind == 0)
        {
            return;
        }
        if (cutscene.kind == 1)
        {
            player.SetPosition(cutscene.walkTo);
            facing = cutscene.lookFacing;
            player3D.ResetPose(facing);
        }
        camera = player.GetPosition();
        loadGrace = (std::min)(loadGrace, 1.f);
        cutscene = {};
        ClearInput();
    }

    void FirstLevel::DrawCutscene(TutorialRenderer& renderer)
    {
        float t = cutscene.t, end = cutscene.duration;
        bool newGame = cutscene.kind == 1;

        // Letterbox bars slide in and out.
        float bars = (std::min)(Ease(t / .6f), Ease((end - t) / .6f)) * 64;
        if (bars > 0)
        {
            renderer.Rect(0, 0, 1280, bars, Color(0x020407));
            renderer.Rect(0, 720 - bars, 1280, bars, Color(0x020407));
        }

        if (newGame)
        {
            float white = t < .5f ? 1.f : 1 - Ease((t - .5f) / 1.3f);
            renderer.Rect(0, 0, 1280, 720, Color(0xfff4dc, white));
            renderer.Rect(0, 0, 1280, 720, Color(0xffd890, .12f * (1 - Ease(t / 6))));
        }
        else
        {
            renderer.Rect(0, 0, 1280, 720, Color(0x000000, 1 - Ease(t / 1.2f)));
        }

        // Region title card.
        float titleStart = newGame ? 6.4f : 1.6f;
        float alpha = Window(t, titleStart, end - .05f, .6f);
        if (alpha > 0)
        {
            float y = 286 + (1 - (std::min)(1.f, (t - titleStart) / .6f)) * 10;
            auto text = [&](float py, const std::wstring& s, int size, unsigned colour)
            {
                renderer.Text(642, py + 2, s, size, Color(0x05080b, alpha * .8f), true);
                renderer.Text(640, py, s, size, Color(colour, alpha), true);
            };
            text(y, cutscene.title, 46, 0xf6dea6);
            renderer.Image("Resources/UI/Dialogue_v001/divider_v001.png",
                           410,
                           y + 56,
                           460,
                           12,
                           Color(0xffffff, alpha));
            text(y + 74, cutscene.subtitle, 18, 0xe8d8b4);
        }

        renderer.Text(1256 - renderer.MeasureText(L"Enter · Esc 건너뛰기", 12).x,
                      720 - (std::max)(bars, 24.f) + 4,
                      L"Enter · Esc 건너뛰기",
                      12,
                      Color(0xb8b09c, .8f));
    }
} // namespace tutorial
