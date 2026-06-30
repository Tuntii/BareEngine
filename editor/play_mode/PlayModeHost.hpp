#pragma once

#include "Snapshot.hpp"

#include "bare/ecs/world.hpp"

namespace bare::scripting {
class ScriptRuntime;
}

namespace bare::editor {

enum class EditorMode { Edit, Running };

class PlayModeHost {
public:
    void set_script_runtime(bare::scripting::ScriptRuntime* runtime) { script_runtime_ = runtime; }

    void start(bare::ecs::World& world);
    void stop(bare::ecs::World& world);
    void update(bare::ecs::World& world, float dt);

    EditorMode mode() const { return mode_; }
    bool is_running() const { return mode_ == EditorMode::Running; }

private:
    Snapshot snapshot_;
    EditorMode mode_ = EditorMode::Edit;
    bare::scripting::ScriptRuntime* script_runtime_ = nullptr;
};

} // namespace bare::editor