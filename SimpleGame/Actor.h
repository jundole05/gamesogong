#pragma once

#include "GameMath.h"
#include <cstdint>
#include <functional>
#include <string>

namespace tutorial
{
    class TutorialRenderer;
    using ActorId = std::uint64_t;

    enum class ActorKind
    {
        Player,
        NPC,
        Enemy,
        Prop,
        Terrain,
        Loot,
        Effect,
        Overlay
    };

    enum class ActorSpace
    {
        World,
        Screen
    };

    // A placed object owns its transform and state. No scene hierarchy is assumed here.
    class Actor
    {
    public:
        explicit Actor(ActorKind kind = ActorKind::Prop,
                       Vec2 position = {},
                       std::wstring name = L"오브젝트",
                       ActorSpace space = ActorSpace::World);
        virtual ~Actor() = default;
        Actor(const Actor& other);
        Actor& operator=(const Actor& other);
        Actor(Actor&& other) noexcept;
        Actor& operator=(Actor&& other) noexcept;

        ActorId GetId() const;
        std::uint64_t GetRenderRevision() const;
        ActorKind GetKind() const;
        ActorSpace GetSpace() const;
        const std::wstring& GetName() const;
        void SetName(std::wstring value);
        Vec2 GetPosition() const;
        void SetPosition(Vec2 value);
        void Translate(Vec2 delta);
        Vec2 GetRenderHalfExtent() const;
        void SetRenderHalfExtent(Vec2 value);
        Vec2 GetScale() const;
        void SetScale(Vec2 value);
        float GetRotation() const;
        void SetRotation(float radians);
        float GetElevation() const;
        void SetElevation(float pixels);
        float GetDepth() const;
        void SetSortOffset(float value);
        bool IsVisible() const;
        void SetVisible(bool value);
        bool IsActive() const;
        void SetActive(bool value);
        bool IsDestroyed() const;
        void Destroy();
        void ResetState(Vec2 position);
        float GetLifetime() const;
        void SetLifetime(float seconds);
        void AdvanceLifetime(float dt);

        // World callers supply Project(GetPosition()); screen actors use an unshifted pivot.
        // All pieces (body, shadow, labels, attached effects) use this same owner scope.
        template <typename Draw> void Render(TutorialRenderer& renderer, Vec2 pivot, Draw&& draw) const
        {
            if (!BeginRender(renderer, pivot))
            {
                return;
            }
            RenderGuard guard{renderer};
            draw();
        }

    private:
        struct RenderGuard
        {
            TutorialRenderer& renderer;
            ~RenderGuard();
        };

        bool BeginRender(TutorialRenderer& renderer, Vec2 pivot) const;
        static ActorId NextId();
        void CopyState(const Actor& other);

        ActorId id;
        std::uint64_t renderRevision = 1;
        ActorKind kind;
        ActorSpace space;
        std::wstring name;
        Vec2 position;
        Vec2 scale{1, 1};
        Vec2 renderHalfExtent{384, 384};
        float rotation = 0;
        float elevation = 0;
        float sortOffset = 0;
        float lifetime = -1;
        bool visible = true;
        bool active = true;
        bool destroyed = false;
    };

    using ActorVisitor = std::function<void(Actor&)>;
} // namespace tutorial
