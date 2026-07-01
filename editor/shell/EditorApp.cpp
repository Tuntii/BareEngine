#include "EditorApp.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>

#include "PlayerDistBuild.hpp"
#include "ZoneAuthoring.hpp"
#include "ZoneDefinition.hpp"
#include "ZoneWorldSync.hpp"

#include "GltfSceneImport.hpp"
#include "SceneEntityDraw.hpp"
#include "bare/asset/gltf_importer.hpp"
#include "bare/core/types.hpp"
#include "imgui.h"
#include "imgui_impl_dx12.h"
#include "imgui_impl_win32.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <commdlg.h>
#include <d3d12.h>
#include <windows.h>
#endif

#include "imgui_internal.h"

#ifdef _WIN32
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hwnd, UINT msg, WPARAM wparam,
                                                             LPARAM lparam);
#endif

namespace bare::editor {
namespace {

#ifdef _WIN32
struct SrvDescriptorAllocator {
    ID3D12DescriptorHeap* heap = nullptr;
    D3D12_CPU_DESCRIPTOR_HANDLE heap_start_cpu{};
    D3D12_GPU_DESCRIPTOR_HANDLE heap_start_gpu{};
    UINT heap_handle_increment = 0;
    int next_free_index = 0;
    int capacity = 0;

    void create(ID3D12Device* device, ID3D12DescriptorHeap* descriptor_heap) {
        heap = descriptor_heap;
        const D3D12_DESCRIPTOR_HEAP_DESC desc = heap->GetDesc();
        heap_start_cpu = heap->GetCPUDescriptorHandleForHeapStart();
        heap_start_gpu = heap->GetGPUDescriptorHandleForHeapStart();
        heap_handle_increment =
            device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        capacity = static_cast<int>(desc.NumDescriptors);
        next_free_index = 0;
    }

    void alloc(D3D12_CPU_DESCRIPTOR_HANDLE* out_cpu, D3D12_GPU_DESCRIPTOR_HANDLE* out_gpu) {
        if (next_free_index >= capacity) {
            return;
        }

        out_cpu->ptr = heap_start_cpu.ptr +
                       static_cast<SIZE_T>(next_free_index) * heap_handle_increment;
        out_gpu->ptr = heap_start_gpu.ptr +
                       static_cast<SIZE_T>(next_free_index) * heap_handle_increment;
        ++next_free_index;
    }

    void free(D3D12_CPU_DESCRIPTOR_HANDLE cpu, D3D12_GPU_DESCRIPTOR_HANDLE gpu) {
        const int cpu_index =
            static_cast<int>((cpu.ptr - heap_start_cpu.ptr) / heap_handle_increment);
        const int gpu_index =
            static_cast<int>((gpu.ptr - heap_start_gpu.ptr) / heap_handle_increment);
        if (cpu_index == gpu_index && cpu_index < next_free_index) {
            --next_free_index;
        }
    }
};

SrvDescriptorAllocator g_srv_allocator;

long long window_message_callback(void* hwnd, unsigned int msg, unsigned long long wparam,
                                  long long lparam) {
    return ImGui_ImplWin32_WndProcHandler(static_cast<HWND>(hwnd), msg,
                                          static_cast<WPARAM>(wparam),
                                          static_cast<LPARAM>(lparam));
}
#endif

} // namespace

EditorApp::~EditorApp() {
    shutdown();
}

bool EditorApp::init() {
#ifdef _WIN32
    window_.set_message_callback(window_message_callback);
    window_.show();

    render_device_ = render::create_device(render::Backend::DX12);
    if (render_device_ == nullptr) {
        return false;
    }

    render::RenderDesc render_desc{};
    render_desc.window_handle = window_.native_handle();
    render_desc.width = window_.width();
    render_desc.height = window_.height();
    render_desc.backend = render::Backend::DX12;
    if (!render_device_->init(render_desc)) {
        return false;
    }

    render_width_ = render_desc.width;
    render_height_ = render_desc.height;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    ImGui::StyleColorsDark();

    ImGui_ImplWin32_Init(window_.native_handle());

    const render::Dx12BackendHandles dx12 = render_device_->get_dx12_handles();
    auto* device = static_cast<ID3D12Device*>(dx12.device);
    auto* command_queue = static_cast<ID3D12CommandQueue*>(dx12.command_queue);
    auto* srv_heap = static_cast<ID3D12DescriptorHeap*>(dx12.srv_descriptor_heap);
    g_srv_allocator.create(device, srv_heap);

    ImGui_ImplDX12_InitInfo init_info{};
    init_info.Device = device;
    init_info.CommandQueue = command_queue;
    init_info.NumFramesInFlight = static_cast<int>(dx12.num_frames_in_flight);
    init_info.RTVFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
    init_info.DSVFormat = DXGI_FORMAT_D32_FLOAT;
    init_info.SrvDescriptorHeap = srv_heap;
    init_info.SrvDescriptorAllocFn =
        [](ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE* out_cpu,
           D3D12_GPU_DESCRIPTOR_HANDLE* out_gpu) {
            g_srv_allocator.alloc(out_cpu, out_gpu);
        };
    init_info.SrvDescriptorFreeFn =
        [](ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE cpu,
           D3D12_GPU_DESCRIPTOR_HANDLE gpu) { g_srv_allocator.free(cpu, gpu); };

    if (!ImGui_ImplDX12_Init(&init_info)) {
        return false;
    }

    const auto default_entity = world_.create_entity("Cube");
    bare::ecs::Transform default_transform{};
    default_transform.position = {0.0f, 0.0f, 0.0f};
    world_.add_transform(default_entity, default_transform);
    selected_entity_ = default_entity;

    play_mode_host_.set_script_runtime(&script_runtime_);
    play_mode_host_.set_project(&project_);
#ifndef BARE_SCRIPTING_OUTPUT_DIR
#define BARE_SCRIPTING_OUTPUT_DIR "build/scripting"
#endif
    script_runtime_.initialize(BARE_SCRIPTING_OUTPUT_DIR);
    module_registry_.register_builtin_modules();
    create_default_project();

    imgui_initialized_ = true;
    running_ = true;
    return true;
#else
    return false;
#endif
}

bool EditorApp::is_running() const {
    return running_ && window_.is_open();
}

void EditorApp::frame() {
    if (!running_) {
        return;
    }

    window_.poll_events();
    if (!window_.is_open()) {
        running_ = false;
        return;
    }

    handle_resize();

#ifdef _WIN32
    ImGui_ImplDX12_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    ImGuiIO& io = ImGui::GetIO();
    if (play_mode_host_.mode() == EditorMode::Edit && !io.WantTextInput) {
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z)) {
            transform_undo_stack_.undo(world_);
        }
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y)) {
            transform_undo_stack_.redo(world_);
        }
    }

    if (play_mode_host_.is_running()) {
        play_mode_host_.update(world_, ImGui::GetIO().DeltaTime);
    }

    build_imgui_ui();

    ImGui::Render();
    render_frame();
