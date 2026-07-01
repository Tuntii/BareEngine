#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace bare::editor {

struct QuestObjectiveDef {
    std::string type;
    uint32_t mob_id = 0;
    uint32_t count = 1;
};

struct QuestRewardItem {
    std::string item_id;
    uint32_t count = 1;
};

struct QuestRewards {
    uint32_t xp = 0;
    std::vector<QuestRewardItem> items;
};

struct QuestDefinition {
    std::string quest_id;
    std::string title;
    std::vector<QuestObjectiveDef> objectives;
    QuestRewards rewards;
    std::vector<std::string> prerequisites;
};

class QuestDefinitionIO {
public:
    bool load(const std::filesystem::path& path, QuestDefinition& out_quest,
              std::string& out_error) const;
    bool save(const std::filesystem::path& path, const QuestDefinition& quest,
              std::string& out_error) const;
};

} // namespace bare::editor