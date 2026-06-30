#pragma once

#include <memory>
#include <string>

#include "bare/ecs/world.hpp"

namespace bare::scripting {

class ScriptRuntime {
public:
    ScriptRuntime();
    ~ScriptRuntime();

    bool initialize(const std::string& script_dir);
    void shutdown();

    bool on_play_start(bare::ecs::World& world);
    void on_play_stop();
    void update(bare::ecs::World& world, float dt);

    const std::string& last_error() const { return last_error_; }

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    std::string last_error_;
    bool initialized_ = false;
};

} // namespace bare::scripting