#endif
}

void EditorApp::shutdown() {
#ifdef _WIN32
    if (imgui_initialized_) {
        ImGui_ImplDX12_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        imgui_initialized_ = false;
    }
#endif

    render_device_.reset();
    running_ = false;
}

void EditorApp::handle_resize() {
#ifdef _WIN32
    const uint32_t width = window_.width();
    const uint32_t height = window_.height();
    if (width == 0 || height == 0) {
        return;
    }

    if (width == render_width_ && height == render_height_) {
        return;
    }

    if (imgui_initialized_) {
        ImGui_ImplDX12_InvalidateDeviceObjects();
    }

    render_device_->resize(width, height);
    render_width_ = width;
    render_height_ = height;

    if (imgui_initialized_) {
        ImGui_ImplDX12_CreateDeviceObjects();
    }
#endif
}

void EditorApp::setup_default_docking_layout() {
    if (docking_layout_initialized_) {
        return;
    }

    docking_layout_initialized_ = true;

    ImGuiID dockspace_id = ImGui::GetID("MainDockSpace");
    ImGui::DockBuilderRemoveNode(dockspace_id);
    ImGui::DockBuilderAddNode(dockspace_id, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dockspace_id, ImGui::GetMainViewport()->Size);

    ImGuiID dock_main = dockspace_id;
    ImGuiID dock_left =
        ImGui::DockBuilderSplitNode(dock_main, ImGuiDir_Left, 0.22f, nullptr, &dock_main);
    ImGuiID dock_right =
        ImGui::DockBuilderSplitNode(dock_main, ImGuiDir_Right, 0.26f, nullptr, &dock_main);
    ImGuiID dock_bottom =
        ImGui::DockBuilderSplitNode(dock_main, ImGuiDir_Down, 0.28f, nullptr, &dock_main);

    ImGui::DockBuilderDockWindow("Hierarchy", dock_left);
    ImGui::DockBuilderDockWindow("Scene Viewport", dock_main);
    ImGui::DockBuilderDockWindow("Inspector", dock_right);
    ImGui::DockBuilderDockWindow("Asset Browser", dock_bottom);
    ImGui::DockBuilderFinish(dockspace_id);
}

