#include "RpgLootTable.hpp"

#include <fstream>

#include "nlohmann/json.hpp"

namespace bare::editor {

bool RpgLootTableIO::load(const std::filesystem::path& path, RpgLootTable& out_table,
                          std::string& out_error) const {
    std::ifstream file(path);
    if (!file.is_open()) {
        out_error = "Failed to open loot table file";
        return false;
    }

    nlohmann::json j;
    try {
        file >> j;
    } catch (const std::exception&) {
        out_error = "Invalid loot table JSON";
        return false;
    }

    out_table = {};
    out_table.name = j.value("name", "LootTable");
    if (!j.contains("entries") || !j["entries"].is_array()) {
        return true;
    }

    for (const auto& entry_json : j["entries"]) {
        RpgLootEntry entry{};
        entry.item_id = entry_json.value("item_id", "");
        entry.count = entry_json.value("count", 1U);
        entry.weight = entry_json.value("weight", 100U);
        out_table.entries.push_back(entry);
    }
    return true;
}

bool RpgLootTableIO::save(const std::filesystem::path& path, const RpgLootTable& table,
                          std::string& out_error) const {
    nlohmann::json j;
    j["name"] = table.name;
    j["entries"] = nlohmann::json::array();
    for (const RpgLootEntry& entry : table.entries) {
        j["entries"].push_back({{"item_id", entry.item_id},
                                {"count", entry.count},
                                {"weight", entry.weight}});
    }

    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);

    std::ofstream file(path);
    if (!file.is_open()) {
        out_error = "Failed to write loot table file";
        return false;
    }
    file << j.dump(2);
    return true;
}

} // namespace bare::editor