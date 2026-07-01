#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "Project.hpp"
#include "QuestDefinition.hpp"
#include "bare/ecs/world.hpp"

namespace bare::editor {

struct DialogChoiceView {
    std::string text;
    std::string next_node_id;
};

struct DialogSession {
    std::string dialog_id;
    std::string node_id;
    std::string text;
    std::vector<DialogChoiceView> choices;
    bool active = false;
};

struct QuestProgress {
    std::string quest_id;
    std::vector<uint32_t> objective_progress;
    bool completed = false;
    bool rewards_applied = false;
};

class RpgPlayManager {
public:
    void reset();

    bool start(const Project& project, bare::ecs::World& world);
    void update(const Project& project, bare::ecs::World& world, float dt);

    bool try_open_dialog_near_player(const Project& project, bare::ecs::World& world,
                                     float trigger_radius = 3.0f);
    bool select_dialog_choice(const Project& project, uint32_t choice_index);
    const DialogSession& dialog_session() const { return dialog_session_; }

    bool start_quest(const Project& project, const std::string& quest_id);
    void notify_mob_killed(const Project& project, uint32_t mob_id);
    bool is_quest_complete(const std::string& quest_id) const;
    uint32_t quest_objective_progress(const std::string& quest_id, uint32_t objective_index) const;

    void handle_mob_killed(const Project& project, bare::ecs::World& world,
                           bare::ecs::EntityId mob_entity);

    uint32_t player_xp() const { return player_xp_; }
    uint32_t inventory_count(const std::string& item_id) const;
    uint32_t last_loot_grant_count() const { return last_loot_grant_count_; }

private:
    bare::ecs::EntityId find_player(const bare::ecs::World& world) const;
    void grant_item(const std::string& item_id, uint32_t count);
    void apply_quest_rewards(const Project& project, QuestProgress& progress);
    bool advance_dialog_node(const Project& project, const std::string& node_id);

    bool active_ = false;
    DialogSession dialog_session_{};
    std::unordered_map<std::string, QuestDefinition> quest_defs_{};
    std::unordered_map<std::string, QuestProgress> quests_{};
    std::unordered_map<std::string, uint32_t> inventory_{};
    uint32_t player_xp_ = 0;
    uint32_t last_loot_grant_count_ = 0;
    uint32_t loot_roll_counter_ = 0;
};

} // namespace bare::editor