void EditorApp::build_imgui_ui() {
    setup_default_docking_layout();

    ImGuiWindowFlags dockspace_window_flags = ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoDocking;
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::SetNextWindowViewport(viewport->ID);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    dockspace_window_flags |= ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
                              ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("DockSpaceHost", nullptr, dockspace_window_flags);
    ImGui::PopStyleVar(3);

    if (ImGui::BeginMenuBar()) {
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("New Project")) {
                create_default_project();
            }
            if (ImGui::MenuItem("Open Project...")) {
                open_project();
            }
            if (ImGui::MenuItem("Save Project")) {
                save_project();
            }
            if (ImGui::MenuItem("Import glTF...")) {
                import_gltf_asset();
            }
            if (ImGui::MenuItem("Import Terrain Heightmap...")) {
                import_terrain_heightmap();
            }
            if (ImGui::MenuItem("Build Player")) {
                build_player_package();
            }
            if (ImGui::MenuItem("Exit")) {
                running_ = false;
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Edit")) {
            const bool can_undo = transform_undo_stack_.can_undo();
            const bool can_redo = transform_undo_stack_.can_redo();
            if (ImGui::MenuItem("Undo Transform", "Ctrl+Z", false, can_undo)) {
                transform_undo_stack_.undo(world_);
            }
            if (ImGui::MenuItem("Redo Transform", "Ctrl+Y", false, can_redo)) {
                transform_undo_stack_.redo(world_);
            }
            ImGui::EndMenu();
        }

        if (play_mode_host_.mode() == EditorMode::Edit) {
            if (ImGui::MenuItem("Play")) {
                const uint16_t play_zone =
                    has_active_zone_ ? active_zone_.zone_id : selected_zone_id_;
                ensure_play_player(world_, play_zone);
                if (play_mode_host_.start(world_)) {
                    module_registry_.notify_play_started(make_module_context());
                }
            }
        } else {
            if (ImGui::MenuItem("Stop")) {
                play_mode_host_.stop(world_);
            }
        }

        ImGui::Separator();
        ImGui::TextUnformatted(play_mode_host_.is_running() ? "Mode: Running" : "Mode: Edit");
        ImGui::Separator();
        ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);
        ImGui::EndMenuBar();
    }

    ImGuiID dockspace_id = ImGui::GetID("MainDockSpace");
    ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_PassthruCentralNode);
    ImGui::End();

    ImGui::Begin("Hierarchy");
    if (project_.is_open()) {
        ImGui::Text("Project: %s", project_.data().name.c_str());
    }
    ImGui::Separator();
    if (play_mode_host_.mode() == EditorMode::Edit) {
        if (ImGui::Button("Create Entity")) {
            const auto entity = world_.create_entity("Entity");
            world_.add_transform(entity, {});
            selected_entity_ = entity;
        }
        ImGui::SameLine();
        if (ImGui::Button("Delete Selected") &&
            selected_entity_ != bare::ecs::kInvalidEntity && world_.is_alive(selected_entity_)) {
            world_.destroy_entity(selected_entity_);
            selected_entity_ = bare::ecs::kInvalidEntity;
        }
    }
    ImGui::Text("Entities: %u", world_.entity_count());
    for (bare::ecs::EntityId root : world_.get_root_entities()) {
        draw_hierarchy_entity(root, 0);
    }
    ImGui::End();

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("Scene Viewport", nullptr,
                 ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse |
                     ImGuiWindowFlags_NoBackground);

    const ImVec2 canvas_pos = ImGui::GetCursorScreenPos();
    const ImVec2 canvas_size = ImGui::GetContentRegionAvail();
    if (canvas_size.x > 1.0f && canvas_size.y > 1.0f) {
        const ImVec2 main_viewport_pos = ImGui::GetMainViewport()->Pos;
        const float rel_x = canvas_pos.x - main_viewport_pos.x;
        const float rel_y = canvas_pos.y - main_viewport_pos.y;
        scene_viewport_.x = static_cast<uint32_t>(rel_x > 0.0f ? rel_x : 0.0f);
        scene_viewport_.y = static_cast<uint32_t>(rel_y > 0.0f ? rel_y : 0.0f);
        scene_viewport_.width = static_cast<uint32_t>(canvas_size.x);
        scene_viewport_.height = static_cast<uint32_t>(canvas_size.y);

        draw_viewport_grid(canvas_pos.x, canvas_pos.y, canvas_size.x, canvas_size.y);
        draw_zone_boundary_overlay(canvas_pos.x, canvas_pos.y, canvas_size.x, canvas_size.y);
        if (play_mode_host_.mode() == EditorMode::Edit) {
            draw_translate_gizmo();
        }
    } else {
        scene_viewport_ = {};
    }

    ImGui::End();
    ImGui::PopStyleVar();

    ImGui::Begin("Inspector");
    if (selected_entity_ != bare::ecs::kInvalidEntity && world_.is_alive(selected_entity_)) {
        ImGui::Text("Entity: %s", world_.get_name(selected_entity_).c_str());
        if (play_mode_host_.mode() == EditorMode::Edit) {
            char name_buffer[128] = {};
            const std::string& current_name = world_.get_name(selected_entity_);
            std::snprintf(name_buffer, sizeof(name_buffer), "%s", current_name.c_str());
            if (ImGui::InputText("Name", name_buffer, sizeof(name_buffer))) {
                world_.set_name(selected_entity_, name_buffer);
            }

            bare::ecs::EntityId parent = world_.get_parent(selected_entity_);
            int parent_display = parent == bare::ecs::kInvalidParent ? -1 : static_cast<int>(parent);
            if (ImGui::InputInt("Parent ID", &parent_display)) {
                if (parent_display < 0) {
                    world_.set_parent(selected_entity_, bare::ecs::kInvalidParent);
                } else if (world_.is_alive(static_cast<bare::ecs::EntityId>(parent_display))) {
                    world_.set_parent(selected_entity_,
                                      static_cast<bare::ecs::EntityId>(parent_display));
                }
            }
        }

        if (bare::ecs::Transform* transform = world_.get_transform(selected_entity_)) {
            ImGui::Separator();
            ImGui::TextUnformatted("Transform");
            if (play_mode_host_.mode() == EditorMode::Edit) {
                ImGui::DragFloat3("Position", &transform->position.x, 0.05f);
                if (ImGui::IsItemActivated()) {
                    begin_transform_edit(selected_entity_);
                }
                if (ImGui::IsItemDeactivatedAfterEdit()) {
                    commit_transform_edit(selected_entity_);
                }
                ImGui::DragFloat3("Rotation", &transform->rotation_euler.x, 0.5f);
                if (ImGui::IsItemActivated()) {
                    begin_transform_edit(selected_entity_);
                }
                if (ImGui::IsItemDeactivatedAfterEdit()) {
                    commit_transform_edit(selected_entity_);
                }
                ImGui::DragFloat3("Scale", &transform->scale.x, 0.01f, 0.01f, 100.0f);
                if (ImGui::IsItemActivated()) {
                    begin_transform_edit(selected_entity_);
                }
                if (ImGui::IsItemDeactivatedAfterEdit()) {
                    commit_transform_edit(selected_entity_);
                }
            } else {
                ImGui::Text("Position: %.2f, %.2f, %.2f", transform->position.x,
                            transform->position.y, transform->position.z);
            }
        }

        if (const bare::ecs::MeshRenderer* mesh = world_.get_mesh_renderer(selected_entity_)) {
            ImGui::Separator();
            ImGui::Text("Mesh handle: %u", mesh->mesh_handle);
            ImGui::Text("Asset: %s", mesh->asset_path.c_str());
        }

        if (const bare::ecs::ScriptComponent* script = world_.get_script(selected_entity_)) {
            ImGui::Separator();
            ImGui::Text("Script: %s", script->type_name.c_str());
        }

        if (bare::ecs::ZoneId* zone = world_.get_zone_id(selected_entity_)) {
            ImGui::Separator();
            int zone_value = zone->zone_id;
            if (ImGui::InputInt("Zone ID", &zone_value)) {
                zone->zone_id = static_cast<uint16_t>(zone_value < 0 ? 0 : zone_value);
            }
        }

        if (bare::ecs::SpawnPoint* spawn = world_.get_spawn_point(selected_entity_)) {
            ImGui::Separator();
            int mob_id = static_cast<int>(spawn->mob_id);
            if (ImGui::InputInt("Mob ID", &mob_id)) {
                spawn->mob_id = mob_id < 0 ? 0U : static_cast<uint32_t>(mob_id);
            }
            ImGui::DragFloat("Respawn (s)", &spawn->respawn_seconds, 0.5f, 0.0f, 600.0f);
        }

        if (bare::ecs::DialogBinding* dialog = world_.get_dialog_binding(selected_entity_)) {
            ImGui::Separator();
            char dialog_buffer[128] = {};
            std::snprintf(dialog_buffer, sizeof(dialog_buffer), "%s", dialog->dialog_id.c_str());
            if (ImGui::InputText("Dialog ID", dialog_buffer, sizeof(dialog_buffer))) {
                dialog->dialog_id = dialog_buffer;
            }
        }

        if (bare::ecs::LootBinding* loot = world_.get_loot_binding(selected_entity_)) {
            ImGui::Separator();
            char loot_buffer[256] = {};
            std::snprintf(loot_buffer, sizeof(loot_buffer), "%s", loot->loot_table.c_str());
            if (ImGui::InputText("Loot Table", loot_buffer, sizeof(loot_buffer))) {
                loot->loot_table = loot_buffer;
            }
        }

        if (bare::ecs::Portal* portal = world_.get_portal(selected_entity_)) {
            ImGui::Separator();
            int target_zone = portal->target_zone;
            if (ImGui::InputInt("Target Zone", &target_zone)) {
                portal->target_zone =
                    static_cast<uint16_t>(target_zone < 0 ? 0 : target_zone);
            }
            ImGui::DragFloat3("Target Position", &portal->target_position.x, 0.1f);
            ImGui::DragFloat("Trigger Radius", &portal->trigger_radius, 0.05f, 0.1f, 50.0f);
        }

        if (play_mode_host_.mode() == EditorMode::Edit) {
            ImGui::Separator();
            ImGui::TextUnformatted("Add Component");
            if (world_.get_zone_id(selected_entity_) == nullptr &&
                ImGui::Button("Add ZoneId")) {
                bare::ecs::ZoneId zone{};
                zone.zone_id = has_active_zone_ ? active_zone_.zone_id : 1;
                world_.add_zone_id(selected_entity_, zone);
            }
            if (world_.get_spawn_point(selected_entity_) == nullptr &&
                ImGui::Button("Add SpawnPoint")) {
                world_.add_spawn_point(selected_entity_, {});
            }
            if (world_.get_portal(selected_entity_) == nullptr && ImGui::Button("Add Portal")) {
                bare::ecs::Portal portal{};
                portal.trigger_radius = 2.0f;
                world_.add_portal(selected_entity_, portal);
            }
            if (world_.get_dialog_binding(selected_entity_) == nullptr &&
                ImGui::Button("Add DialogBinding")) {
                world_.add_dialog_binding(selected_entity_, {});
            }
            if (world_.get_loot_binding(selected_entity_) == nullptr &&
                ImGui::Button("Add LootBinding")) {
                world_.add_loot_binding(selected_entity_, {});
            }
        }
    } else {
        ImGui::TextUnformatted("No selection");
    }

    if (play_mode_host_.mode() == EditorMode::Edit) {
        ImGui::Separator();
        ImGui::TextUnformatted("Gizmo");
        int gizmo_mode = static_cast<int>(gizmo_mode_);
        ImGui::RadioButton("Translate", &gizmo_mode, static_cast<int>(GizmoMode::Translate));
        ImGui::SameLine();
        ImGui::RadioButton("Rotate", &gizmo_mode, static_cast<int>(GizmoMode::Rotate));
        ImGui::SameLine();
        ImGui::RadioButton("Scale", &gizmo_mode, static_cast<int>(GizmoMode::Scale));
        gizmo_mode_ = static_cast<GizmoMode>(gizmo_mode);
    }
    ImGui::End();

    ImGui::Begin("Terrain Tools");
    ImGui::Text("Terrain loaded: %s", has_terrain_ ? "yes" : "no");
    if (has_terrain_) {
        ImGui::Text("Size: %ux%u", terrain_.width(), terrain_.height());
    }
    ImGui::SliderInt("Brush Radius", &brush_radius_, 1, 16);
    ImGui::DragFloat("Brush Strength", &brush_strength_, 0.1f, 0.1f, 10.0f);
    if (ImGui::Button("Apply Brush")) {
        apply_terrain_brush();
    }
    ImGui::End();

    ImGui::Begin("Zone Tools");
    int zone_id_input = static_cast<int>(selected_zone_id_);
    if (ImGui::InputInt("Zone ID", &zone_id_input)) {
        selected_zone_id_ = static_cast<uint16_t>(zone_id_input < 1 ? 1 : zone_id_input);
    }
    if (ImGui::Button("Load Zone")) {
        reload_zone_state(selected_zone_id_);
    }

    if (has_active_zone_) {
        ImGui::Separator();
        ImGui::Text("Zone: %s (%u)", active_zone_.name.c_str(), active_zone_.zone_id);
        ImGui::DragFloat3("Bounds Min", &active_zone_.bounds.min.x, 1.0f);
        ImGui::DragFloat3("Bounds Max", &active_zone_.bounds.max.x, 1.0f);
        if (ImGui::Button("Save Zone")) {
            save_active_zone();
        }
        if (ImGui::Button("Save Zone Scene")) {
            save_active_zone_scene();
        }
        if (ImGui::Button("Sync Portals from Zone JSON")) {
            sync_portals_from_zone();
        }

        ImGui::Separator();
        ImGui::TextUnformatted("Spawn Tables");
        for (int i = 0; i < static_cast<int>(active_zone_.spawn_tables.size()); ++i) {
            const bool selected = selected_spawn_table_index_ == i;
            if (ImGui::Selectable(active_zone_.spawn_tables[static_cast<size_t>(i)].c_str(),
                                    selected)) {
                load_spawn_table_for_editing(i);
            }
        }
        if (ImGui::Button("Add Spawn Table")) {
            const std::string rel =
                "data/spawns/zone" + std::to_string(active_zone_.zone_id) + "_mobs.json";
            link_spawn_table_to_zone(active_zone_, rel);
            active_spawn_table_rel_ = rel;
            active_spawn_table_.name =
                "Zone" + std::to_string(active_zone_.zone_id) + "Mobs";
            selected_spawn_table_index_ =
                static_cast<int>(active_zone_.spawn_tables.size()) - 1;
        }
        if (selected_spawn_table_index_ >= 0 &&
            selected_spawn_table_index_ <
                static_cast<int>(active_zone_.spawn_tables.size())) {
            char name_buffer[128] = {};
            std::snprintf(name_buffer, sizeof(name_buffer), "%s",
                          active_spawn_table_.name.c_str());
            if (ImGui::InputText("Table Name", name_buffer, sizeof(name_buffer))) {
                active_spawn_table_.name = name_buffer;
            }
            ImGui::Text("Entries: %zu", active_spawn_table_.spawns.size());
            if (ImGui::Button("Add Spawn Entry")) {
                active_spawn_table_.spawns.push_back({});
            }
            if (ImGui::Button("Save Spawn Table")) {
                save_active_spawn_table();
            }
        }
    } else {
        ImGui::TextUnformatted("No active zone definition");
    }
    ImGui::End();

    draw_asset_browser();
    module_registry_.draw_panels(make_module_context());
}

