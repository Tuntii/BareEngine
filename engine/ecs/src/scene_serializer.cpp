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

    for (EntityId i = 0; i < world.slot_count(); ++i) {
        if (!world.is_alive(i)) {
            continue;
        }

        nlohmann::json entity;
        entity["id"] = i + 1;
        entity["name"] = world.get_name(i);
        if (const EntityId parent = world.get_parent(i); parent != kInvalidParent) {
            entity["parent"] = parent + 1;
        }
        entity["components"] = nlohmann::json::object();

        if (const Transform* transform = world.get_transform(i)) {
            entity["components"]["Transform"] = {
                {"position", vec3_to_json(transform->position)},
                {"rotation", vec3_to_json(transform->rotation_euler)},
                {"scale", vec3_to_json(transform->scale)},
            };
        }

        if (const MeshRenderer* mesh = world.get_mesh_renderer(i)) {
            entity["components"]["MeshRenderer"] = {
                {"mesh_handle", mesh->mesh_handle},
                {"asset_path", mesh->asset_path},
            };
        }

        if (const ScriptComponent* script = world.get_script(i)) {
            entity["components"]["Script"] = {
                {"type_name", script->type_name},
            };
        }

        j["entities"].push_back(entity);
    }

    return j;
}

void SceneSerializer::from_json(const nlohmann::json& j, World& world) {
    world.clear();
    if (!j.contains("entities") || !j["entities"].is_array()) {
        return;
    }

    std::vector<nlohmann::json> entity_list;
    for (const auto& entity_json : j["entities"]) {
        entity_list.push_back(entity_json);
    }

    for (const auto& entity_json : entity_list) {
        const EntityId id = world.create_entity(
            entity_json.contains("name") ? entity_json["name"].get<std::string>() : "Entity");

        if (!entity_json.contains("components") || !entity_json["components"].is_object()) {
            continue;
        }

        const auto& components = entity_json["components"];
        if (components.contains("Transform") && components["Transform"].is_object()) {
            const auto& transform_json = components["Transform"];
            Transform transform{};
            if (transform_json.contains("position")) {
                transform.position = vec3_from_json(transform_json["position"]);
            }
            if (transform_json.contains("rotation")) {
                transform.rotation_euler = vec3_from_json(transform_json["rotation"]);
            }
            if (transform_json.contains("scale")) {
                transform.scale = vec3_from_json(transform_json["scale"]);
            }
            world.add_transform(id, transform);
        }

        if (components.contains("MeshRenderer") && components["MeshRenderer"].is_object()) {
            const auto& mesh_json = components["MeshRenderer"];
            MeshRenderer mesh{};
            if (mesh_json.contains("asset_path")) {
                mesh.asset_path = mesh_json["asset_path"].get<std::string>();
            }
            mesh.mesh_handle = 0;
            world.add_mesh_renderer(id, mesh);
        }

        if (components.contains("Script") && components["Script"].is_object()) {
            const auto& script_json = components["Script"];
            ScriptComponent script{};
            if (script_json.contains("type_name")) {
                script.type_name = script_json["type_name"].get<std::string>();
            }
            world.add_script(id, script);
        }
    }

    for (const auto& entity_json : entity_list) {
        if (!entity_json.contains("parent")) {
            continue;
        }
        const EntityId child = entity_json["id"].get<uint32_t>() - 1;
        const EntityId parent = entity_json["parent"].get<uint32_t>() - 1;
        if (world.is_alive(child) && world.is_alive(parent)) {
            world.set_parent(child, parent);
        }
    }
}

} // namespace bare::ecs