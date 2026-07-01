#pragma once

#include "RpgPlayManager.hpp"
#include "Snapshot.hpp"
#include "ZonePlayManager.hpp"

#include "bare/ecs/world.hpp"

namespace bare::scripting {
class ScriptRuntime;
}

namespace bare::editor {

class Project;

enum class EditorMode { Edit, Running };

class PlayModeHost {
public:
    void set_script_runtime(bare::scripting::ScriptRuntime* runtime) { script_runtime_ = runtime; }
    void set_project(Project* project) { project_ = project; }

    bool start(bare::ecs::World& world);
    void stop(bare::ecs::World& world);
    void update(bare::ecs::World& world, float dt);

    EditorMode mode() const { return mode_; }
    bool is_running() const { return mode_ == EditorMode::Running; }
    ZonePlayManager& zone_manager() { return zone_manager_; }
    const ZonePlayManager& zone_manager() const { return zone_manager_; }
    RpgPlayManager& rpg_manager() { return rpg_manager_; }
    const RpgPlayManager& rpg_manager() const { return rpg_manager_; }

    void notify_mob_killed(bare::ecs::World& world, bare::ecs::EntityId mob);

private:
    Snapshot snapshot_;
    ZonePlayManager zone_manager_;
    RpgPlayManager rpg_manager_;
    EditorMode mode_ = EditorMode::Edit;
    bare::scripting::ScriptRuntime* script_runtime_ = nullptr;
    Project* project_ = nullptr;
};

} // namespace bare::editor