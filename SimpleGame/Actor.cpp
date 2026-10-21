#include "stdafx.h"
#include "Actor.h"
#include "TutorialRenderer.h"
#include "PerformanceProfiler.h"
#include <algorithm>
#include <utility>

namespace tutorial
{
    ActorId Actor::NextId()
    {
        static ActorId next = 1;
        return next++;
    }

    Actor::Actor(ActorKind kind, Vec2 position, std::wstring name, ActorSpace space)
        : id(NextId()), kind(kind), space(space), name(std::move(name)), position(position)
    {
        if (kind == ActorKind::Terrain)
        {
            renderHalfExtent = {44, 36};
        }
    }

    Actor::Actor(const Actor& other) : id(NextId())
    {
        CopyState(other);
    }

    Actor& Actor::operator=(const Actor& other)
    {
        if (this != &other)
        {
            CopyState(other);
        }
        return *this;
    }

    Actor::Actor(Actor&& other) noexcept : id(other.id)
    {
        *this = std::move(other);
    }

    Actor& Actor::operator=(Actor&& other) noexcept
    {
        if (this != &other)
        {
            // Vector relocation/erase transfers identity with the object, not the storage slot.
            id = other.id;
            renderRevision = other.renderRevision;
            kind = other.kind;
            space = other.space;
            name = std::move(other.name);
            position = other.position;
            scale = other.scale;
            renderHalfExtent = other.renderHalfExtent;
            rotation = other.rotation;
            elevation = other.elevation;
            sortOffset = other.sortOffset;
            lifetime = other.lifetime;
            visible = other.visible;
            active = other.active;
            destroyed = other.destroyed;
            other.id = 0;
            other.destroyed = true;
        }
        return *this;
    }

    void Actor::CopyState(const Actor& other)
    {
        ++renderRevision;
        kind = other.kind;
        space = other.space;
        name = other.name;
        position = other.position;
        scale = other.scale;
        renderHalfExtent = other.renderHalfExtent;
        rotation = other.rotation;
        elevation = other.elevation;
        sortOffset = other.sortOffset;
        lifetime = other.lifetime;
        visible = other.visible;
        active = other.active;
        destroyed = other.destroyed;
    }

    std::uint64_t Actor::GetRenderRevision() const
    {
        return renderRevision;
    }

    ActorId Actor::GetId() const
    {
        return id;
    }

    ActorKind Actor::GetKind() const
    {
        return kind;
    }

    ActorSpace Actor::GetSpace() const
    {
        return space;
    }

    const std::wstring& Actor::GetName() const
    {
        return name;
    }

    void Actor::SetName(std::wstring value)
    {
        name = std::move(value);
    }

    Vec2 Actor::GetPosition() const
    {
        return position;
    }

    void Actor::SetPosition(Vec2 value)
    {
        if (position.x != value.x || position.y != value.y)
        {
            position = value;
            ++renderRevision;
        }
    }

    void Actor::Translate(Vec2 delta)
    {
        SetPosition(position + delta);
    }

    Vec2 Actor::GetRenderHalfExtent() const
    {
        return renderHalfExtent;
    }

    void Actor::SetRenderHalfExtent(Vec2 value)
    {
        renderHalfExtent = value;
    }

    Vec2 Actor::GetScale() const
    {
        return scale;
    }

    void Actor::SetScale(Vec2 value)
    {
        if (scale.x != value.x || scale.y != value.y)
        {
            scale = value;
            ++renderRevision;
        }
    }

    float Actor::GetRotation() const
    {
        return rotation;
    }

    void Actor::SetRotation(float radians)
    {
        if (rotation != radians)
        {
            rotation = radians;
            ++renderRevision;
        }
    }

    float Actor::GetElevation() const
    {
        return elevation;
    }

    void Actor::SetElevation(float pixels)
    {
        if (elevation != pixels)
        {
            elevation = pixels;
            ++renderRevision;
        }
    }

    float Actor::GetDepth() const
    {
        return position.x + position.y + sortOffset;
    }

    void Actor::SetSortOffset(float value)
    {
        if (sortOffset != value)
        {
            sortOffset = value;
            ++renderRevision;
        }
    }

    bool Actor::IsVisible() const
    {
        return visible && !destroyed;
    }

    void Actor::SetVisible(bool value)
    {
        if (visible != value)
        {
            visible = value;
            ++renderRevision;
        }
    }

    bool Actor::IsActive() const
    {
        return active && !destroyed;
    }

    void Actor::SetActive(bool value)
    {
        active = value;
    }

    bool Actor::IsDestroyed() const
    {
        return destroyed;
    }

    void Actor::Destroy()
    {
        if (!destroyed)
        {
            destroyed = true;
            ++renderRevision;
        }
    }

    void Actor::ResetState(Vec2 value)
    {
        ++renderRevision;
        position = value;
        scale = {1, 1};
        rotation = elevation = sortOffset = 0;
        lifetime = -1;
        visible = active = true;
        destroyed = false;
    }

    float Actor::GetLifetime() const
    {
        return lifetime;
    }

    void Actor::SetLifetime(float seconds)
    {
        lifetime = seconds;
        if (lifetime == 0)
        {
            Destroy();
        }
    }

    void Actor::AdvanceLifetime(float dt)
    {
        if (IsActive() && lifetime >= 0 && dt > 0)
        {
            lifetime = (std::max)(0.f, lifetime - dt);
            if (lifetime == 0)
            {
                Destroy();
            }
        }
    }

    Actor::RenderGuard::~RenderGuard()
    {
        renderer.PopActorTransform();
    }

    bool Actor::BeginRender(TutorialRenderer& renderer, Vec2 pivot) const
    {
        auto& profiler = PerformanceProfiler::Get();
        profiler.Count(PerfCounter::ActorsTested);
        if (!IsVisible())
        {
            profiler.Count(PerfCounter::ActorsHidden);
            return false;
        }
        Vec2 offset = space == ActorSpace::Screen ? position : Vec2();
        offset.y -= elevation;
        if (space == ActorSpace::World &&
            !renderer.IsVisible(pivot, renderHalfExtent, scale, rotation, offset))
        {
            profiler.Count(PerfCounter::ActorsCulled);
            return false;
        }
        renderer.PushActorTransform(pivot, scale, rotation, offset);
        return true;
    }
} // namespace tutorial