void EditorApp::draw_viewport_grid(float origin_x, float origin_y, float width, float height) {
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const float grid_step = 32.0f;
    const ImU32 minor_color = IM_COL32(90, 90, 90, 90);
    const ImU32 major_color = IM_COL32(120, 120, 120, 140);

    for (float x = 0.0f; x <= width; x += grid_step) {
        const ImU32 color = (static_cast<int>(x / grid_step) % 4 == 0) ? major_color : minor_color;
        draw_list->AddLine(ImVec2(origin_x + x, origin_y),
                           ImVec2(origin_x + x, origin_y + height), color);
    }

    for (float y = 0.0f; y <= height; y += grid_step) {
        const ImU32 color = (static_cast<int>(y / grid_step) % 4 == 0) ? major_color : minor_color;
        draw_list->AddLine(ImVec2(origin_x, origin_y + y),
                           ImVec2(origin_x + width, origin_y + y), color);
    }
}

void EditorApp::render_frame() {
#ifdef _WIN32
    render_device_->set_scene_viewport(scene_viewport_);

    render_device_->begin_frame();
    render_scene_entities();

    auto* command_list =
        static_cast<ID3D12GraphicsCommandList*>(render_device_->get_command_list());
    const render::Dx12BackendHandles dx12 = render_device_->get_dx12_handles();
    auto* srv_heap = static_cast<ID3D12DescriptorHeap*>(dx12.srv_descriptor_heap);
    if (command_list != nullptr && srv_heap != nullptr) {
        ID3D12DescriptorHeap* heaps[] = {srv_heap};
        command_list->SetDescriptorHeaps(1, heaps);
        ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), command_list);
    }

    render_device_->end_frame();
