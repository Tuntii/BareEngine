#include "PlayModeHost.hpp"

namespace bare::editor {

void PlayModeHost::start(bare::ecs::World& world) {
    snapshot_.capture(world);
    mode_ = EditorMode::Running;
}

void PlayModeHost::stop(bare::ecs::World& world) {
    snapshot_.restore(world);
    mode_ = EditorMode::Edit;
}

void PlayModeHost::update(bare::ecs::World& world, float dt) {
    if (mode_ != EditorMode::Running) {
        return;
    }

    world.tick(dt);
    // Script update loop stub — CoreCLR script dispatch wired in a later task.
}

} // namespace bare::editor