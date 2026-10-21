#pragma once
#include "TutorialRenderer.h"
#include "Actor.h"
#include <utility>
#include <vector>

namespace tutorial
{
    class TutorialGame
    {
    public:
        void Reset();
        void Update(float dt);
        void Draw(TutorialRenderer& renderer);
        void KeyDown(unsigned char key);
        void KeyUp(unsigned char key);
        void ClearInput();
        void Attack();
        void VisitActors(const ActorVisitor& visitor);
        Actor* FindActor(ActorId id);

    private:
        struct NPC : Actor
        {
            NPC(Vec2 position, std::wstring name, std::wstring role, unsigned color)
                : Actor(ActorKind::NPC, position, std::move(name)), role(std::move(role)), color(color)
            {
            }

            std::wstring role;
            unsigned color;
        };

        struct Prop : Actor
        {
            Prop(Vec2 position, int type, float w, float h, unsigned color)
                : Actor(ActorKind::Prop, position, L"마을 소품"), type(type), w(w), h(h), color(color)
            {
                static const wchar_t* names[] =
                    {L"마을 건물", L"나무", L"진영 깃발", L"상점", L"모닥불", L"국경 기둥", L"세라프의 잔해"};
                if (type >= 0 && type < 7)
                {
                    SetName(names[type]);
                }
            }

            int type;
            float w;
            float h;
            unsigned color;
        };

        struct Enemy : Actor
        {
            Enemy(Vec2 position, Vec2 home, Vec2 aim, int hp, float windup, float cooldown, float flash)
                : Actor(ActorKind::Enemy, position, L"그림자병"), home(home), aim(aim), hp(hp),
                  windup(windup), cooldown(cooldown), flash(flash)
            {
            }

            Vec2 home;
            Vec2 aim;
            int hp;
            float windup;
            float cooldown;
            float flash;
        };

        struct Dialogue
        {
            std::wstring speaker;
            std::vector<std::wstring> lines;
            int action;
        };

        struct Dust : Actor
        {
            Dust(Vec2 position, float life) : Actor(ActorKind::Effect, position, L"발자국 먼지")
            {
                SetLifetime(life);
            }
        };

        std::vector<Dust> dust;
        float dustTimer = 0;
        bool keys[256] = {};
        Actor player{ActorKind::Player, {4, 9}, L"모험가"};
        std::vector<Actor> terrain;
        std::vector<Actor> shoreline;
        std::vector<Actor> motes;
        std::vector<Actor> lanterns;
        std::vector<Actor> fog;
        Actor objective{ActorKind::Effect, {}, L"목표 안내"};
        Actor trail{ActorKind::Effect, {}, L"목표 방향"};
        Actor background{ActorKind::Overlay, {}, L"배경", ActorSpace::Screen};
        Actor hud{ActorKind::Overlay, {}, L"튜토리얼 HUD", ActorSpace::Screen};
        Vec2 camera{4, 9};
        Vec2 facing{1, 0};
        Vec2 dashDirection{1, 0};

        std::vector<NPC> npcs;
        std::vector<Prop> props;
        std::vector<Enemy> enemies;
        Dialogue dialogue;
        int page = 0;
        int stage = 0;
        int hp = 100;
        int choice = 3;
        int deaths = 0;

        bool intro = true;
        bool paused = false;
        bool journal = false;
        bool finished = false;
        bool speaking = false;
        bool arkel = false;
        bool varka = false;
        bool dodged = false;
        bool restored = false;
        bool moving = false;

        float clock = 0;
        float elapsed = 0;
        float dash = 0;
        float dashCooldown = 0;
        float attackCooldown = 0;
        float slash = 0;
        float invulnerable = 0;
        float noticeTime = 0;
        std::wstring notice;

        void CreateActors();
        const Actor* FindRelic() const;
        Vec2 RelicPosition() const;
        void WorldLabels(TutorialRenderer& renderer);
        Vec2 Project(Vec2 p, float height = 0) const;
        Vec2 Goal() const;
        bool Blocked(Vec2 p) const;
        void Move(Vec2 delta);
        void Dodge();
        void Interact();
        void Talk(int index);
        void Say(std::wstring name, std::vector<std::wstring> lines, int action = 0);
        void AdvanceDialogue();
        void Notify(std::wstring text);
        void Terrain(TutorialRenderer& r);
        void DrawProp(TutorialRenderer& r, const Prop& prop);
        void Person(TutorialRenderer& r, Vec2 p, unsigned color, bool hero = false, bool enemy = false);
        void Interface(TutorialRenderer& r);
        void Panel(TutorialRenderer& r, float x, float y, float w, float h);
    };
} // namespace tutorial