#endif
}

void EditorApp::render_scene_entities() {
    for (bare::ecs::EntityId i = 0; i < world_.slot_count(); ++i) {
        if (!world_.is_alive(i)) {
            continue;
        }
        const bare::ecs::Transform* transform = world_.get_transform(i);
        if (transform == nullptr) {
            continue;
        }

        if (const bare::ecs::MeshRenderer* mesh = world_.get_mesh_renderer(i)) {
            (void)mesh;
            ensure_entity_mesh_loaded(i);
        }

        render::MeshHandle mesh_handle = render::kInvalidMeshHandle;
        if (!resolve_entity_mesh_draw(world_, i, mesh_handle)) {
            continue;
        }

        render_device_->draw_mesh(mesh_handle, build_world_matrix(*transform), 0);
    }
}

bare::core::Mat4 EditorApp::build_world_matrix(const bare::ecs::Transform& transform) const {
    bare::core::Mat4 matrix{};
    matrix.m[0] = transform.scale.x;
    matrix.m[5] = transform.scale.y;
    matrix.m[10] = transform.scale.z;
    matrix.m[12] = transform.position.x;
    matrix.m[13] = transform.position.y;
    matrix.m[14] = transform.position.z;
    matrix.m[15] = 1.0f;
    return matrix;
}

void EditorApp::create_default_project() {
    const std::filesystem::path project_root =
        std::filesystem::current_path() / "projects" / "DefaultProject";
    if (!project_.create_new(project_root, "DefaultProject")) {
        return;
    }
    world_.clear();
    selected_entity_ = bare::ecs::kInvalidEntity;
    imported_mesh_handles_.clear();
    has_terrain_ = false;

    active_zone_ = {};
    active_zone_.zone_id = 1;
    active_zone_.name = "DefaultZone";
    active_zone_.bounds.min = {-100.0f, 0.0f, -100.0f};
    active_zone_.bounds.max = {100.0f, 50.0f, 100.0f};
    has_active_zone_ = true;
    selected_zone_id_ = 1;

    std::string zone_error;
    const bare::editor::SpawnTable default_spawns{"DefaultZoneMobs", {}};
    (void)persist_zone_with_scene(project_, active_zone_, default_spawns,
                                  {{"Zone1Marker", {0.0f, 0.0f, 0.0f}}}, zone_error);

    reload_zone_state(selected_zone_id_);
    project_.save_scene(world_);
    transform_undo_stack_.clear();
    refresh_asset_catalog();
    module_registry_.notify_project_opened(make_module_context());
}

