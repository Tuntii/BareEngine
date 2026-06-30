#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "bare/core/window.hpp"
#include "bare/render/device.hpp"

TEST_CASE("DX12 device init and draw frame") {
    bare::core::WindowConfig cfg{.title = "R", .width = 800, .height = 600};
    bare::core::Window win(cfg);
    bare::render::RenderDesc desc{};
    desc.window_handle = win.native_handle();
    desc.width = 800;
    desc.height = 600;
    auto dev = bare::render::create_device(bare::render::Backend::DX12);
    REQUIRE(dev != nullptr);
    CHECK(dev->init(desc) == true);
    dev->begin_frame();
    dev->draw_mesh(0, bare::core::Mat4{}, 0);
    dev->end_frame();
}