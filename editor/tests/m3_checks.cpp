#include "m3_checks.hpp"

#include <cmath>
#include <filesystem>
#include <iostream>

#include "PlayModeHost.hpp"
#include "Project.hpp"
#include "RpgAuthoring.hpp"
#include "ZoneAuthoring.hpp"

namespace {

bool item_equal(const bare::editor::ItemDefinition& a, const bare::editor::ItemDefinition& b) {
    return a.item_id == b.item_id && a.name == b.name && a.type == b.type &&
           std::fabs(a.stat_value - b.stat_value) < 0.001f && a.effect_type == b.effect_type;
}

bool skill_equal(const bare::editor::SkillDefinition& a, const bare::editor::SkillDefinition& b) {
    return a.skill_id == b.skill_id && a.name == b.name &&
           std::fabs(a.damage - b.damage) < 0.001f &&
           std::fabs(a.cooldown_seconds - b.cooldown_seconds) < 0.001f &&
           a.effect_type == b.effect_type && a.effect_element == b.effect_element;
}

bare::editor::RpgAuthoringState make_m3_authoring_state() {
    bare::editor::RpgAuthoringState state{};
    state.item.item_id = "potion_hp_small";
    state.item.name = "Small HP Potion";
    state.item.type = "consumable";
    state.item.stat_value = 50.0f;
    state.item.effect_type = "heal";

    state.skill.skill_id = "fireball";
    state.skill.name = "Fireball";
    state.skill.damage = 25.0f;
    state.skill.cooldown_seconds = 2.0f;
    state.skill.effect_type = "damage";
    state.skill.effect_element = "fire";

    state.dialog.dialog_id = "elder_intro";
    state.dialog.root_node_id = "start";
    state.dialog.nodes.push_back({"start", "Welcome traveler.",
                                  {{"Tell me more", "more"}, {"Goodbye", ""}}});
    state.dialog.nodes.push_back({"more", "The wolves are restless.", {}});

    state.quest.quest_id = "tutorial_01";
    state.quest.title = "First Blood";
    state.quest.objectives.push_back({"kill", 101, 2});
    state.quest.rewards.xp = 100;
    state.quest.rewards.items.push_back({"potion_hp_small", 3});

    state.loot_table_name = "mob_101_loot";
    state.loot_table.name = "mob_101_loot";
    state.loot_table.entries.push_back({"potion_hp_small", 1, 100});
    return state;
}

bare::ecs::EntityId spawn_mob(bare::ecs::World& world, uint32_t mob_id) {
    const std::string name = "Mob_" + std::to_string(mob_id) + "_test";
    const auto mob = world.create_entity(name);
    bare::ecs::Transform transform{};
    transform.position = {5.0f, 0.0f, 5.0f};
    world.add_transform(mob, transform);
    bare::ecs::SpawnPoint spawn{};
    spawn.mob_id = mob_id;
    world.add_spawn_point(mob, spawn);
    return mob;
}

} // namespace

