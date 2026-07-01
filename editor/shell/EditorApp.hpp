#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>

#include "bare/core/window.hpp"
#include "bare/ecs/world.hpp"
#include "bare/render/device.hpp"

#include "AssetCatalog.hpp"
#include "BareEditorModule.hpp"
#include "PlayModeHost.hpp"
#include "Project.hpp"
#include "ScriptRuntime.hpp"
#include "SpawnTable.hpp"
#include "TransformUndoStack.hpp"
#include "ZoneDefinition.hpp"
#include "bare/physics/heightmap.hpp"

namespace bare::editor {

enum class GizmoMode { Translate, Rotate, Scale };

class EditorApp {
public:
    EditorApp() = default;
    ~EditorApp();

    EditorApp(const EditorApp&) = delete;
    EditorApp& operator=(const EditorApp&) = delete;

    bool init();
    bool is_running() const;
    void frame();
    void shutdown();

private:
    void build_imgui_ui();
    void setup_default_docking_layout();
    void draw_viewport_grid(float origin_x, float origin_y, float width, float height);
    void draw_translate_gizmo();
    void handle_resize();
    void render_frame();
    void render_scene_entities();
    bare::core::Mat4 build_world_matrix(const bare::ecs::Transform& transform) const;
    void create_default_project();
    void open_project();
    void save_project();
    void import_gltf_asset();
    void ensure_entity_mesh_loaded(bare::ecs::EntityId entity);
    void draw_hierarchy_entity(bare::ecs::EntityId entity, int depth);
    void import_terrain_heightmap();
    void apply_terrain_brush();
    void save_active_zone();
    void save_active_spawn_table();
    void save_active_zone_scene();
    void sync_portals_from_zone();
    void reload_zone_state(uint16_t zone_id);
    void load_spawn_table_for_editing(int table_index);
    void draw_asset_browser();
    void build_player_package();
    void refresh_asset_catalog();
    void place_selected_asset();
    void begin_transform_edit(bare::ecs::EntityId entity);
    void commit_transform_edit(bare::ecs::EntityId entity);
    void draw_zone_boundary_overlay(float origin_x, float origin_y, float width, float height);
    EditorModuleContext& make_module_context();

    core::Window window_{{.title = "BareEngine Editor", .width = 1280, .height = 720}};
    std::unique_ptr<render::IRenderDevice> render_device_;
    bare::scripting::ScriptRuntime script_runtime_;
    Project project_;
    bool running_ = false;
    bool imgui_initialized_ = false;
    bool docking_layout_initialized_ = false;
    uint32_t render_width_ = 0;
    uint32_t render_height_ = 0;
    render::SceneViewport scene_viewport_{};
    bare::ecs::World world_{};
    PlayModeHost play_mode_host_{};
    bare::ecs::EntityId selected_entity_ = bare::ecs::kInvalidEntity;
    GizmoMode gizmo_mode_ = GizmoMode::Translate;
    std::unordered_map<std::string, render::MeshHandle> imported_mesh_handles_;
    bare::physics::HeightmapTerrain terrain_{};
    bool has_terrain_ = false;
    ZoneDefinition active_zone_{};
    bool has_active_zone_ = false;
    uint16_t selected_zone_id_ = 1;
    SpawnTable active_spawn_table_{};
    std::string active_spawn_table_rel_;
    int selected_spawn_table_index_ = -1;
    int brush_radius_ = 3;
    float brush_strength_ = 1.0f;
    EditorModuleRegistry module_registry_{};
    EditorModuleContext module_context_{};
    TransformUndoStack transform_undo_stack_{};
    std::vector<AssetEntry> asset_entries_{};
    int selected_asset_index_ = -1;
    bool transform_edit_active_ = false;
    bare::ecs::EntityId transform_edit_entity_ = bare::ecs::kInvalidEntity;
    bare::ecs::Transform transform_edit_before_{};
};

} // namespace bare::editor