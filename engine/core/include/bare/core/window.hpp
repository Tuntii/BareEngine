#pragma once

#include <cstdint>

namespace bare::core {

struct NativeWindowHandle;

namespace detail {
long long window_proc(NativeWindowHandle* hwnd, unsigned int msg, unsigned long long wparam,
                      long long lparam);
}

struct WindowConfig {
    const char* title = "BareEngine";
    uint32_t width = 1280;
    uint32_t height = 720;
};

class Window {
public:
    explicit Window(const WindowConfig& cfg);
    ~Window();

    bool is_open() const;
    void* native_handle() const;
    void poll_events();
    uint32_t width() const;
    uint32_t height() const;

private:
    friend long long detail::window_proc(NativeWindowHandle*, unsigned int, unsigned long long,
                                         long long);

    void* hwnd_ = nullptr;
    bool open_ = true;
    uint32_t width_ = 0;
    uint32_t height_ = 0;
};

} // namespace bare::core