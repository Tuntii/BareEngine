#include "NativeWorldBridge.hpp"

#include "bare/ecs/world.hpp"

namespace bare::scripting {
namespace {

bare::ecs::World* g_active_world = nullptr;

void translate_entity(uint32_t entity_id, float dx, float dy, float dz) {
    if (g_active_world == nullptr) {
        return;
    }
    if (bare::ecs::Transform* transform = g_active_world->get_transform(entity_id)) {
        transform->position.x += dx;
        transform->position.y += dy;
        transform->position.z += dz;
    }
}

} // namespace

void set_active_world(bare::ecs::World* world) {
    g_active_world = world;
}

NativeScriptApi make_native_script_api() {
    return NativeScriptApi{translate_entity};
}

} // namespace bare::scripting