#include "RpgAuthoring.hpp"

#include "ZoneDefinition.hpp"
#include "ZoneWorldSync.hpp"

#include "ZoneAuthoring.hpp"

namespace bare::editor {

std::filesystem::path item_json_path(const Project& project, const std::string& item_id) {
    return project.data().root / project.data().data_root / "items" / (item_id + ".json");
}

std::filesystem::path skill_json_path(const Project& project, const std::string& skill_id) {
    return project.data().root / project.data().data_root / "skills" / (skill_id + ".json");
}

std::filesystem::path dialog_json_path(const Project& project, const std::string& dialog_id) {
    return project.data().root / project.data().data_root / "dialogs" / (dialog_id + ".json");
}

std::filesystem::path quest_json_path(const Project& project, const std::string& quest_id) {
    return project.data().root / project.data().data_root / "quests" / (quest_id + ".json");
}

std::filesystem::path loot_table_json_path(const Project& project, const std::string& table_name) {
    return project.data().root / project.data().data_root / "loot" / (table_name + ".json");
}

std::string loot_table_rel_path(const std::string& table_name) {
    return (std::filesystem::path("data") / "loot" / (table_name + ".json")).generic_string();
}

std::string loot_table_name_from_rel(const std::string& rel_path) {
    const std::filesystem::path path(rel_path);
    std::string stem = path.stem().string();
    if (!stem.empty()) {
        return stem;
    }
    return rel_path;
}

bool persist_item_definition(const Project& project, const ItemDefinition& item,
                             std::string& out_error) {
    ItemDefinitionIO io;
    return io.save(item_json_path(project, item.item_id), item, out_error);
}

bool persist_skill_definition(const Project& project, const SkillDefinition& skill,
                              std::string& out_error) {
    SkillDefinitionIO io;
    return io.save(skill_json_path(project, skill.skill_id), skill, out_error);
}

bool persist_dialog_definition(const Project& project, const DialogDefinition& dialog,
                               std::string& out_error) {
    DialogDefinitionIO io;
    return io.save(dialog_json_path(project, dialog.dialog_id), dialog, out_error);
}

bool persist_quest_definition(const Project& project, const QuestDefinition& quest,
                              std::string& out_error) {
    QuestDefinitionIO io;
    return io.save(quest_json_path(project, quest.quest_id), quest, out_error);
}

bool persist_loot_table(const Project& project, const std::string& table_name,
                        const RpgLootTable& table, std::string& out_error) {
    RpgLootTableIO io;
    return io.save(loot_table_json_path(project, table_name), table, out_error);
}

bool load_item_definition(const Project& project, const std::string& item_id,
                          ItemDefinition& out_item, std::string& out_error) {
    ItemDefinitionIO io;
    return io.load(item_json_path(project, item_id), out_item, out_error);
}

bool load_skill_definition(const Project& project, const std::string& skill_id,
                           SkillDefinition& out_skill, std::string& out_error) {
    SkillDefinitionIO io;
    return io.load(skill_json_path(project, skill_id), out_skill, out_error);
}

bool load_dialog_definition(const Project& project, const std::string& dialog_id,
                            DialogDefinition& out_dialog, std::string& out_error) {
    DialogDefinitionIO io;
    return io.load(dialog_json_path(project, dialog_id), out_dialog, out_error);
}

bool load_quest_definition(const Project& project, const std::string& quest_id,
                           QuestDefinition& out_quest, std::string& out_error) {
    QuestDefinitionIO io;
    return io.load(quest_json_path(project, quest_id), out_quest, out_error);
}

bool load_loot_table(const Project& project, const std::string& table_name,
                     RpgLootTable& out_table, std::string& out_error) {
    RpgLootTableIO io;
    return io.load(loot_table_json_path(project, table_name), out_table, out_error);
}

bool persist_editor_item_and_skill(const Project& project, const ItemDefinition& item,
                                   const SkillDefinition& skill, std::string& out_error) {
    return persist_item_definition(project, item, out_error) &&
           persist_skill_definition(project, skill, out_error);
}

bool load_editor_item_and_skill(const Project& project, const std::string& item_id,
                                const std::string& skill_id, ItemDefinition& out_item,
                                SkillDefinition& out_skill, std::string& out_error) {
    return load_item_definition(project, item_id, out_item, out_error) &&
           load_skill_definition(project, skill_id, out_skill, out_error);
}

bool persist_rpg_authoring_state(const Project& project, const RpgAuthoringState& state,
                                 std::string& out_error) {
    if (!persist_item_definition(project, state.item, out_error) ||
        !persist_skill_definition(project, state.skill, out_error) ||
        !persist_dialog_definition(project, state.dialog, out_error) ||
        !persist_quest_definition(project, state.quest, out_error) ||
        !persist_loot_table(project, state.loot_table_name, state.loot_table, out_error)) {
        return false;
    }
    return true;
}

bool load_rpg_authoring_state(const Project& project, const RpgAuthoringState& ids,
                              RpgAuthoringState& out_state, std::string& out_error) {
    out_state.loot_table_name = ids.loot_table_name;
    if (!load_item_definition(project, ids.item.item_id, out_state.item, out_error) ||
        !load_skill_definition(project, ids.skill.skill_id, out_state.skill, out_error) ||
        !load_dialog_definition(project, ids.dialog.dialog_id, out_state.dialog, out_error) ||
        !load_quest_definition(project, ids.quest.quest_id, out_state.quest, out_error) ||
        !load_loot_table(project, ids.loot_table_name, out_state.loot_table, out_error)) {
        return false;
    }
    return true;
}

bool persist_dialog_play_zone(const Project& project, const std::string& dialog_id,
                              std::string& out_error) {
    ZoneDefinition zone{};
    zone.zone_id = 1;
    zone.name = "DialogPlayZone";

    bare::ecs::World scene_world;
    ensure_play_player(scene_world, 1, {0.0f, 0.0f, 0.0f});
    const auto npc = scene_world.create_entity("VillageElder");
    bare::ecs::Transform npc_transform{};
    npc_transform.position = {1.0f, 0.0f, 0.0f};
    scene_world.add_transform(npc, npc_transform);
    bind_dialog_to_entity(scene_world, npc, dialog_id);

    if (!save_zone_scene(project, zone, scene_world)) {
        out_error = "Failed to save dialog play zone scene";
        return false;
    }

    ZoneDefinitionIO io;
    return io.save(zone_json_path(project, zone.zone_id), zone, out_error);
}

void bind_dialog_to_entity(bare::ecs::World& world, bare::ecs::EntityId entity,
                           const std::string& dialog_id) {
    bare::ecs::DialogBinding binding{};
    binding.dialog_id = dialog_id;
    if (world.get_dialog_binding(entity) != nullptr) {
        *world.get_dialog_binding(entity) = binding;
    } else {
        world.add_dialog_binding(entity, binding);
    }
}

void bind_loot_table_to_entity(bare::ecs::World& world, bare::ecs::EntityId entity,
                               const std::string& loot_table_name) {
    bare::ecs::LootBinding binding{};
    binding.loot_table = loot_table_rel_path(loot_table_name);
    if (world.get_loot_binding(entity) != nullptr) {
        *world.get_loot_binding(entity) = binding;
    } else {
        world.add_loot_binding(entity, binding);
    }
}

} // namespace bare::editor