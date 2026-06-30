#include "SpawnTable.hpp"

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

bool SpawnTableIO::load(const std::filesystem::path& path, SpawnTable& out_table,
                        std::string& out_error) const {
    std::ifstream file(path);
    if (!file.is_open()) {
        out_error = "Failed to open spawn table";
        return false;
    }

    nlohmann::json j;
    try {
        file >> j;
    } catch (const std::exception&) {
        out_error = "Invalid spawn table JSON";
        return false;
    }

    out_table = {};
    out_table.name = j.value("name", "SpawnTable");
    if (!j.contains("spawns") || !j["spawns"].is_array()) {
        return true;
    }

    for (const auto& spawn_json : j["spawns"]) {
        SpawnEntry entry{};
        entry.mob_id = spawn_json.value("mob_id", 0U);
        entry.count = spawn_json.value("count", 1U);
        if (spawn_json.contains("position")) {
            entry.position = vec3_from_json(spawn_json["position"]);
        }
        entry.respawn_seconds = spawn_json.value("respawn_seconds", 30.0f);
        out_table.spawns.push_back(entry);
    }
    return true;
}

bool SpawnTableIO::save(const std::filesystem::path& path, const SpawnTable& table,
                        std::string& out_error) const {
    nlohmann::json j;
    j["name"] = table.name;
    j["spawns"] = nlohmann::json::array();
    for (const auto& entry : table.spawns) {
        j["spawns"].push_back({
            {"mob_id", entry.mob_id},
            {"count", entry.count},
            {"position", vec3_to_json(entry.position)},
            {"respawn_seconds", entry.respawn_seconds},
        });
    }

    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);

    std::ofstream file(path);
    if (!file.is_open()) {
        out_error = "Failed to write spawn table";
        return false;
    }
    file << j.dump(2);
    return true;
}

} // namespace bare::editor