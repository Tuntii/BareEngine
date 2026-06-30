#pragma once

#include <nlohmann/json.hpp>

#include "bare/ecs/world.hpp"

namespace bare::ecs {

class SceneSerializer {
public:
    nlohmann::json to_json(const World& world);
    void from_json(const nlohmann::json& j, World& world);
};

} // namespace bare::ecs