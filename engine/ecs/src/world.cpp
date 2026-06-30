#include "bare/ecs/world.hpp"

namespace bare::ecs {

EntityId World::create_entity() {
    const EntityId id = static_cast<EntityId>(entities_.size());
    entities_.push_back(id);
    return id;
}

void World::add_transform(EntityId id, const Transform& t) {
    if (id >= entities_.size()) {
        return;
    }
    if (transforms_.size() <= id) {
        transforms_.resize(id + 1);
    }
    transforms_[id] = t;
}

Transform* World::get_transform(EntityId id) {
    return const_cast<Transform*>(static_cast<const World*>(this)->get_transform(id));
}

const Transform* World::get_transform(EntityId id) const {
    if (id >= transforms_.size()) {
        return nullptr;
    }
    return &transforms_[id];
}

uint32_t World::entity_count() const {
    return static_cast<uint32_t>(entities_.size());
}

void World::clear() {
    transforms_.clear();
    entities_.clear();
}

void World::tick(float dt) {
    for (auto& transform : transforms_) {
        transform.position.x += dt;
        transform.position.y += dt;
        transform.position.z += dt;
    }
}

} // namespace bare::ecs