#include "EditorApp.hpp"

#include <cmath>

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
#include <windows.h>
#include <d3d12.h>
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

    const auto default_entity = world_.create_entity();
    bare::ecs::Transform default_transform{};
    default_transform.position = {0.0f, 0.0f, 0.0f};
    world_.add_transform(default_entity, default_transform);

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

    ImGui::DockBuilderDockWindow("Hierarchy", dock_left);
    ImGui::DockBuilderDockWindow("Scene Viewport", dock_main);
    ImGui::DockBuilderDockWindow("Inspector", dock_right);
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
        if (ImGui::BeginMenu("BareEngine Editor")) {
            if (ImGui::MenuItem("Exit")) {
                running_ = false;
            }
            ImGui::EndMenu();
        }

        if (play_mode_host_.mode() == EditorMode::Edit) {
            if (ImGui::MenuItem("Play")) {
                play_mode_host_.start(world_);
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
    ImGui::TextUnformatted("Scene");
    ImGui::Separator();
    ImGui::Text("Entities: %u", world_.entity_count());
    for (uint32_t i = 0; i < world_.entity_count(); ++i) {
        if (const bare::ecs::Transform* transform = world_.get_transform(i)) {
            ImGui::BulletText("Entity %u  pos (%.2f, %.2f, %.2f)", i, transform->position.x,
                              transform->position.y, transform->position.z);
        } else {
            ImGui::BulletText("Entity %u", i);
        }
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
    } else {
        scene_viewport_ = {};
    }

    ImGui::End();
    ImGui::PopStyleVar();

    ImGui::Begin("Inspector");
    if (world_.entity_count() > 0) {
        if (bare::ecs::Transform* transform = world_.get_transform(0)) {
            ImGui::TextUnformatted("Entity 0 Transform");
            ImGui::DragFloat3("Position", &transform->position.x, 0.1f);
            ImGui::DragFloat3("Scale", &transform->scale.x, 0.01f, 0.01f, 100.0f);
        } else {
            ImGui::TextUnformatted("No transform on Entity 0");
        }
    } else {
        ImGui::TextUnformatted("No selection");
    }
    ImGui::End();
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

    core::Mat4 world{};
    world.m[0] = world.m[5] = world.m[10] = world.m[15] = 1.0f;
    render_device_->draw_mesh(0, world, 0);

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

} // namespace bare::editor