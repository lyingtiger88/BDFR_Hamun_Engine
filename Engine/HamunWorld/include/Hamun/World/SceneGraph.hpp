// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <Hamun/World/World.hpp>
#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace Hamun::World {

// Row-major storage with row-vector transforms. Translation is m[12..14],
// matching the flat glTF matrices consumed by Hamun's renderer.
struct SceneNodeSnapshot {
    EntityId id = InvalidEntity;
    EntityId parent = InvalidEntity;
    std::size_t depth = 0;
    std::array<double, 16> worldMatrix{
        1.0, 0.0, 0.0, 0.0,
        0.0, 1.0, 0.0, 0.0,
        0.0, 0.0, 1.0, 0.0,
        0.0, 0.0, 0.0, 1.0
    };
};

class SceneGraph {
public:
    explicit SceneGraph(const World& world) noexcept : world_(world) {}
    [[nodiscard]] bool BuildSnapshot(
        std::vector<SceneNodeSnapshot>& output,
        std::string* error = nullptr) const;
private:
    const World& world_;
};

} // namespace Hamun::World
