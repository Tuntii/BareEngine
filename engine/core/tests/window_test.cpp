#include "doctest/doctest.h"
#include "bare/core/window.hpp"

TEST_CASE("Window creates with title") {
    bare::core::WindowConfig cfg{ .title = "Test", .width = 800, .height = 600 };
    bare::core::Window win(cfg);
    CHECK(win.is_open() == true);
    CHECK(win.native_handle() != nullptr);
    win.poll_events();
}