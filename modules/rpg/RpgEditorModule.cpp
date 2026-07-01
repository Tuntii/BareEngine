#include "RpgEditorModule.hpp"

#include <cstdio>

#include "RpgAuthoring.hpp"
#include "imgui.h"

namespace bare::editor {

void RpgEditorModule::on_project_opened(EditorModuleContext&) {
    selected_dialog_node_ = -1;
}

void RpgEditorModule::on_play_started(EditorModuleContext& ctx) {
    if (ctx.project == nullptr || ctx.play_mode_host == nullptr ||
        active_quest_.quest_id.empty()) {
        return;
    }
    ctx.play_mode_host->rpg_manager().start_quest(*ctx.project, active_quest_.quest_id);
}

void RpgEditorModule::draw_panels(EditorModuleContext& ctx) {
    draw_item_tools(ctx);
    draw_skill_tools(ctx);
    draw_dialog_tools(ctx);
    draw_quest_tools(ctx);
    draw_loot_tools(ctx);
    if (ctx.play_mode_host != nullptr && ctx.play_mode_host->is_running()) {
        draw_play_panel(ctx);
    }
}

void RpgEditorModule::draw_item_tools(EditorModuleContext& ctx) {
    ImGui::Begin("Item Tools");
    char item_id[128] = {};
    char item_name[128] = {};
    char item_type[64] = {};
    char item_effect_type[64] = {};
    std::snprintf(item_id, sizeof(item_id), "%s", active_item_.item_id.c_str());
    std::snprintf(item_name, sizeof(item_name), "%s", active_item_.name.c_str());
    std::snprintf(item_type, sizeof(item_type), "%s", active_item_.type.c_str());
    std::snprintf(item_effect_type, sizeof(item_effect_type), "%s",
                  active_item_.effect_type.c_str());
    if (ImGui::InputText("Item ID", item_id, sizeof(item_id))) {
        active_item_.item_id = item_id;
    }
    if (ImGui::InputText("Name", item_name, sizeof(item_name))) {
        active_item_.name = item_name;
    }
    if (ImGui::InputText("Type", item_type, sizeof(item_type))) {
        active_item_.type = item_type;
    }
    if (ImGui::InputText("Effect Type", item_effect_type, sizeof(item_effect_type))) {
        active_item_.effect_type = item_effect_type;
    }
    ImGui::DragFloat("Stat Value", &active_item_.stat_value, 1.0f);
    if (ImGui::Button("Load Item") && ctx.project != nullptr && !active_item_.item_id.empty()) {
        std::string error;
        (void)load_item_definition(*ctx.project, active_item_.item_id, active_item_, error);
    }
    ImGui::SameLine();
    if (ImGui::Button("Save Item") && ctx.project != nullptr && !active_item_.item_id.empty()) {
        std::string error;
        (void)persist_item_definition(*ctx.project, active_item_, error);
    }
    ImGui::End();
}

void RpgEditorModule::draw_skill_tools(EditorModuleContext& ctx) {
    ImGui::Begin("Skill Tools");
    char skill_id[128] = {};
    char skill_name[128] = {};
    char skill_effect_type[64] = {};
    char skill_effect_element[64] = {};
    std::snprintf(skill_id, sizeof(skill_id), "%s", active_skill_.skill_id.c_str());
    std::snprintf(skill_name, sizeof(skill_name), "%s", active_skill_.name.c_str());
    std::snprintf(skill_effect_type, sizeof(skill_effect_type), "%s",
                  active_skill_.effect_type.c_str());
    std::snprintf(skill_effect_element, sizeof(skill_effect_element), "%s",
                  active_skill_.effect_element.c_str());
    if (ImGui::InputText("Skill ID", skill_id, sizeof(skill_id))) {
        active_skill_.skill_id = skill_id;
    }
    if (ImGui::InputText("Name", skill_name, sizeof(skill_name))) {
        active_skill_.name = skill_name;
    }
    if (ImGui::InputText("Effect Type", skill_effect_type, sizeof(skill_effect_type))) {
        active_skill_.effect_type = skill_effect_type;
    }
    if (ImGui::InputText("Effect Element", skill_effect_element, sizeof(skill_effect_element))) {
        active_skill_.effect_element = skill_effect_element;
    }
    ImGui::DragFloat("Damage", &active_skill_.damage, 1.0f);
    ImGui::DragFloat("Cooldown", &active_skill_.cooldown_seconds, 0.1f);
    if (ImGui::Button("Load Skill") && ctx.project != nullptr && !active_skill_.skill_id.empty()) {
        std::string error;
        (void)load_skill_definition(*ctx.project, active_skill_.skill_id, active_skill_, error);
    }
    ImGui::SameLine();
    if (ImGui::Button("Save Skill") && ctx.project != nullptr && !active_skill_.skill_id.empty()) {
        std::string error;
        (void)persist_skill_definition(*ctx.project, active_skill_, error);
    }
    ImGui::End();
}

void RpgEditorModule::draw_dialog_tools(EditorModuleContext& ctx) {
    ImGui::Begin("Dialog Tools");
    char dialog_id[128] = {};
    char root_node[64] = {};
    std::snprintf(dialog_id, sizeof(dialog_id), "%s", active_dialog_.dialog_id.c_str());
    std::snprintf(root_node, sizeof(root_node), "%s", active_dialog_.root_node_id.c_str());
    if (ImGui::InputText("Dialog ID", dialog_id, sizeof(dialog_id))) {
        active_dialog_.dialog_id = dialog_id;
    }
    if (ImGui::InputText("Root Node", root_node, sizeof(root_node))) {
        active_dialog_.root_node_id = root_node;
    }
    if (ImGui::Button("Load Dialog") && ctx.project != nullptr &&
        !active_dialog_.dialog_id.empty()) {
        std::string error;
        (void)load_dialog_definition(*ctx.project, active_dialog_.dialog_id, active_dialog_, error);
    }
    ImGui::SameLine();
    if (ImGui::Button("Save Dialog") && ctx.project != nullptr &&
        !active_dialog_.dialog_id.empty()) {
        std::string error;
        (void)persist_dialog_definition(*ctx.project, active_dialog_, error);
    }
    ImGui::Separator();
    if (ImGui::Button("Add Node")) {
        active_dialog_.nodes.push_back(
            {"node_" + std::to_string(active_dialog_.nodes.size()), "Dialog text", {}});
        selected_dialog_node_ = static_cast<int>(active_dialog_.nodes.size()) - 1;
    }
    for (int i = 0; i < static_cast<int>(active_dialog_.nodes.size()); ++i) {
        const bool selected = selected_dialog_node_ == i;
        if (ImGui::Selectable(
                (active_dialog_.nodes[static_cast<size_t>(i)].id + "##dlgnode").c_str(), selected)) {
            selected_dialog_node_ = i;
        }
    }
    if (selected_dialog_node_ >= 0 &&
        selected_dialog_node_ < static_cast<int>(active_dialog_.nodes.size())) {
        DialogNode& node = active_dialog_.nodes[static_cast<size_t>(selected_dialog_node_)];
        char node_id[64] = {};
        char node_text[512] = {};
        std::snprintf(node_id, sizeof(node_id), "%s", node.id.c_str());
        std::snprintf(node_text, sizeof(node_text), "%s", node.text.c_str());
        if (ImGui::InputText("Node ID", node_id, sizeof(node_id))) {
            node.id = node_id;
        }
        if (ImGui::InputTextMultiline("Node Text", node_text, sizeof(node_text))) {
            node.text = node_text;
        }
        if (ImGui::Button("Add Choice")) {
            node.choices.push_back({"Choice", ""});
        }
        for (int c = 0; c < static_cast<int>(node.choices.size()); ++c) {
            ImGui::PushID(c);
            DialogChoice& choice = node.choices[static_cast<size_t>(c)];
            char choice_text[128] = {};
            char next_id[64] = {};
            std::snprintf(choice_text, sizeof(choice_text), "%s", choice.text.c_str());
            std::snprintf(next_id, sizeof(next_id), "%s", choice.next_node_id.c_str());
            if (ImGui::InputText("Choice", choice_text, sizeof(choice_text))) {
                choice.text = choice_text;
            }
            if (ImGui::InputText("Next", next_id, sizeof(next_id))) {
                choice.next_node_id = next_id;
            }
            ImGui::PopID();
        }
    }
    ImGui::End();
}

void RpgEditorModule::draw_quest_tools(EditorModuleContext& ctx) {
    ImGui::Begin("Quest Tools");
    char quest_id[128] = {};
    char quest_title[128] = {};
    std::snprintf(quest_id, sizeof(quest_id), "%s", active_quest_.quest_id.c_str());
    std::snprintf(quest_title, sizeof(quest_title), "%s", active_quest_.title.c_str());
    if (ImGui::InputText("Quest ID", quest_id, sizeof(quest_id))) {
        active_quest_.quest_id = quest_id;
    }
    if (ImGui::InputText("Title", quest_title, sizeof(quest_title))) {
        active_quest_.title = quest_title;
    }
    if (ImGui::Button("Load Quest") && ctx.project != nullptr && !active_quest_.quest_id.empty()) {
        std::string error;
        (void)load_quest_definition(*ctx.project, active_quest_.quest_id, active_quest_, error);
    }
    ImGui::SameLine();
    if (ImGui::Button("Save Quest") && ctx.project != nullptr && !active_quest_.quest_id.empty()) {
        std::string error;
        (void)persist_quest_definition(*ctx.project, active_quest_, error);
    }
    ImGui::Separator();
    if (ImGui::Button("Add Kill Objective")) {
        active_quest_.objectives.push_back({"kill", 0, 1});
    }
    for (int i = 0; i < static_cast<int>(active_quest_.objectives.size()); ++i) {
        ImGui::PushID(i);
        QuestObjectiveDef& objective = active_quest_.objectives[static_cast<size_t>(i)];
        int mob_id = static_cast<int>(objective.mob_id);
        int count = static_cast<int>(objective.count);
        if (ImGui::InputInt("Mob ID", &mob_id)) {
            objective.mob_id = mob_id < 0 ? 0U : static_cast<uint32_t>(mob_id);
        }
        if (ImGui::InputInt("Count", &count)) {
            objective.count = count < 1 ? 1U : static_cast<uint32_t>(count);
        }
        ImGui::PopID();
    }
    ImGui::DragScalar("Reward XP", ImGuiDataType_U32, &active_quest_.rewards.xp);
    if (ImGui::Button("Add Reward Item")) {
        active_quest_.rewards.items.push_back({});
    }
    for (int i = 0; i < static_cast<int>(active_quest_.rewards.items.size()); ++i) {
        ImGui::PushID(i + 1000);
        QuestRewardItem& item = active_quest_.rewards.items[static_cast<size_t>(i)];
        char item_id_buf[128] = {};
        std::snprintf(item_id_buf, sizeof(item_id_buf), "%s", item.item_id.c_str());
        if (ImGui::InputText("Item ID", item_id_buf, sizeof(item_id_buf))) {
            item.item_id = item_id_buf;
        }
        int count = static_cast<int>(item.count);
        if (ImGui::InputInt("Count", &count)) {
            item.count = count < 1 ? 1U : static_cast<uint32_t>(count);
        }
        ImGui::PopID();
    }
    ImGui::End();
}

void RpgEditorModule::draw_loot_tools(EditorModuleContext& ctx) {
    ImGui::Begin("Loot Tools");
    char loot_name[128] = {};
    std::snprintf(loot_name, sizeof(loot_name), "%s", active_loot_table_name_.c_str());
    if (ImGui::InputText("Table Name", loot_name, sizeof(loot_name))) {
        active_loot_table_name_ = loot_name;
    }
    if (ImGui::Button("Load Loot Table") && ctx.project != nullptr &&
        !active_loot_table_name_.empty()) {
        std::string error;
        (void)load_loot_table(*ctx.project, active_loot_table_name_, active_loot_table_, error);
    }
    ImGui::SameLine();
    if (ImGui::Button("Save Loot Table") && ctx.project != nullptr &&
        !active_loot_table_name_.empty()) {
        active_loot_table_.name = active_loot_table_name_;
        std::string error;
        (void)persist_loot_table(*ctx.project, active_loot_table_name_, active_loot_table_, error);
    }
    ImGui::Separator();
    if (ImGui::Button("Add Loot Entry")) {
        active_loot_table_.entries.push_back({});
    }
    for (int i = 0; i < static_cast<int>(active_loot_table_.entries.size()); ++i) {
        ImGui::PushID(i);
        RpgLootEntry& entry = active_loot_table_.entries[static_cast<size_t>(i)];
        char item_id_buf[128] = {};
        std::snprintf(item_id_buf, sizeof(item_id_buf), "%s", entry.item_id.c_str());
        if (ImGui::InputText("Item ID", item_id_buf, sizeof(item_id_buf))) {
            entry.item_id = item_id_buf;
        }
        int count = static_cast<int>(entry.count);
        int weight = static_cast<int>(entry.weight);
        if (ImGui::InputInt("Count", &count)) {
            entry.count = count < 1 ? 1U : static_cast<uint32_t>(count);
        }
        if (ImGui::InputInt("Weight", &weight)) {
            entry.weight = weight < 1 ? 1U : static_cast<uint32_t>(weight);
        }
        ImGui::PopID();
    }
    ImGui::End();
}

void RpgEditorModule::draw_play_panel(EditorModuleContext& ctx) {
    ImGui::Begin("RPG Play");
    RpgPlayManager& rpg = ctx.play_mode_host->rpg_manager();
    const DialogSession& session = rpg.dialog_session();
    if (session.active) {
        ImGui::TextWrapped("%s", session.text.c_str());
        for (uint32_t i = 0; i < session.choices.size(); ++i) {
            if (ImGui::Button(session.choices[i].text.c_str())) {
                rpg.select_dialog_choice(*ctx.project, i);
            }
            ImGui::SameLine();
        }
        ImGui::NewLine();
    } else {
        ImGui::TextUnformatted("No active dialog");
    }

    ImGui::Separator();
    ImGui::Text("XP: %u", rpg.player_xp());
    if (ctx.world != nullptr && ctx.selected_entity != nullptr &&
        *ctx.selected_entity != bare::ecs::kInvalidEntity &&
        ctx.world->is_alive(*ctx.selected_entity) &&
        ctx.world->get_spawn_point(*ctx.selected_entity) != nullptr) {
        if (ImGui::Button("Kill Selected Mob")) {
            ctx.play_mode_host->notify_mob_killed(*ctx.world, *ctx.selected_entity);
        }
    }
    ImGui::End();
}

void register_rpg_editor_module(EditorModuleRegistry& registry) {
    registry.register_module(std::make_unique<RpgEditorModule>());
}

} // namespace bare::editor