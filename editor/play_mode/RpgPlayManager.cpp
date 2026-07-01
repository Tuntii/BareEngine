#include "RpgPlayManager.hpp"

#include <cmath>

#include "DialogDefinition.hpp"
#include "QuestDefinition.hpp"
#include "RpgAuthoring.hpp"
#include "RpgLootTable.hpp"
#include "bare/physics/portal_trigger.hpp"

namespace bare::editor {

void RpgPlayManager::reset() {
    active_ = false;
    dialog_session_ = {};
    quest_defs_.clear();
    quests_.clear();
    inventory_.clear();
    player_xp_ = 0;
    last_loot_grant_count_ = 0;
    loot_roll_counter_ = 0;
}

bare::ecs::EntityId RpgPlayManager::find_player(const bare::ecs::World& world) const {
    const bare::ecs::EntityId by_name = world.find_entity_by_name("Player");
    if (by_name != bare::ecs::kInvalidEntity) {
        return by_name;
    }
    for (bare::ecs::EntityId i = 0; i < world.slot_count(); ++i) {
        if (!world.is_alive(i)) {
            continue;
        }
        if (world.get_script(i) != nullptr) {
            return i;
        }
    }
    return bare::ecs::kInvalidEntity;
}

void RpgPlayManager::grant_item(const std::string& item_id, uint32_t count) {
    if (item_id.empty() || count == 0) {
        return;
    }
    inventory_[item_id] += count;
}

bool RpgPlayManager::start(const Project& project, bare::ecs::World& world) {
    (void)project;
    (void)world;
    reset();
    active_ = true;
    return true;
}

void RpgPlayManager::update(const Project& project, bare::ecs::World& world, float dt) {
    (void)dt;
    if (!active_) {
        return;
    }
    if (!dialog_session_.active) {
        (void)try_open_dialog_near_player(project, world);
    }
}

bool RpgPlayManager::advance_dialog_node(const Project& project, const std::string& node_id) {
    if (dialog_session_.dialog_id.empty()) {
        return false;
    }

    std::string error;
    DialogDefinition dialog{};
    if (!load_dialog_definition(project, dialog_session_.dialog_id, dialog, error)) {
        dialog_session_.active = false;
        return false;
    }

    const DialogNode* node = find_dialog_node(dialog, node_id);
    if (node == nullptr) {
        dialog_session_.active = false;
        dialog_session_.text.clear();
        dialog_session_.choices.clear();
        return false;
    }

    dialog_session_.node_id = node->id;
    dialog_session_.text = node->text;
    dialog_session_.choices.clear();
    for (const DialogChoice& choice : node->choices) {
        dialog_session_.choices.push_back({choice.text, choice.next_node_id});
    }
    dialog_session_.active = true;
    return true;
}

bool RpgPlayManager::try_open_dialog_near_player(const Project& project, bare::ecs::World& world,
                                                 float trigger_radius) {
    const bare::ecs::EntityId player = find_player(world);
    const bare::ecs::Transform* player_transform = world.get_transform(player);
    if (player == bare::ecs::kInvalidEntity || player_transform == nullptr) {
        return false;
    }

    for (bare::ecs::EntityId i = 0; i < world.slot_count(); ++i) {
        if (!world.is_alive(i)) {
            continue;
        }
        const bare::ecs::DialogBinding* binding = world.get_dialog_binding(i);
        const bare::ecs::Transform* npc_transform = world.get_transform(i);
        if (binding == nullptr || npc_transform == nullptr || binding->dialog_id.empty()) {
            continue;
        }

        if (!bare::physics::point_in_sphere(player_transform->position, npc_transform->position,
                                            trigger_radius)) {
            continue;
        }

        dialog_session_.dialog_id = binding->dialog_id;
        std::string error;
        DialogDefinition dialog{};
        if (!load_dialog_definition(project, binding->dialog_id, dialog, error)) {
            return false;
        }
        return advance_dialog_node(project, dialog.root_node_id);
    }

    return false;
}

bool RpgPlayManager::select_dialog_choice(const Project& project, uint32_t choice_index) {
    if (!dialog_session_.active || choice_index >= dialog_session_.choices.size()) {
        return false;
    }

    const std::string next_node = dialog_session_.choices[choice_index].next_node_id;
    if (next_node.empty()) {
        dialog_session_.active = false;
        dialog_session_.choices.clear();
        return true;
    }

    return advance_dialog_node(project, next_node);
}

bool RpgPlayManager::start_quest(const Project& project, const std::string& quest_id) {
    std::string error;
    QuestDefinition quest{};
    if (!load_quest_definition(project, quest_id, quest, error)) {
        return false;
    }

    quest_defs_[quest_id] = quest;
    QuestProgress progress{};
    progress.quest_id = quest_id;
    progress.objective_progress.resize(quest.objectives.size(), 0);
    quests_[quest_id] = progress;
    return true;
}

void RpgPlayManager::notify_mob_killed(const Project& project, uint32_t mob_id) {
    for (auto& [quest_id, progress] : quests_) {
        if (progress.completed) {
            continue;
        }

        const auto quest_it = quest_defs_.find(quest_id);
        if (quest_it == quest_defs_.end()) {
            continue;
        }
        const QuestDefinition& quest = quest_it->second;

        bool changed = false;
        for (size_t i = 0; i < quest.objectives.size(); ++i) {
            const QuestObjectiveDef& objective = quest.objectives[i];
            if (objective.type != "kill" || objective.mob_id != mob_id) {
                continue;
            }
            if (progress.objective_progress[i] < objective.count) {
                ++progress.objective_progress[i];
                changed = true;
            }
        }

        if (!changed) {
            continue;
        }

        bool all_complete = true;
        for (size_t i = 0; i < quest.objectives.size(); ++i) {
            if (progress.objective_progress[i] < quest.objectives[i].count) {
                all_complete = false;
                break;
            }
        }

        if (all_complete) {
            progress.completed = true;
            apply_quest_rewards(project, progress);
        }
    }
}

void RpgPlayManager::apply_quest_rewards(const Project& project, QuestProgress& progress) {
    if (progress.rewards_applied || !progress.completed) {
        return;
    }

    std::string error;
    QuestDefinition quest{};
    if (!load_quest_definition(project, progress.quest_id, quest, error)) {
        return;
    }

    player_xp_ += quest.rewards.xp;
    for (const QuestRewardItem& item : quest.rewards.items) {
        grant_item(item.item_id, item.count);
    }
    progress.rewards_applied = true;
}

bool RpgPlayManager::is_quest_complete(const std::string& quest_id) const {
    const auto found = quests_.find(quest_id);
    if (found == quests_.end()) {
        return false;
    }
    return found->second.completed;
}

uint32_t RpgPlayManager::quest_objective_progress(const std::string& quest_id,
                                                  uint32_t objective_index) const {
    const auto found = quests_.find(quest_id);
    if (found == quests_.end() || objective_index >= found->second.objective_progress.size()) {
        return 0;
    }
    return found->second.objective_progress[objective_index];
}

uint32_t RpgPlayManager::inventory_count(const std::string& item_id) const {
    const auto found = inventory_.find(item_id);
    if (found == inventory_.end()) {
        return 0;
    }
    return found->second;
}

void RpgPlayManager::handle_mob_killed(const Project& project, bare::ecs::World& world,
                                       bare::ecs::EntityId mob_entity) {
    last_loot_grant_count_ = 0;

    uint32_t mob_id = 0;
    if (const bare::ecs::SpawnPoint* spawn = world.get_spawn_point(mob_entity)) {
        mob_id = spawn->mob_id;
    }
    if (mob_id != 0) {
        notify_mob_killed(project, mob_id);
    }

    const bare::ecs::LootBinding* loot_binding = world.get_loot_binding(mob_entity);
    if (loot_binding == nullptr || loot_binding->loot_table.empty()) {
        return;
    }

    std::string error;
    RpgLootTable table{};
    const std::string table_name = loot_table_name_from_rel(loot_binding->loot_table);
    if (!load_loot_table(project, table_name, table, error)) {
        return;
    }

    uint32_t total_weight = 0;
    for (const RpgLootEntry& entry : table.entries) {
        total_weight += entry.weight;
    }
    if (total_weight == 0) {
        return;
    }

    const uint32_t roll =
        (loot_roll_counter_++ * 2654435761u + static_cast<uint32_t>(mob_entity)) % total_weight;
    uint32_t cumulative = 0;
    for (const RpgLootEntry& entry : table.entries) {
        cumulative += entry.weight;
        if (roll < cumulative) {
            grant_item(entry.item_id, entry.count);
            last_loot_grant_count_ = entry.count;
            return;
        }
    }
}

} // namespace bare::editor