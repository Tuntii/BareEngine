#include "bare/ecs/world.hpp"

#include <algorithm>

namespace bare::ecs {

EntityId World::create_entity(const std::string& name) {
    const EntityId id = static_cast<EntityId>(slots_.size());
    EntitySlot slot{};
    slot.alive = true;
    slot.name = name;
    slots_.push_back(std::move(slot));
    return id;
}

bool World::is_alive(EntityId id) const {
    return id < slots_.size() && slots_[id].alive;
}

void World::remove_from_parent(EntityId child) {
    if (child >= slots_.size()) {
        return;
    }
    const EntityId parent = slots_[child].parent;
    if (parent == kInvalidParent || parent >= slots_.size()) {
        slots_[child].parent = kInvalidParent;
        return;
    }
    auto& siblings = slots_[parent].children;
    siblings.erase(std::remove(siblings.begin(), siblings.end(), child), siblings.end());
    slots_[child].parent = kInvalidParent;
}

void World::destroy_entity(EntityId id) {
    if (!is_alive(id)) {
        return;
    }

    for (EntityId child : slots_[id].children) {
        if (is_alive(child)) {
            slots_[child].parent = kInvalidParent;
        }
    }

    remove_from_parent(id);
    slots_[id].alive = false;
    slots_[id].children.clear();
    slots_[id].has_transform = false;
    slots_[id].has_mesh = false;
    slots_[id].has_script = false;
}

void World::set_name(EntityId id, const std::string& name) {
    if (!is_alive(id)) {
        return;
    }
    slots_[id].name = name;
}

const std::string& World::get_name(EntityId id) const {
    static const std::string kEmpty;
    if (!is_alive(id)) {
        return kEmpty;
    }
    return slots_[id].name;
}

void World::set_parent(EntityId child, EntityId parent) {
    if (!is_alive(child)) {
        return;
    }
    if (parent != kInvalidParent && !is_alive(parent)) {
        return;
    }
    if (parent == child) {
        return;
    }
    remove_from_parent(child);
    slots_[child].parent = parent;
    if (parent != kInvalidParent) {
        slots_[parent].children.push_back(child);
    }
}

EntityId World::get_parent(EntityId id) const {
    if (!is_alive(id)) {
        return kInvalidParent;
    }
    return slots_[id].parent;
}

const std::vector<EntityId>& World::get_children(EntityId id) const {
    static const std::vector<EntityId> kEmpty;
    if (!is_alive(id)) {
        return kEmpty;
    }
    return slots_[id].children;
}

std::vector<EntityId> World::get_root_entities() const {
    std::vector<EntityId> roots;
    for (EntityId i = 0; i < slots_.size(); ++i) {
        if (!is_alive(i)) {
            continue;
        }
        if (slots_[i].parent == kInvalidParent || !is_alive(slots_[i].parent)) {
            roots.push_back(i);
        }
    }
    return roots;
}

void World::add_transform(EntityId id, const Transform& t) {
    if (!is_alive(id)) {
        return;
    }
    slots_[id].transform = t;
    slots_[id].has_transform = true;
}

Transform* World::get_transform(EntityId id) {
    return const_cast<Transform*>(static_cast<const World*>(this)->get_transform(id));
}

const Transform* World::get_transform(EntityId id) const {
    if (!is_alive(id) || !slots_[id].has_transform) {
        return nullptr;
    }
    return &slots_[id].transform;
}

void World::add_mesh_renderer(EntityId id, const MeshRenderer& mesh) {
    if (!is_alive(id)) {
        return;
    }
    slots_[id].mesh_renderer = mesh;
    slots_[id].has_mesh = true;
}

MeshRenderer* World::get_mesh_renderer(EntityId id) {
    return const_cast<MeshRenderer*>(static_cast<const World*>(this)->get_mesh_renderer(id));
}

const MeshRenderer* World::get_mesh_renderer(EntityId id) const {
    if (!is_alive(id) || !slots_[id].has_mesh) {
        return nullptr;
    }
    return &slots_[id].mesh_renderer;
}

void World::add_script(EntityId id, const ScriptComponent& script) {
    if (!is_alive(id)) {
        return;
    }
    slots_[id].script = script;
    slots_[id].has_script = true;
}

ScriptComponent* World::get_script(EntityId id) {
    return const_cast<ScriptComponent*>(static_cast<const World*>(this)->get_script(id));
}

const ScriptComponent* World::get_script(EntityId id) const {
    if (!is_alive(id) || !slots_[id].has_script) {
        return nullptr;
    }
    return &slots_[id].script;
}

EntityId World::find_entity_by_name(const std::string& name) const {
    for (EntityId i = 0; i < slots_.size(); ++i) {
        if (is_alive(i) && slots_[i].name == name) {
            return i;
        }
    }
    return kInvalidEntity;
}

uint32_t World::entity_count() const {
    uint32_t count = 0;
    for (const auto& slot : slots_) {
        if (slot.alive) {
            ++count;
        }
    }
    return count;
}

uint32_t World::slot_count() const {
    return static_cast<uint32_t>(slots_.size());
}

void World::clear() {
    slots_.clear();
}

void World::tick(float dt) {
    (void)dt;
}

} // namespace bare::ecs