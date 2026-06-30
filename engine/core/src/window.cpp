#include "bare/core/window.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace bare::core {

namespace {

constexpr const char* k_window_class_name = "BareEngineWindow";

#ifdef _WIN32
bool register_window_class() {
    WNDCLASSEXA wc{};
    wc.cbSize = sizeof(WNDCLASSEXA);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = reinterpret_cast<WNDPROC>(detail::window_proc);
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.hCursor = LoadCursorA(nullptr, IDC_ARROW);
    wc.lpszClassName = k_window_class_name;
    return RegisterClassExA(&wc) != 0;
}
#endif

} // namespace

long long detail::window_proc(NativeWindowHandle* hwnd, unsigned int msg, unsigned long long wparam,
                              long long lparam) {
#ifdef _WIN32
    auto native_hwnd = reinterpret_cast<HWND>(hwnd);

    if (msg == WM_NCCREATE) {
        auto* create_struct = reinterpret_cast<CREATESTRUCTA*>(lparam);
        SetWindowLongPtrA(native_hwnd, GWLP_USERDATA,
                          reinterpret_cast<LONG_PTR>(create_struct->lpCreateParams));
        return TRUE;
    }

    auto* window = reinterpret_cast<Window*>(GetWindowLongPtrA(native_hwnd, GWLP_USERDATA));
    if (window != nullptr) {
        if (msg == WM_CLOSE) {
            window->open_ = false;
            return 0;
        }

        if (msg == WM_SIZE) {
            window->width_ = static_cast<uint32_t>(LOWORD(lparam));
            window->height_ = static_cast<uint32_t>(HIWORD(lparam));
        }

        if (window->message_callback_ != nullptr) {
            const long long result =
                window->message_callback_(hwnd, msg, wparam, lparam);
            if (result != 0) {
                return result;
            }
        }
    }

    return DefWindowProcA(native_hwnd, msg, static_cast<WPARAM>(wparam), static_cast<LPARAM>(lparam));
#else
    (void)hwnd;
    (void)msg;
    (void)wparam;
    (void)lparam;
    return 0;
#endif
}

Window::Window(const WindowConfig& cfg) : width_(cfg.width), height_(cfg.height) {
#ifdef _WIN32
    static const bool registered = register_window_class();

    if (!registered) {
        open_ = false;
        return;
    }

    HWND hwnd = CreateWindowExA(
        0,
        k_window_class_name,
        cfg.title,
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        static_cast<int>(cfg.width),
        static_cast<int>(cfg.height),
        nullptr,
        nullptr,
        GetModuleHandleA(nullptr),
        this);

    if (hwnd == nullptr) {
        open_ = false;
        return;
    }

    hwnd_ = hwnd;
#else
    (void)cfg;
    open_ = false;
#endif
}

Window::~Window() {
#ifdef _WIN32
    if (hwnd_ != nullptr) {
        DestroyWindow(static_cast<HWND>(hwnd_));
        hwnd_ = nullptr;
    }
#endif
}

bool Window::is_open() const {
    return open_;
}

void* Window::native_handle() const {
    return hwnd_;
}

void Window::show() {
#ifdef _WIN32
    if (hwnd_ != nullptr) {
        ShowWindow(static_cast<HWND>(hwnd_), SW_SHOW);
        UpdateWindow(static_cast<HWND>(hwnd_));
    }
#endif
}

void Window::poll_events() {
#ifdef _WIN32
    MSG msg{};
    while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
#endif
}

void Window::set_message_callback(WindowMessageCallback callback) {
    message_callback_ = callback;
}

uint32_t Window::width() const {
    return width_;
}

uint32_t Window::height() const {
    return height_;
}

} // namespace bare::core