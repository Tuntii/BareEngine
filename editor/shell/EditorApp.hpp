#pragma once

#include <cstdint>
#include <memory>

#include "bare/core/window.hpp"
#include "bare/ecs/world.hpp"
#include "bare/render/device.hpp"

#include "PlayModeHost.hpp"

namespace bare::editor {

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
    void handle_resize();
    void render_frame();

    core::Window window_{{.title = "BareEngine Editor", .width = 1280, .height = 720}};
    std::unique_ptr<render::IRenderDevice> render_device_;
    bool running_ = false;
    bool imgui_initialized_ = false;
    bool docking_layout_initialized_ = false;
    uint32_t render_width_ = 0;
    uint32_t render_height_ = 0;
    render::SceneViewport scene_viewport_{};
    bare::ecs::World world_{};
    PlayModeHost play_mode_host_{};
};

} // namespace bare::editor