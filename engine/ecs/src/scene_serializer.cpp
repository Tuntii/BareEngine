#include "bare/ecs/scene_serializer.hpp"

#include <unordered_map>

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
                {"asset_path", mesh->asset_path},
            };
        }

        if (const ScriptComponent* script = world.get_script(i)) {
            entity["components"]["Script"] = {
                {"type_name", script->type_name},
            };
        }

        if (const ZoneId* zone = world.get_zone_id(i)) {
            entity["components"]["ZoneId"] = {{"zone_id", zone->zone_id}};
        }

        if (const SpawnPoint* spawn = world.get_spawn_point(i)) {
            entity["components"]["SpawnPoint"] = {
                {"mob_id", spawn->mob_id},
                {"respawn_seconds", spawn->respawn_seconds},
            };
        }

        if (const Portal* portal = world.get_portal(i)) {
            entity["components"]["Portal"] = {
                {"target_zone", portal->target_zone},
                {"target_position", vec3_to_json(portal->target_position)},
                {"trigger_radius", portal->trigger_radius},
            };
        }

        if (const DialogBinding* dialog = world.get_dialog_binding(i)) {
            entity["components"]["DialogBinding"] = {{"dialog_id", dialog->dialog_id}};
        }

        if (const LootBinding* loot = world.get_loot_binding(i)) {
            entity["components"]["LootBinding"] = {{"loot_table", loot->loot_table}};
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

    std::unordered_map<uint32_t, EntityId> id_map;

    for (const auto& entity_json : entity_list) {
        const uint32_t saved_id = entity_json.value("id", 0U);
        const EntityId new_id = world.create_entity(
            entity_json.contains("name") ? entity_json["name"].get<std::string>() : "Entity");
        if (saved_id != 0U) {
            id_map[saved_id] = new_id;
        }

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
            world.add_transform(new_id, transform);
        }

        if (components.contains("MeshRenderer") && components["MeshRenderer"].is_object()) {
            const auto& mesh_json = components["MeshRenderer"];
            MeshRenderer mesh{};
            if (mesh_json.contains("asset_path")) {
                mesh.asset_path = mesh_json["asset_path"].get<std::string>();
            }
            mesh.mesh_handle = kUnloadedMeshHandle;
            world.add_mesh_renderer(new_id, mesh);
        }

        if (components.contains("Script") && components["Script"].is_object()) {
            const auto& script_json = components["Script"];
            ScriptComponent script{};
            if (script_json.contains("type_name")) {
                script.type_name = script_json["type_name"].get<std::string>();
            }
            world.add_script(new_id, script);
        }

        if (components.contains("ZoneId") && components["ZoneId"].is_object()) {
            ZoneId zone{};
            zone.zone_id = components["ZoneId"].value("zone_id", static_cast<uint16_t>(0));
            world.add_zone_id(new_id, zone);
        }

        if (components.contains("SpawnPoint") && components["SpawnPoint"].is_object()) {
            const auto& spawn_json = components["SpawnPoint"];
            SpawnPoint spawn{};
            spawn.mob_id = spawn_json.value("mob_id", 0U);
            spawn.respawn_seconds = spawn_json.value("respawn_seconds", 30.0f);
            world.add_spawn_point(new_id, spawn);
        }

        if (components.contains("Portal") && components["Portal"].is_object()) {
            const auto& portal_json = components["Portal"];
            Portal portal{};
            portal.target_zone = portal_json.value("target_zone", static_cast<uint16_t>(0));
            if (portal_json.contains("target_position")) {
                portal.target_position = vec3_from_json(portal_json["target_position"]);
            }
            portal.trigger_radius = portal_json.value("trigger_radius", 2.0f);
            world.add_portal(new_id, portal);
        }

        if (components.contains("DialogBinding") && components["DialogBinding"].is_object()) {
            DialogBinding binding{};
            binding.dialog_id = components["DialogBinding"].value("dialog_id", "");
            world.add_dialog_binding(new_id, binding);
        }

        if (components.contains("LootBinding") && components["LootBinding"].is_object()) {
            LootBinding binding{};
            binding.loot_table = components["LootBinding"].value("loot_table", "");
            world.add_loot_binding(new_id, binding);
        }
    }

    for (const auto& entity_json : entity_list) {
        if (!entity_json.contains("parent") || !entity_json.contains("id")) {
            continue;
        }
        const uint32_t saved_child = entity_json["id"].get<uint32_t>();
        const uint32_t saved_parent = entity_json["parent"].get<uint32_t>();
        const auto child_it = id_map.find(saved_child);
        const auto parent_it = id_map.find(saved_parent);
        if (child_it != id_map.end() && parent_it != id_map.end()) {
            world.set_parent(child_it->second, parent_it->second);
        }
    }
}

} // namespace bare::ecs