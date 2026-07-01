#pragma once

#include <filesystem>
#include <string>

#include "DialogDefinition.hpp"
#include "ItemDefinition.hpp"
#include "Project.hpp"
#include "QuestDefinition.hpp"
#include "RpgLootTable.hpp"
#include "SkillDefinition.hpp"
#include "ZoneDefinition.hpp"
#include "bare/ecs/world.hpp"

namespace bare::editor {

struct RpgAuthoringState {
    ItemDefinition item{};
    SkillDefinition skill{};
    DialogDefinition dialog{};
    QuestDefinition quest{};
    RpgLootTable loot_table{};
    std::string loot_table_name;
};

std::filesystem::path item_json_path(const Project& project, const std::string& item_id);
std::filesystem::path skill_json_path(const Project& project, const std::string& skill_id);
std::filesystem::path dialog_json_path(const Project& project, const std::string& dialog_id);
std::filesystem::path quest_json_path(const Project& project, const std::string& quest_id);
std::filesystem::path loot_table_json_path(const Project& project, const std::string& table_name);

std::string loot_table_rel_path(const std::string& table_name);
std::string loot_table_name_from_rel(const std::string& rel_path);

bool persist_item_definition(const Project& project, const ItemDefinition& item,
                             std::string& out_error);
bool persist_skill_definition(const Project& project, const SkillDefinition& skill,
                              std::string& out_error);
bool persist_dialog_definition(const Project& project, const DialogDefinition& dialog,
                               std::string& out_error);
bool persist_quest_definition(const Project& project, const QuestDefinition& quest,
                              std::string& out_error);
bool persist_loot_table(const Project& project, const std::string& table_name,
                        const RpgLootTable& table, std::string& out_error);

bool load_item_definition(const Project& project, const std::string& item_id,
                          ItemDefinition& out_item, std::string& out_error);
bool load_skill_definition(const Project& project, const std::string& skill_id,
                           SkillDefinition& out_skill, std::string& out_error);
bool load_dialog_definition(const Project& project, const std::string& dialog_id,
                            DialogDefinition& out_dialog, std::string& out_error);
bool load_quest_definition(const Project& project, const std::string& quest_id,
                           QuestDefinition& out_quest, std::string& out_error);
bool load_loot_table(const Project& project, const std::string& table_name,
                     RpgLootTable& out_table, std::string& out_error);

bool persist_editor_item_and_skill(const Project& project, const ItemDefinition& item,
                                   const SkillDefinition& skill, std::string& out_error);
bool load_editor_item_and_skill(const Project& project, const std::string& item_id,
                                const std::string& skill_id, ItemDefinition& out_item,
                                SkillDefinition& out_skill, std::string& out_error);

bool persist_rpg_authoring_state(const Project& project, const RpgAuthoringState& state,
                                 std::string& out_error);
bool load_rpg_authoring_state(const Project& project, const RpgAuthoringState& ids,
                              RpgAuthoringState& out_state, std::string& out_error);

bool persist_dialog_play_zone(const Project& project, const std::string& dialog_id,
                              std::string& out_error);

void bind_dialog_to_entity(bare::ecs::World& world, bare::ecs::EntityId entity,
                           const std::string& dialog_id);
void bind_loot_table_to_entity(bare::ecs::World& world, bare::ecs::EntityId entity,
                               const std::string& loot_table_name);

} // namespace bare::editor