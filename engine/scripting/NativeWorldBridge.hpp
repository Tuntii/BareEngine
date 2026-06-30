#pragma once

#include <cstdint>

namespace bare::ecs {
class World;
}

namespace bare::scripting {

struct NativeScriptApi {
    void (*translate_entity)(uint32_t entity_id, float dx, float dy, float dz);
};

void set_active_world(bare::ecs::World* world);
NativeScriptApi make_native_script_api();

} // namespace bare::scripting