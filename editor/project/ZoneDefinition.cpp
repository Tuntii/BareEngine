#include "ZoneDefinition.hpp"

#include <fstream>

#include "nlohmann/json.hpp"

namespace bare::editor {
namespace {

bare::core::Vec3 vec3_from_json(const nlohmann::json& j) {
    bare::core::Vec3 v{};
    if (j.is_array() && j.size() >= 3) {
        v.x = j[0].get<float>();
        v.y = j[1].get<float>();
        v.z = j[2].get<float>();
    }
    return v;
}

nlohmann::json vec3_to_json(const bare::core::Vec3& v) {
    return nlohmann::json::array({v.x, v.y, v.z});
}

} // namespace

bool ZoneDefinitionIO::load(const std::filesystem::path& path, ZoneDefinition& out_def,
                            std::string& out_error) const {
    std::ifstream file(path);
    if (!file.is_open()) {
        out_error = "Failed to open zone file";
        return false;
    }

    nlohmann::json j;
    try {
        file >> j;
    } catch (const std::exception&) {
        out_error = "Invalid zone JSON";
        return false;
    }

    out_def = {};
    out_def.zone_id = j.value("zone_id", static_cast<uint16_t>(0));
    out_def.name = j.value("name", "Zone");
    if (j.contains("bounds") && j["bounds"].is_object()) {
        const auto& bounds = j["bounds"];
        if (bounds.contains("min")) {
            out_def.bounds.min = vec3_from_json(bounds["min"]);
        }
        if (bounds.contains("max")) {
            out_def.bounds.max = vec3_from_json(bounds["max"]);
        }
    }
    out_def.terrain_path = j.value("terrain", "");
    out_def.scene_path = j.value("scene", "");
    if (j.contains("spawn_tables") && j["spawn_tables"].is_array()) {
        for (const auto& entry : j["spawn_tables"]) {
            out_def.spawn_tables.push_back(entry.get<std::string>());
        }
    }
    if (j.contains("portals") && j["portals"].is_array()) {
        for (const auto& portal_json : j["portals"]) {
            ZonePortalDef portal{};
            portal.id = portal_json.value("id", "");
            if (portal_json.contains("position")) {
                portal.position = vec3_from_json(portal_json["position"]);
            }
            portal.target_zone = portal_json.value("target_zone", static_cast<uint16_t>(0));
            if (portal_json.contains("target_position")) {
                portal.target_position = vec3_from_json(portal_json["target_position"]);
            }
            out_def.portals.push_back(portal);
        }
    }
    return true;
}

bool ZoneDefinitionIO::save(const std::filesystem::path& path, const ZoneDefinition& def,
                            std::string& out_error) const {
    nlohmann::json j;
    j["zone_id"] = def.zone_id;
    j["name"] = def.name;
    j["bounds"] = {
        {"min", vec3_to_json(def.bounds.min)},
        {"max", vec3_to_json(def.bounds.max)},
    };
    j["terrain"] = def.terrain_path;
    if (!def.scene_path.empty()) {
        j["scene"] = def.scene_path;
    }
    j["spawn_tables"] = def.spawn_tables;
    j["portals"] = nlohmann::json::array();
    for (const auto& portal : def.portals) {
        j["portals"].push_back({
            {"id", portal.id},
            {"position", vec3_to_json(portal.position)},
            {"target_zone", portal.target_zone},
            {"target_position", vec3_to_json(portal.target_position)},
        });
    }

    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);

    std::ofstream file(path);
    if (!file.is_open()) {
        out_error = "Failed to write zone file";
        return false;
    }
    file << j.dump(2);
    return true;
}

} // namespace bare::editor