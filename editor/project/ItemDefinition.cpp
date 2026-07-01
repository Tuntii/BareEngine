#include "ItemDefinition.hpp"

#include <fstream>

#include "nlohmann/json.hpp"

namespace bare::editor {

bool ItemDefinitionIO::load(const std::filesystem::path& path, ItemDefinition& out_item,
                            std::string& out_error) const {
    std::ifstream file(path);
    if (!file.is_open()) {
        out_error = "Failed to open item file";
        return false;
    }

    nlohmann::json j;
    try {
        file >> j;
    } catch (const std::exception&) {
        out_error = "Invalid item JSON";
        return false;
    }

    out_item = {};
    out_item.item_id = j.value("item_id", "");
    out_item.name = j.value("name", "");
    out_item.type = j.value("type", "");
    out_item.stat_value = j.value("stat_value", 0.0f);
    out_item.effect_type = j.value("effect_type", "");
    if (j.contains("stats") && j["stats"].is_object()) {
        out_item.stat_value = j["stats"].value("heal", out_item.stat_value);
        if (out_item.effect_type.empty()) {
            out_item.effect_type = "heal";
        }
    }
    return !out_item.item_id.empty();
}

bool ItemDefinitionIO::save(const std::filesystem::path& path, const ItemDefinition& item,
                            std::string& out_error) const {
    nlohmann::json j;
    j["item_id"] = item.item_id;
    j["name"] = item.name;
    j["type"] = item.type;
    j["stat_value"] = item.stat_value;
    j["effect_type"] = item.effect_type;
    if (item.effect_type == "heal") {
        j["stats"] = {{"heal", item.stat_value}};
    }

    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);

    std::ofstream file(path);
    if (!file.is_open()) {
        out_error = "Failed to write item file";
        return false;
    }
    file << j.dump(2);
    return true;
}

} // namespace bare::editor