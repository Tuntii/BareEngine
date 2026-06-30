#pragma once

#include <cstdint>
#include <vector>

#include "bare/core/types.hpp"

namespace bare::ecs {

using EntityId = uint32_t;

struct Transform {
    bare::core::Vec3 position;
    bare::core::Vec3 scale{1, 1, 1};
};

class World {
public:
    EntityId create_entity();
    void add_transform(EntityId id, const Transform& t);
    Transform* get_transform(EntityId id);
    const Transform* get_transform(EntityId id) const;
    uint32_t entity_count() const;
    void clear();
    void tick(float dt);

private:
    std::vector<Transform> transforms_;
    std::vector<EntityId> entities_;
};

} // namespace bare::ecs