void EditorApp::open_project() {
#ifdef _WIN32
    char file_path[MAX_PATH] = {};
    OPENFILENAMEA ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = static_cast<HWND>(window_.native_handle());
    ofn.lpstrFilter = "BareEngine Project\0*.bareproj\0All Files\0*.*\0";
    ofn.lpstrFile = file_path;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    ofn.lpstrTitle = "Open BareEngine Project";
    if (!GetOpenFileNameA(&ofn)) {
        return;
    }

    world_.clear();
    selected_entity_ = bare::ecs::kInvalidEntity;
    imported_mesh_handles_.clear();
    has_terrain_ = false;
    has_active_zone_ = false;
    if (!project_.open(file_path) || !project_.load_scene(world_)) {
        project_ = Project{};
        return;
    }
    reload_zone_state(selected_zone_id_);
    transform_undo_stack_.clear();
    refresh_asset_catalog();
    module_registry_.notify_project_opened(make_module_context());
#endif
}

void EditorApp::save_project() {
    if (!project_.is_open()) {
        return;
    }
    project_.save_scene(world_);
    project_.save();
}

void EditorApp::import_gltf_asset() {
#ifdef _WIN32
    if (!project_.is_open() || render_device_ == nullptr) {
        return;
    }

    char file_path[MAX_PATH] = {};
    OPENFILENAMEA ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = static_cast<HWND>(window_.native_handle());
    ofn.lpstrFilter = "glTF Files\0*.gltf;*.glb\0All Files\0*.*\0";
    ofn.lpstrFile = file_path;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    ofn.lpstrTitle = "Import glTF Mesh";
    if (!GetOpenFileNameA(&ofn)) {
        return;
    }

    GltfImportResult result{};
    std::string error;
    if (!import_gltf_into_scene(project_, world_, file_path, render_device_.get(), result, error)) {
        return;
    }

    if (result.mesh_handle != render::kInvalidMeshHandle) {
        const std::filesystem::path source_path = file_path;
        const std::string relative_asset =
            (std::filesystem::path("assets") / source_path.filename()).generic_string();
        imported_mesh_handles_[relative_asset] = result.mesh_handle;
    }

    selected_entity_ = result.entity;
    save_project();
#endif
}

void EditorApp::ensure_entity_mesh_loaded(bare::ecs::EntityId entity) {
    bare::ecs::MeshRenderer* mesh = world_.get_mesh_renderer(entity);
    if (mesh == nullptr || mesh->mesh_handle != bare::ecs::kUnloadedMeshHandle ||
        mesh->asset_path.empty()) {
        return;
    }

    const auto found = imported_mesh_handles_.find(mesh->asset_path);
    if (found != imported_mesh_handles_.end()) {
        mesh->mesh_handle = found->second;
        return;
    }

    const std::filesystem::path asset_path = project_.data().root / mesh->asset_path;
    bare::asset::GltfImporter importer;
    std::string error;
    const auto mesh_data = importer.import_file(asset_path, error);
    if (!mesh_data.has_value()) {
        return;
    }

    std::vector<render::MeshUploadVertex> upload_vertices(mesh_data->vertices.size());
    for (size_t i = 0; i < mesh_data->vertices.size(); ++i) {
        std::memcpy(upload_vertices[i].position, mesh_data->vertices[i].position,
                    sizeof(float) * 3);
        std::memcpy(upload_vertices[i].color, mesh_data->vertices[i].color, sizeof(float) * 4);
    }

    render::MeshUploadDesc upload{};
    upload.vertices = upload_vertices.data();
    upload.vertex_count = static_cast<uint32_t>(upload_vertices.size());
    upload.indices = mesh_data->indices.data();
    upload.index_count = static_cast<uint32_t>(mesh_data->indices.size());
    const render::MeshHandle handle = render_device_->register_mesh(upload);
    if (handle == render::kInvalidMeshHandle) {
        return;
    }
    mesh->mesh_handle = handle;
    imported_mesh_handles_[mesh->asset_path] = handle;
}

void EditorApp::draw_hierarchy_entity(bare::ecs::EntityId entity, int depth) {
    if (!world_.is_alive(entity)) {
        return;
    }

    ImGui::Indent(static_cast<float>(depth));
    const bool selected = selected_entity_ == entity;
    const std::string label =
        world_.get_name(entity) + "##" + std::to_string(entity);
    if (ImGui::Selectable(label.c_str(), selected)) {
        selected_entity_ = entity;
    }

    if (play_mode_host_.mode() == EditorMode::Edit && ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("ENTITY_ID")) {
            const auto dragged = *static_cast<const bare::ecs::EntityId*>(payload->Data);
            if (dragged != entity) {
                world_.set_parent(dragged, entity);
            }
        }
        ImGui::EndDragDropTarget();
    }

    if (play_mode_host_.mode() == EditorMode::Edit && ImGui::BeginDragDropSource()) {
        if (ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
            ImGui::SetDragDropPayload("ENTITY_ID", &entity, sizeof(entity));
            ImGui::Text("Reparent %s", world_.get_name(entity).c_str());
            ImGui::EndDragDropSource();
        }
    }

    for (bare::ecs::EntityId child : world_.get_children(entity)) {
        draw_hierarchy_entity(child, depth + 1);
    }
    ImGui::Unindent(static_cast<float>(depth));
}

