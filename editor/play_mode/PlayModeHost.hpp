#pragma once

#include "Snapshot.hpp"

#include "bare/ecs/world.hpp"

namespace bare::editor {

enum class EditorMode { Edit, Running };

class PlayModeHost {
public:
    void start(bare::ecs::World& world);
    void stop(bare::ecs::World& world);
    void update(bare::ecs::World& world, float dt);

    EditorMode mode() const { return mode_; }
    bool is_running() const { return mode_ == EditorMode::Running; }

private:
    Snapshot snapshot_;
    EditorMode mode_ = EditorMode::Edit;
};

} // namespace bare::editor