int run_m3_integration_checks() {
    int failures = 0;
    auto pass = [&](const char* marker) { std::cout << marker << '\n'; };
    auto fail = [&](const char* marker) {
        std::cout << marker << '\n';
        ++failures;
    };

    const std::filesystem::path temp_root =
        std::filesystem::temp_directory_path() / "bareengine_m3_integration";
    std::error_code ec;
    std::filesystem::remove_all(temp_root, ec);

    bare::editor::Project project;
    if (!project.create_new(temp_root, "M3Project")) {
        fail("[FAIL] criterion1_items_skills_roundtrip");
        return 1;
    }

    const bare::editor::RpgAuthoringState authored = make_m3_authoring_state();
    std::string error;
    if (!bare::editor::persist_editor_item_and_skill(project, authored.item, authored.skill,
                                                     error)) {
        fail("[FAIL] criterion1_items_skills_roundtrip");
        return failures > 0 ? 1 : 0;
    }

    bare::editor::ItemDefinition loaded_item{};
    bare::editor::SkillDefinition loaded_skill{};
    if (!bare::editor::load_editor_item_and_skill(project, authored.item.item_id,
                                                  authored.skill.skill_id, loaded_item,
                                                  loaded_skill, error)) {
        fail("[FAIL] criterion1_items_skills_roundtrip");
    } else if (!item_equal(authored.item, loaded_item) ||
               !skill_equal(authored.skill, loaded_skill) ||
               loaded_item.effect_type != authored.item.effect_type ||
               loaded_skill.effect_type != authored.skill.effect_type ||
               loaded_skill.effect_element != authored.skill.effect_element) {
        fail("[FAIL] criterion1_items_skills_roundtrip");
    } else {
        pass("[PASS] criterion1_items_skills_roundtrip");
    }

    if (!bare::editor::persist_dialog_definition(project, authored.dialog, error) ||
        !bare::editor::persist_quest_definition(project, authored.quest, error) ||
        !bare::editor::persist_loot_table(project, authored.loot_table_name, authored.loot_table,
                                          error)) {
        fail("[FAIL] criterion2_dialog_play");
        return failures > 0 ? 1 : 0;
    }

    if (!bare::editor::persist_dialog_play_zone(project, authored.dialog.dialog_id, error)) {
        fail("[FAIL] criterion2_dialog_play");
        return failures > 0 ? 1 : 0;
    }

    bare::ecs::World dialog_world;
    bare::editor::PlayModeHost play_host;
    play_host.set_project(&project);
    if (!play_host.start(dialog_world)) {
        fail("[FAIL] criterion2_dialog_play");
    } else {
        play_host.update(dialog_world, 0.1f);
        const bare::editor::DialogSession& session = play_host.rpg_manager().dialog_session();
        if (!session.active || session.text != "Welcome traveler." || session.choices.size() != 2) {
            fail("[FAIL] criterion2_dialog_play");
        } else {
            pass("[PASS] criterion2_dialog_play");
        }
    }
    play_host.stop(dialog_world);

    bare::ecs::World quest_world;
    play_host.set_project(&project);
    if (!play_host.start(quest_world) ||
        !play_host.rpg_manager().start_quest(project, authored.quest.quest_id)) {
        fail("[FAIL] criterion3_quest_complete_play");
    } else {
        bare::ecs::EntityId mob_a = spawn_mob(quest_world, 101);
        play_host.notify_mob_killed(quest_world, mob_a);
        bare::ecs::EntityId mob_b = spawn_mob(quest_world, 101);
        play_host.notify_mob_killed(quest_world, mob_b);

        const bare::editor::RpgPlayManager& rpg = play_host.rpg_manager();
        if (!rpg.is_quest_complete(authored.quest.quest_id) || rpg.player_xp() != 100 ||
            rpg.inventory_count("potion_hp_small") != 3) {
            fail("[FAIL] criterion3_quest_complete_play");
        } else {
            pass("[PASS] criterion3_quest_complete_play");
        }
    }
    play_host.stop(quest_world);

    bare::ecs::World loot_world;
    play_host.set_project(&project);
    if (!play_host.start(loot_world)) {
        fail("[FAIL] criterion4_loot_table_drop");
    } else {
        const bare::ecs::EntityId mob = spawn_mob(loot_world, 101);
        bare::editor::bind_loot_table_to_entity(loot_world, mob, authored.loot_table_name);
        play_host.notify_mob_killed(loot_world, mob);

        const bare::editor::RpgPlayManager& rpg = play_host.rpg_manager();
        if (rpg.inventory_count("potion_hp_small") != 1 || rpg.last_loot_grant_count() != 1) {
            fail("[FAIL] criterion4_loot_table_drop");
        } else {
            pass("[PASS] criterion4_loot_table_drop");
        }
    }
    play_host.stop(loot_world);

    return failures > 0 ? 1 : 0;
}