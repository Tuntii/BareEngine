# Editor Plugin Modules (M4)

M4 introduces `IBareEditorModule` so genre tooling (RPG panels from M3) loads through a plugin boundary instead of hard-coded shell code.

## Interface

`editor/plugin/BareEditorModule.hpp`

```cpp
class IBareEditorModule {
    virtual const char* module_id() const = 0;
    virtual const char* display_name() const = 0;
    virtual void on_project_opened(EditorModuleContext& ctx) = 0;
    virtual void on_play_started(EditorModuleContext& ctx) {}
    virtual void draw_panels(EditorModuleContext& ctx) = 0;
};
```

`EditorModuleContext` exposes `Project`, `World`, `PlayModeHost`, and the selected entity pointer.

## Registry

`EditorModuleRegistry` in the same header:

- `register_builtin_modules()` — registers shipped modules
- `notify_project_opened()` / `notify_play_started()` — lifecycle hooks
- `draw_panels()` — ImGui panel pass
- `has_module("rpg")` — lookup for tests

Loader implementation: `editor/plugin/EditorModuleLoader.cpp`

## RPG plugin

| Path | Role |
|------|------|
| `modules/rpg/RpgEditorModule.hpp` | RPG module class |
| `modules/rpg/RpgEditorModule.cpp` | Item/Skill/Dialog/Quest/Loot panels + RPG Play UI |
| `modules/rpg/CMakeLists.txt` | `BareEditorRpgModule` static library |

Registration:

```cpp
void register_rpg_editor_module(EditorModuleRegistry& registry);
```

`BareEditor` links `BareEditorRpgModule`. M3 authoring/play data paths in `editor/project/RpgAuthoring.*` are unchanged.

## Verification

- `BareEditor.exe --test-m4` → `[PASS] criterion2_rpg_plugin_load`
- M3 tests remain green (`--test-m3`, `M3IntegrationTests`)