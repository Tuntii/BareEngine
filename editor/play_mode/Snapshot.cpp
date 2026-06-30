#include "Snapshot.hpp"

#include <nlohmann/json.hpp>

#include "bare/ecs/scene_serializer.hpp"
#include "bare/ecs/world.hpp"

namespace bare::editor {

void Snapshot::capture(const bare::ecs::World& world) {
    bare::ecs::SceneSerializer ser;
    data_ = ser.to_json(world).dump();
}

void Snapshot::restore(bare::ecs::World& world) {
    bare::ecs::SceneSerializer ser;
    world.clear();
    ser.from_json(nlohmann::json::parse(data_), world);
}

} // namespace bare::editor