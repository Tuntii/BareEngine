#pragma once

#include "BareEditorModule.hpp"
#include "DialogDefinition.hpp"
#include "ItemDefinition.hpp"
#include "QuestDefinition.hpp"
#include "RpgLootTable.hpp"
#include "SkillDefinition.hpp"

namespace bare::editor {

class RpgEditorModule final : public IBareEditorModule {
public:
    const char* module_id() const override { return "rpg"; }
    const char* display_name() const override { return "RPG Authoring"; }

    void on_project_opened(EditorModuleContext& ctx) override;
    void on_play_started(EditorModuleContext& ctx) override;
    void draw_panels(EditorModuleContext& ctx) override;

private:
    void draw_item_tools(EditorModuleContext& ctx);
    void draw_skill_tools(EditorModuleContext& ctx);
    void draw_dialog_tools(EditorModuleContext& ctx);
    void draw_quest_tools(EditorModuleContext& ctx);
    void draw_loot_tools(EditorModuleContext& ctx);
    void draw_play_panel(EditorModuleContext& ctx);

    ItemDefinition active_item_{};
    SkillDefinition active_skill_{};
    DialogDefinition active_dialog_{};
    QuestDefinition active_quest_{};
    RpgLootTable active_loot_table_{};
    std::string active_loot_table_name_{"default_loot"};
    int selected_dialog_node_ = -1;
};

} // namespace bare::editor