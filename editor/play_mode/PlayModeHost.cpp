#include "PlayModeHost.hpp"

#include "Project.hpp"
#include "ScriptRuntime.hpp"

namespace bare::editor {

bool PlayModeHost::start(bare::ecs::World& world) {
    snapshot_.capture(world);

    bool zone_ok = true;
    if (project_ != nullptr) {
        uint16_t start_zone = 1;
        const bare::ecs::EntityId player = world.find_entity_by_name("Player");
        if (player != bare::ecs::kInvalidEntity) {
            if (const bare::ecs::ZoneId* zone = world.get_zone_id(player)) {
                start_zone = zone->zone_id;
            }
        }
        zone_ok = zone_manager_.start(*project_, world, start_zone);
    }

    if (!zone_ok) {
        zone_manager_.reset();
        snapshot_.restore(world);
        return false;
    }

    if (script_runtime_ != nullptr) {
        script_runtime_->on_play_start(world);
    }
    mode_ = EditorMode::Running;
    return true;
}

void PlayModeHost::stop(bare::ecs::World& world) {
    if (script_runtime_ != nullptr) {
        script_runtime_->on_play_stop();
    }
    zone_manager_.reset();
    snapshot_.restore(world);
    mode_ = EditorMode::Edit;
}

void PlayModeHost::update(bare::ecs::World& world, float dt) {
    if (mode_ != EditorMode::Running) {
        return;
    }

    if (script_runtime_ != nullptr) {
        script_runtime_->update(world, dt);
    }

    if (project_ != nullptr) {
        zone_manager_.update(*project_, world, dt);
    }
}

} // namespace bare::editor