void EditorApp::draw_translate_gizmo() {
    if (selected_entity_ == bare::ecs::kInvalidEntity || !world_.is_alive(selected_entity_)) {
        return;
    }
    bare::ecs::Transform* transform = world_.get_transform(selected_entity_);
    if (transform == nullptr) {
        return;
    }

    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 size = ImGui::GetContentRegionAvail();
    const ImVec2 center{origin.x + size.x * 0.5f, origin.y + size.y * 0.5f};

    draw_list->AddLine(center, {center.x + 40.0f, center.y}, IM_COL32(255, 64, 64, 255), 2.0f);
    draw_list->AddLine(center, {center.x, center.y - 40.0f}, IM_COL32(64, 255, 64, 255), 2.0f);
    draw_list->AddLine(center, {center.x - 28.0f, center.y + 28.0f}, IM_COL32(64, 128, 255, 255),
                       2.0f);

    if (!ImGui::IsWindowHovered()) {
        return;
    }

    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        begin_transform_edit(selected_entity_);
    }

    if (gizmo_mode_ == GizmoMode::Translate && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
        const ImVec2 delta = ImGui::GetIO().MouseDelta;
        transform->position.x += delta.x * 0.01f;
        transform->position.y -= delta.y * 0.01f;
    } else if (gizmo_mode_ == GizmoMode::Rotate && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
        transform->rotation_euler.y += ImGui::GetIO().MouseDelta.x * 0.5f;
    } else if (gizmo_mode_ == GizmoMode::Scale && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
        const float delta = ImGui::GetIO().MouseDelta.y * 0.01f;
        auto clamp_min = [](float value) { return value < 0.01f ? 0.01f : value; };
        transform->scale.x = clamp_min(transform->scale.x + delta);
        transform->scale.y = clamp_min(transform->scale.y + delta);
        transform->scale.z = clamp_min(transform->scale.z + delta);
    }

    if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
        commit_transform_edit(selected_entity_);
    }
}

void EditorApp::import_terrain_heightmap() {
#ifdef _WIN32
    if (!project_.is_open()) {
        return;
    }

    char file_path[MAX_PATH] = {};
    OPENFILENAMEA ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = static_cast<HWND>(window_.native_handle());
    ofn.lpstrFilter = "Raw Heightmap\0*.raw\0All Files\0*.*\0";
    ofn.lpstrFile = file_path;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    ofn.lpstrTitle = "Import Terrain Heightmap";
    if (!GetOpenFileNameA(&ofn)) {
        return;
    }

    const std::filesystem::path source_path = file_path;
    std::error_code ec;
    const std::filesystem::path dest_path =
        project_.assets_path() / "terrain" / source_path.filename();
    std::filesystem::create_directories(dest_path.parent_path(), ec);
    std::filesystem::copy_file(source_path, dest_path,
                               std::filesystem::copy_options::overwrite_existing, ec);

    const auto file_size = std::filesystem::file_size(dest_path, ec);
    const uint32_t cell_count = static_cast<uint32_t>(file_size / sizeof(float));
    const uint32_t dim = static_cast<uint32_t>(std::sqrt(static_cast<double>(cell_count)));
    if (dim == 0 || dim * dim != cell_count) {
        return;
    }

    if (!terrain_.load_raw(dest_path, dim, dim, 1.0f)) {
        return;
    }
    has_terrain_ = true;
    if (has_active_zone_) {
        active_zone_.terrain_path =
            (std::filesystem::path("assets") / "terrain" / source_path.filename()).generic_string();
        save_active_zone();
    }
#endif
}

void EditorApp::apply_terrain_brush() {
    if (!has_terrain_) {
        return;
    }

    float world_x = static_cast<float>(terrain_.width()) * terrain_.cell_size() * 0.5f;
    float world_z = static_cast<float>(terrain_.height()) * terrain_.cell_size() * 0.5f;
    if (selected_entity_ != bare::ecs::kInvalidEntity) {
        if (const bare::ecs::Transform* transform = world_.get_transform(selected_entity_)) {
            world_x = transform->position.x;
            world_z = transform->position.z;
        }
    }

    apply_terrain_brush_at(terrain_, world_x, world_z, static_cast<uint32_t>(brush_radius_),
                           brush_strength_);

    if (project_.is_open() && has_active_zone_ && !active_zone_.terrain_path.empty()) {
        const std::filesystem::path terrain_path = project_.data().root / active_zone_.terrain_path;
        terrain_.save_raw(terrain_path);
    }
}

void EditorApp::sync_portals_from_zone() {
    if (!has_active_zone_) {
        return;
    }
    sync_zone_portals_to_world(world_, active_zone_);
}

void EditorApp::reload_zone_state(uint16_t zone_id) {
    selected_zone_id_ = zone_id;
    has_active_zone_ =
        load_editor_zone(project_, zone_id, world_, active_zone_, terrain_, has_terrain_);
    selected_spawn_table_index_ = -1;
    active_spawn_table_rel_.clear();
    active_spawn_table_ = {};
    if (has_active_zone_ && !active_zone_.spawn_tables.empty()) {
        load_spawn_table_for_editing(0);
    }
}

void EditorApp::load_spawn_table_for_editing(int table_index) {
    if (!has_active_zone_ || table_index < 0 ||
        table_index >= static_cast<int>(active_zone_.spawn_tables.size())) {
        return;
    }

    selected_spawn_table_index_ = table_index;
    active_spawn_table_rel_ = active_zone_.spawn_tables[static_cast<size_t>(table_index)];
    std::string error;
    SpawnTableIO{}.load(spawn_table_path(project_, active_spawn_table_rel_), active_spawn_table_,
                        error);
}

void EditorApp::save_active_spawn_table() {
    if (!project_.is_open() || !has_active_zone_ || active_spawn_table_rel_.empty()) {
        return;
    }

    std::string error;
    if (!persist_spawn_table(project_, active_spawn_table_rel_, active_spawn_table_, error)) {
        return;
    }

    save_active_zone();
}

void EditorApp::save_active_zone_scene() {
    if (!project_.is_open() || !has_active_zone_) {
        return;
    }

    if (!save_zone_scene(project_, active_zone_, world_)) {
        return;
    }
    save_active_zone();
}

void EditorApp::save_active_zone() {
    if (!project_.is_open() || !has_active_zone_) {
        return;
    }

    std::string error;
    const std::filesystem::path zone_path =
        project_.data().root / project_.data().data_root / "zones" /
        ("zone_" + std::to_string(active_zone_.zone_id) + ".json");
    ZoneDefinitionIO{}.save(zone_path, active_zone_, error);
}

