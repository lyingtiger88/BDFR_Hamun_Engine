// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <Hamun/World/World.hpp>
#include <string>
#include <utility>

namespace Hamun::World {

// Lightweight, non-owning handle. The World owns the entity and its components.
class GameObject {
public:
    GameObject() noexcept = default;
    GameObject(World& world, EntityId id) noexcept : world_(&world), id_(id) {}

    [[nodiscard]] static GameObject Create(
        World& world, std::string name, EntityId parent = InvalidEntity)
    {
        return GameObject(world, world.CreateEntity(std::move(name), parent));
    }

    [[nodiscard]] bool IsValid() const noexcept
    {
        return world_ != nullptr && id_ != InvalidEntity &&
               world_->Find(id_) != nullptr;
    }
    explicit operator bool() const noexcept { return IsValid(); }
    [[nodiscard]] EntityId Id() const noexcept { return id_; }

    [[nodiscard]] EntityRecord* Record() noexcept
    {
        return IsValid() ? world_->Find(id_) : nullptr;
    }
    [[nodiscard]] const EntityRecord* Record() const noexcept
    {
        return IsValid() ? world_->Find(id_) : nullptr;
    }
    [[nodiscard]] TransformComponent* Transform() noexcept
    {
        auto* record = Record();
        return record ? &record->transform : nullptr;
    }
    [[nodiscard]] const TransformComponent* Transform() const noexcept
    {
        const auto* record = Record();
        return record ? &record->transform : nullptr;
    }

    bool SetParent(EntityId parent)
    {
        return IsValid() && world_->SetParent(id_, parent);
    }
    bool SetTransform(const TransformComponent& value)
    {
        return IsValid() && world_->SetTransform(id_, value);
    }
    bool SetMesh(MeshComponent value)
    {
        return IsValid() && world_->SetMesh(id_, std::move(value));
    }
    bool RemoveMesh()
    {
        return IsValid() && world_->RemoveMesh(id_);
    }
    bool SetMaterial(MaterialComponent value)
    {
        return IsValid() && world_->SetMaterial(id_, std::move(value));
    }
    bool RemoveMaterial()
    {
        return IsValid() && world_->RemoveMaterial(id_);
    }
    bool Destroy()
    {
        if (!IsValid() || !world_->DestroyEntity(id_))
            return false;
        world_ = nullptr;
        id_ = InvalidEntity;
        return true;
    }

private:
    World* world_ = nullptr;
    EntityId id_ = InvalidEntity;
};

} // namespace Hamun::World
