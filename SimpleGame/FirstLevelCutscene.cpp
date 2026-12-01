#include "FirstLevel.h"
#include "GameAudio.h"
#include <algorithm>
#include <cmath>

namespace tutorial
{
    namespace
    {
        constexpr float WalkScale = .45f; // walking pace during the cutscene (fraction of run speed)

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

        Vec2 Rotate(Vec2 v, float angle)
        {
            float c = std::cos(angle), s = std::sin(angle);
            return {v.x * c - v.y * s, v.x * s + v.y * c};
        }
    } // namespace

    void FirstLevel::StartCutscene(bool newGame)
    {
        const auto& settings = GameAudio().Settings();
        int variant = newGame ? settings.newGameCutscene : settings.continueCutscene;
        if (variant <= 0 || legacyRendering)
        {
            cutscene = {};
            return;
        }
        cutscene = {};
        cutscene.kind = newGame ? variant : 10 + variant;
        Vec2 start = player.GetPosition();
        cutscene.walkTo = start;
        cutscene.walkFrom = start;
        cutscene.lookFacing = facing;

        if (newGame)
        {
            // Find a clear approach so the hero can walk in to the start position.
            float distance = cutscene.kind == 1 ? 6.f : 10.f;
            const Vec2 directions[] = {{1, 0}, {0, 1}, {1, 1}, {-1, 0}, {0, -1}, {1, -1}, {-1, 1}, {-1, -1}};
            for (Vec2 d : directions)
            {
                Vec2 from = start + Unit(d) * distance;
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
        }

        switch (cutscene.kind)
        {
        case 1: // 잔광 강하: light flash, a long glide over the valley, walk in, look around, title
            cutscene.duration = 10.5f;
            cutscene.cameraFrom = ClampToMap(cutscene.walkFrom + Vec2(26, -14));
            break;
        case 2: // 길 위의 여행자: dawn, the village waits, the hero arrives along the road
            cutscene.duration = 11.f;
            cutscene.cameraFrom = Lerp(cutscene.walkTo, cutscene.walkFrom, .25f);
            break;
        case 11: // 암전 다가가기
            cutscene.duration = 3.8f;
            cutscene.cameraFrom = ClampToMap(start + Vec2(-6, -6));
            break;
        case 12: // 잔광 스침
            cutscene.duration = 3.2f;
            cutscene.cameraFrom = ClampToMap(start + Vec2(5, -9));
            break;
        default: // 13 제자리에서 둘러보기
            cutscene.kind = 13;
            cutscene.duration = 3.8f;
            cutscene.cameraFrom = start;
            cutscene.lookStart = .6f;
            break;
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
        float t = cutscene.t;
        if (t >= cutscene.duration)
        {
            EndCutscene();
            return {};
        }
        // Scripted walk for the new-game variants.
        float walkStart = cutscene.kind == 1 ? 4.6f : cutscene.kind == 2 ? 1.f : -1.f;
        if (walkStart >= 0 && t >= walkStart && cutscene.lookStart < 0)
        {
            Vec2 left = cutscene.walkTo - player.GetPosition();
            if (Length(left) > .15f)
            {
                walkScale = WalkScale;
                return Unit(left);
            }
            player.SetPosition(cutscene.walkTo);
            cutscene.lookStart = t + .2f;
            cutscene.lookFacing = facing;
        }
        // Look around: turn the body left, then right, then back.
        if (cutscene.lookStart >= 0 && t >= cutscene.lookStart)
        {
            float look = t - cutscene.lookStart;
            if (look < 2.2f)
            {
                float angle = std::sin(look / 2.2f * 2 * 3.14159265f) * .9f;
                facing = Unit(Rotate(cutscene.lookFacing, angle));
            }
            else
            {
                facing = cutscene.lookFacing;
            }
        }
        return {};
    }

    Vec2 FirstLevel::CutsceneCamera() const
    {
        float t = cutscene.t;
        Vec2 hero = player.GetPosition();
        switch (cutscene.kind)
        {
        case 1:
            return t < 5 ? Lerp(cutscene.cameraFrom, cutscene.walkFrom, Ease(t / 5)) : hero;
        case 2:
        {
            // Hold on the village, then drift to meet the hero on the road.
            Vec2 meet = Lerp(cutscene.cameraFrom, hero, Ease((t - 2.5f) / 2.5f));
            return t < 2.5f ? cutscene.cameraFrom + Vec2(std::sin(t * .4f) * .3f, 0) : meet;
        }
        case 11:
            return Lerp(cutscene.cameraFrom, hero, Ease(t / 2.4f));
        case 12:
            return Lerp(cutscene.cameraFrom, hero, Ease(t / 1.8f));
        default:
            return hero;
        }
    }

    void FirstLevel::EndCutscene()
    {
        if (cutscene.kind == 0)
        {
            return;
        }
        if (cutscene.kind <= 2)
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
        int kind = cutscene.kind;

        // Letterbox bars slide in and out.
        float bars = (std::min)(Ease(t / .6f), Ease((end - t) / .6f)) * 64;
        if (bars > 0)
        {
            renderer.Rect(0, 0, 1280, bars, Color(0x020407));
            renderer.Rect(0, 720 - bars, 1280, bars, Color(0x020407));
        }

        // Tints and fades.
        if (kind == 1)
        {
            float white = t < .5f ? 1.f : 1 - Ease((t - .5f) / 1.3f);
            renderer.Rect(0, 0, 1280, 720, Color(0xfff4dc, white));
            renderer.Rect(0, 0, 1280, 720, Color(0xffd890, .12f * (1 - Ease(t / 6))));
        }
        else if (kind == 2)
        {
            renderer.Rect(0, 0, 1280, 720, Color(0x000000, 1 - Ease(t / 1.5f)));
            renderer.Rect(0, 0, 1280, 720, Color(0xffb070, .18f * (1 - Ease(t / 9))));
        }
        else if (kind == 11)
        {
            renderer.Rect(0, 0, 1280, 720, Color(0x000000, 1 - Ease(t / 1.2f)));
        }
        else if (kind == 12)
        {
            float white = t < .15f ? 1.f : 1 - Ease((t - .15f) / .65f);
            renderer.Rect(0, 0, 1280, 720, Color(0xfff4dc, white));
        }
        else
        {
            renderer.Rect(0, 0, 1280, 720, Color(0x000000, 1 - Ease(t / .8f)));
        }

        // Region title card.
        float titleStart = kind == 1 ? 7.8f : kind == 2 ? 7.f : kind == 11 ? 1.6f : kind == 12 ? 1.2f : 1.5f;
        float alpha = Window(t, titleStart, end - .05f, .6f);
        if (alpha > 0)
        {
            bool corner = kind == 2;
            bool top = kind == 13;
            float x = corner ? 96 : 640, y = corner ? 560 : top ? 104 : 286;
            float rise = (1 - (std::min)(1.f, (t - titleStart) / .6f)) * 10;
            int size = corner ? 34 : top ? 30 : 46;
            auto text = [&](float px, float py, const std::wstring& s, int sz, unsigned colour)
            {
                renderer.Text(px + 2, py + 2, s, sz, Color(0x05080b, alpha * .8f), !corner);
                renderer.Text(px, py, s, sz, Color(colour, alpha), !corner);
            };
            text(x, y + rise, cutscene.title, size, 0xf6dea6);
            float dividerWidth = corner ? 360.f : 460.f;
            renderer.Image("Resources/UI/Dialogue_v001/divider_v001.png",
                           corner ? x : x - dividerWidth / 2,
                           y + size + 10 + rise,
                           dividerWidth,
                           12,
                           Color(0xffffff, alpha));
            text(x, y + size + 28 + rise, cutscene.subtitle, corner ? 16 : 18, 0xe8d8b4);
        }

        renderer.Text(1256 - renderer.MeasureText(L"Enter · Esc 건너뛰기", 12).x,
                      720 - (std::max)(bars, 24.f) + 4,
                      L"Enter · Esc 건너뛰기",
                      12,
                      Color(0xb8b09c, .8f));
    }
} // namespace tutorial