EditorModuleContext& EditorApp::make_module_context() {
    module_context_.project = &project_;
    module_context_.world = &world_;
    module_context_.play_mode_host = &play_mode_host_;
    module_context_.selected_entity = &selected_entity_;
    return module_context_;
}

void EditorApp::refresh_asset_catalog() {
    asset_entries_.clear();
    selected_asset_index_ = -1;
    if (project_.is_open()) {
        (void)enumerate_project_assets(project_, asset_entries_);
    }
}

void EditorApp::place_selected_asset() {
    if (!project_.is_open() || render_device_ == nullptr || selected_asset_index_ < 0 ||
        selected_asset_index_ >= static_cast<int>(asset_entries_.size())) {
        return;
    }

    const AssetEntry& entry = asset_entries_[static_cast<size_t>(selected_asset_index_)];
    GltfImportResult result{};
    std::string error;
    if (!place_asset_in_scene(project_, world_, entry, render_device_.get(), result, error)) {
        return;
    }

    if (result.mesh_handle != bare::render::kInvalidMeshHandle) {
        imported_mesh_handles_[entry.relative_path.generic_string()] = result.mesh_handle;
    }
    selected_entity_ = result.entity;
}

void EditorApp::draw_asset_browser() {
    ImGui::Begin("Asset Browser");
    if (!project_.is_open()) {
        ImGui::TextUnformatted("No project open");
        ImGui::End();
        return;
    }

    if (ImGui::Button("Refresh")) {
        refresh_asset_catalog();
    }
    ImGui::SameLine();
    if (ImGui::Button("Place Selected") &&
        play_mode_host_.mode() == EditorMode::Edit) {
        place_selected_asset();
    }

    ImGui::Separator();
    for (int i = 0; i < static_cast<int>(asset_entries_.size()); ++i) {
        const AssetEntry& entry = asset_entries_[static_cast<size_t>(i)];
        const bool selected = selected_asset_index_ == i;
        const std::string label = entry.relative_path.generic_string();
        if (ImGui::Selectable(label.c_str(), selected)) {
            selected_asset_index_ = i;
        }

        if (play_mode_host_.mode() == EditorMode::Edit && ImGui::BeginDragDropSource()) {
            ImGui::SetDragDropPayload("ASSET_INDEX", &i, sizeof(i));
            ImGui::TextUnformatted(label.c_str());
            ImGui::EndDragDropSource();
        }
    }

    if (play_mode_host_.mode() == EditorMode::Edit && ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("ASSET_INDEX")) {
            const int index = *static_cast<const int*>(payload->Data);
            if (index >= 0 && index < static_cast<int>(asset_entries_.size())) {
                selected_asset_index_ = index;
                place_selected_asset();
            }
        }
        ImGui::EndDragDropTarget();
    }

    if (selected_asset_index_ >= 0 &&
        selected_asset_index_ < static_cast<int>(asset_entries_.size())) {
        const AssetEntry& entry = asset_entries_[static_cast<size_t>(selected_asset_index_)];
        AssetThumbnailInfo thumbnail{};
        std::string thumb_error;
        if (query_asset_thumbnail(project_, entry, thumbnail, thumb_error)) {
            ImGui::Separator();
            ImGui::Text("Preview: %s", thumbnail.label.c_str());
            if (thumbnail.supported && thumbnail.vertex_count > 0) {
                ImGui::Text("Vertices: %u  Indices: %u", thumbnail.vertex_count,
                            thumbnail.index_count);
            }
        }
    }
    ImGui::End();
}

void EditorApp::build_player_package() {
    if (!project_.is_open()) {
        return;
    }

    save_project();
#ifndef BARE_PLAYER_EXE_PATH
#define BARE_PLAYER_EXE_PATH ""
#endif
    const std::filesystem::path bareplayer_exe = BARE_PLAYER_EXE_PATH;
    const std::filesystem::path dist_root = project_.data().root / "dist";
    PlayerDistResult result{};
    std::string error;
    (void)build_player_dist(project_, bareplayer_exe, dist_root, result, error);
}

void EditorApp::begin_transform_edit(bare::ecs::EntityId entity) {
    if (play_mode_host_.mode() != EditorMode::Edit || !world_.is_alive(entity)) {
        return;
    }
    const bare::ecs::Transform* transform = world_.get_transform(entity);
    if (transform == nullptr) {
        return;
    }
    transform_edit_active_ = true;
    transform_edit_entity_ = entity;
    transform_edit_before_ = *transform;
}

void EditorApp::commit_transform_edit(bare::ecs::EntityId entity) {
    if (!transform_edit_active_ || transform_edit_entity_ != entity) {
        return;
    }

    transform_edit_active_ = false;
    const bare::ecs::Transform* transform = world_.get_transform(entity);
    if (transform == nullptr) {
        transform_edit_entity_ = bare::ecs::kInvalidEntity;
        return;
    }

    transform_undo_stack_.push_edit(entity, transform_edit_before_, *transform);
    transform_edit_entity_ = bare::ecs::kInvalidEntity;
}

void EditorApp::draw_zone_boundary_overlay(float origin_x, float origin_y, float width,
                                           float height) {
    if (!has_active_zone_) {
        return;
    }

    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const float scale = 0.1f;
    const float min_x = origin_x + width * 0.5f + active_zone_.bounds.min.x * scale;
    const float max_x = origin_x + width * 0.5f + active_zone_.bounds.max.x * scale;
    const float min_y = origin_y + height * 0.5f - active_zone_.bounds.min.z * scale;
    const float max_y = origin_y + height * 0.5f - active_zone_.bounds.max.z * scale;
    const ImU32 color = IM_COL32(80, 180, 255, 200);
    draw_list->AddRect(ImVec2(min_x, min_y), ImVec2(max_x, max_y), color, 0.0f, 0, 2.0f);
}

} // namespace bare::editor