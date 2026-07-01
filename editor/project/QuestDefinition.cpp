#include "QuestDefinition.hpp"

#include <fstream>

#include "nlohmann/json.hpp"

namespace bare::editor {

bool QuestDefinitionIO::load(const std::filesystem::path& path, QuestDefinition& out_quest,
                              std::string& out_error) const {
    std::ifstream file(path);
    if (!file.is_open()) {
        out_error = "Failed to open quest file";
        return false;
    }

    nlohmann::json j;
    try {
        file >> j;
    } catch (const std::exception&) {
        out_error = "Invalid quest JSON";
        return false;
    }

    out_quest = {};
    out_quest.quest_id = j.value("quest_id", "");
    out_quest.title = j.value("title", "");
    if (j.contains("objectives") && j["objectives"].is_array()) {
        for (const auto& obj_json : j["objectives"]) {
            QuestObjectiveDef objective{};
            objective.type = obj_json.value("type", "kill");
            if (obj_json.contains("mob_id")) {
                if (obj_json["mob_id"].is_number_unsigned()) {
                    objective.mob_id = obj_json["mob_id"].get<uint32_t>();
                } else if (obj_json["mob_id"].is_string()) {
                    try {
                        objective.mob_id =
                            static_cast<uint32_t>(std::stoul(obj_json["mob_id"].get<std::string>()));
                    } catch (const std::exception&) {
                        objective.mob_id = 0;
                    }
                }
            }
            objective.count = obj_json.value("count", 1U);
            out_quest.objectives.push_back(objective);
        }
    }
    if (j.contains("rewards") && j["rewards"].is_object()) {
        const auto& rewards_json = j["rewards"];
        out_quest.rewards.xp = rewards_json.value("xp", 0U);
        if (rewards_json.contains("items") && rewards_json["items"].is_array()) {
            for (const auto& item_json : rewards_json["items"]) {
                QuestRewardItem item{};
                item.item_id = item_json.value("item_id", "");
                item.count = item_json.value("count", 1U);
                out_quest.rewards.items.push_back(item);
            }
        }
    }
    if (j.contains("prerequisites") && j["prerequisites"].is_array()) {
        for (const auto& prereq : j["prerequisites"]) {
            out_quest.prerequisites.push_back(prereq.get<std::string>());
        }
    }
    return !out_quest.quest_id.empty();
}

bool QuestDefinitionIO::save(const std::filesystem::path& path, const QuestDefinition& quest,
                             std::string& out_error) const {
    nlohmann::json j;
    j["quest_id"] = quest.quest_id;
    j["title"] = quest.title;
    j["objectives"] = nlohmann::json::array();
    for (const QuestObjectiveDef& objective : quest.objectives) {
        j["objectives"].push_back({{"type", objective.type},
                                   {"mob_id", objective.mob_id},
                                   {"count", objective.count}});
    }
    j["rewards"] = {{"xp", quest.rewards.xp}, {"items", nlohmann::json::array()}};
    for (const QuestRewardItem& item : quest.rewards.items) {
        j["rewards"]["items"].push_back({{"item_id", item.item_id}, {"count", item.count}});
    }
    j["prerequisites"] = quest.prerequisites;

    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);

    std::ofstream file(path);
    if (!file.is_open()) {
        out_error = "Failed to write quest file";
        return false;
    }
    file << j.dump(2);
    return true;
}

} // namespace bare::editor