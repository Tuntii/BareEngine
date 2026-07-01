#pragma once

#include <memory>
#include <string>
#include <vector>

#include "PlayModeHost.hpp"
#include "Project.hpp"
#include "bare/ecs/world.hpp"

struct ImGuiContext;

namespace bare::editor {

struct EditorModuleContext {
    Project* project = nullptr;
    bare::ecs::World* world = nullptr;
    PlayModeHost* play_mode_host = nullptr;
    bare::ecs::EntityId* selected_entity = nullptr;
};

class IBareEditorModule {
public:
    virtual ~IBareEditorModule() = default;

    virtual const char* module_id() const = 0;
    virtual const char* display_name() const = 0;

    virtual void on_project_opened(EditorModuleContext& ctx) = 0;
    virtual void on_play_started(EditorModuleContext& ctx) {}
    virtual void draw_panels(EditorModuleContext& ctx) = 0;
};

class EditorModuleRegistry {
public:
    void register_module(std::unique_ptr<IBareEditorModule> module);
    void register_builtin_modules();

    void notify_project_opened(EditorModuleContext& ctx);
    void notify_play_started(EditorModuleContext& ctx);
    void draw_panels(EditorModuleContext& ctx);

    bool has_module(const char* module_id) const;
    IBareEditorModule* find_module(const char* module_id);
    const std::vector<std::unique_ptr<IBareEditorModule>>& modules() const { return modules_; }

private:
    std::vector<std::unique_ptr<IBareEditorModule>> modules_;
};

void register_rpg_editor_module(EditorModuleRegistry& registry);

} // namespace bare::editor