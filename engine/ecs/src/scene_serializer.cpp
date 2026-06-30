#include "bare/ecs/scene_serializer.hpp"

namespace bare::ecs {

namespace {

nlohmann::json vec3_to_json(const bare::core::Vec3& v) {
    return nlohmann::json::array({v.x, v.y, v.z});
}

bare::core::Vec3 vec3_from_json(const nlohmann::json& j) {
    bare::core::Vec3 v{};
    if (j.is_array() && j.size() >= 3) {
        v.x = j[0].get<float>();
        v.y = j[1].get<float>();
        v.z = j[2].get<float>();
    }
    return v;
}

} // namespace

nlohmann::json SceneSerializer::to_json(const World& world) {
    nlohmann::json j;
    j["version"] = 1;
    j["entities"] = nlohmann::json::array();

    for (uint32_t i = 0; i < world.entity_count(); ++i) {
        nlohmann::json entity;
        entity["id"] = i + 1;
        entity["name"] = "Entity";
        entity["components"] = nlohmann::json::object();

        if (const Transform* transform = world.get_transform(i)) {
            entity["components"]["Transform"] = {
                {"position", vec3_to_json(transform->position)},
                {"scale", vec3_to_json(transform->scale)},
            };
        }

        j["entities"].push_back(entity);
    }

    return j;
}

void SceneSerializer::from_json(const nlohmann::json& j, World& world) {
    if (!j.contains("entities") || !j["entities"].is_array()) {
        return;
    }

    for (const auto& entity_json : j["entities"]) {
        const EntityId id = world.create_entity();

        if (!entity_json.contains("components") || !entity_json["components"].is_object()) {
            continue;
        }

        const auto& components = entity_json["components"];
        if (!components.contains("Transform") || !components["Transform"].is_object()) {
            continue;
        }

        const auto& transform_json = components["Transform"];
        Transform transform{};

        if (transform_json.contains("position")) {
            transform.position = vec3_from_json(transform_json["position"]);
        }
        if (transform_json.contains("scale")) {
            transform.scale = vec3_from_json(transform_json["scale"]);
        }

        world.add_transform(id, transform);
    }
}

} // namespace bare::ecs