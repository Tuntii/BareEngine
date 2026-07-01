#include "BareEditorModule.hpp"

#include <cstring>

namespace bare::editor {

void register_rpg_editor_module(EditorModuleRegistry& registry);

void EditorModuleRegistry::register_module(std::unique_ptr<IBareEditorModule> module) {
    if (module == nullptr) {
        return;
    }
    modules_.push_back(std::move(module));
}

void EditorModuleRegistry::register_builtin_modules() {
    register_rpg_editor_module(*this);
}

void EditorModuleRegistry::notify_project_opened(EditorModuleContext& ctx) {
    for (const auto& module : modules_) {
        module->on_project_opened(ctx);
    }
}

void EditorModuleRegistry::notify_play_started(EditorModuleContext& ctx) {
    for (const auto& module : modules_) {
        module->on_play_started(ctx);
    }
}

void EditorModuleRegistry::draw_panels(EditorModuleContext& ctx) {
    for (const auto& module : modules_) {
        module->draw_panels(ctx);
    }
}

bool EditorModuleRegistry::has_module(const char* module_id) const {
    if (module_id == nullptr) {
        return false;
    }
    for (const auto& module : modules_) {
        if (std::strcmp(module->module_id(), module_id) == 0) {
            return true;
        }
    }
    return false;
}

IBareEditorModule* EditorModuleRegistry::find_module(const char* module_id) {
    if (module_id == nullptr) {
        return nullptr;
    }
    for (const auto& module : modules_) {
        if (std::strcmp(module->module_id(), module_id) == 0) {
            return module.get();
        }
    }
    return nullptr;
}

} // namespace bare::editor