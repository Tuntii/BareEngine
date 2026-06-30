#include "PlayModeHost.hpp"

#include "ScriptRuntime.hpp"

namespace bare::editor {

void PlayModeHost::start(bare::ecs::World& world) {
    snapshot_.capture(world);
    if (script_runtime_ != nullptr) {
        script_runtime_->on_play_start(world);
    }
    mode_ = EditorMode::Running;
}

void PlayModeHost::stop(bare::ecs::World& world) {
    if (script_runtime_ != nullptr) {
        script_runtime_->on_play_stop();
    }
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
}

} // namespace bare::editor