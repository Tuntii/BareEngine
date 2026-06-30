#include "ScriptRuntime.hpp"

#include "NativeWorldBridge.hpp"
#include "bare/core/log.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <filesystem>
#include <nethost.h>
#include <hostfxr.h>
#include <coreclr_delegates.h>
#endif

namespace bare::scripting {
namespace {

#ifdef _WIN32
using component_entry_point_fn = int (*)(void*, int);

std::wstring utf8_to_wide(const std::string& text) {
    if (text.empty()) {
        return {};
    }
    const int size =
        MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring wide(static_cast<size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), wide.data(), size);
    return wide;
}

bool load_delegate(hostfxr_handle context, load_assembly_and_get_function_pointer_fn loader,
                   const std::wstring& assembly_path, const wchar_t* type_name,
                   const wchar_t* method_name, void** out_fn) {
    return loader(assembly_path.c_str(), type_name, method_name, nullptr, nullptr, out_fn) == 0 &&
           *out_fn != nullptr;
}
#endif

} // namespace

struct ScriptRuntime::Impl {
#ifdef _WIN32
    HMODULE hostfxr_module = nullptr;
    hostfxr_handle context = nullptr;
    load_assembly_and_get_function_pointer_fn load_fn = nullptr;
    component_entry_point_fn register_native = nullptr;
    component_entry_point_fn start_entity = nullptr;
    component_entry_point_fn update_all = nullptr;
    component_entry_point_fn clear_scripts = nullptr;
    std::wstring move_script_dll;
#endif
};

ScriptRuntime::ScriptRuntime() : impl_(std::make_unique<Impl>()) {}

ScriptRuntime::~ScriptRuntime() {
    shutdown();
}

bool ScriptRuntime::initialize(const std::string& script_dir) {
#ifndef _WIN32
    last_error_ = "ScriptRuntime only supported on Windows";
    return false;
#else
    if (initialized_) {
        return true;
    }

    const std::filesystem::path script_path = std::filesystem::absolute(script_dir);
    const std::filesystem::path move_dll = script_path / "MoveScript.dll";
    const std::filesystem::path runtime_config = script_path / "MoveScript.runtimeconfig.json";
    if (!std::filesystem::exists(move_dll) || !std::filesystem::exists(runtime_config)) {
        last_error_ = "MoveScript assemblies not found in " + script_path.string();
        return false;
    }

    wchar_t hostfxr_path_buffer[MAX_PATH];
    std::size_t hostfxr_path_size = sizeof(hostfxr_path_buffer) / sizeof(wchar_t);
    get_hostfxr_parameters params{};
    params.size = sizeof(params);
    params.assembly_path = move_dll.wstring().c_str();
    if (get_hostfxr_path(hostfxr_path_buffer, &hostfxr_path_size, &params) != 0) {
        last_error_ = "get_hostfxr_path failed";
        return false;
    }

    impl_->hostfxr_module = LoadLibraryW(hostfxr_path_buffer);
    if (impl_->hostfxr_module == nullptr) {
        last_error_ = "Failed to load hostfxr";
        return false;
    }

    auto* initialize_for_runtime_config = reinterpret_cast<int(__cdecl*)(const char_t*,
                                                                          const void*, void**)>(
        GetProcAddress(impl_->hostfxr_module, "hostfxr_initialize_for_runtime_config"));
    auto* get_runtime_delegate = reinterpret_cast<int(__cdecl*)(void*, int, void**)>(
        GetProcAddress(impl_->hostfxr_module, "hostfxr_get_runtime_delegate"));
    auto* close = reinterpret_cast<int(__cdecl*)(void*)>(
        GetProcAddress(impl_->hostfxr_module, "hostfxr_close"));

    if (initialize_for_runtime_config == nullptr || get_runtime_delegate == nullptr ||
        close == nullptr) {
        last_error_ = "Failed to resolve hostfxr exports";
        shutdown();
        return false;
    }

    hostfxr_handle context = nullptr;
    if (initialize_for_runtime_config(runtime_config.wstring().c_str(), nullptr, &context) != 0 ||
        context == nullptr) {
        last_error_ = "hostfxr_initialize_for_runtime_config failed";
        shutdown();
        return false;
    }
    impl_->context = context;

    void* load_delegate_ptr = nullptr;
    if (get_runtime_delegate(context, hdt_load_assembly_and_get_function_pointer,
                             &load_delegate_ptr) != 0 ||
        load_delegate_ptr == nullptr) {
        last_error_ = "Failed to get load_assembly delegate";
        shutdown();
        return false;
    }

    impl_->load_fn = reinterpret_cast<load_assembly_and_get_function_pointer_fn>(load_delegate_ptr);
    impl_->move_script_dll = move_dll.wstring();

    void* fn = nullptr;
    if (!load_delegate(context, impl_->load_fn, impl_->move_script_dll,
                       L"MoveScriptBootstrap, MoveScript", L"RegisterNative", &fn)) {
        last_error_ = "Failed to load RegisterNative";
        shutdown();
        return false;
    }
    impl_->register_native = reinterpret_cast<component_entry_point_fn>(fn);

    if (!load_delegate(context, impl_->load_fn, impl_->move_script_dll,
                       L"MoveScriptBootstrap, MoveScript", L"StartEntity", &fn)) {
        last_error_ = "Failed to load StartEntity";
        shutdown();
        return false;
    }
    impl_->start_entity = reinterpret_cast<component_entry_point_fn>(fn);

    if (!load_delegate(context, impl_->load_fn, impl_->move_script_dll,
                       L"MoveScriptBootstrap, MoveScript", L"UpdateAll", &fn)) {
        last_error_ = "Failed to load UpdateAll";
        shutdown();
        return false;
    }
    impl_->update_all = reinterpret_cast<component_entry_point_fn>(fn);

    if (!load_delegate(context, impl_->load_fn, impl_->move_script_dll,
                       L"MoveScriptBootstrap, MoveScript", L"Clear", &fn)) {
        last_error_ = "Failed to load Clear";
        shutdown();
        return false;
    }
    impl_->clear_scripts = reinterpret_cast<component_entry_point_fn>(fn);

    const NativeScriptApi api = make_native_script_api();
    if (impl_->register_native(const_cast<NativeScriptApi*>(&api), sizeof(NativeScriptApi)) != 0) {
        last_error_ = "RegisterNative failed";
        shutdown();
        return false;
    }

    initialized_ = true;
    return true;
#endif
}

bool ScriptRuntime::on_play_start(bare::ecs::World& world) {
#ifndef _WIN32
    (void)world;
    return false;
#else
    if (!initialized_ || impl_->start_entity == nullptr) {
        return false;
    }

    set_active_world(&world);
    for (bare::ecs::EntityId i = 0; i < world.slot_count(); ++i) {
        if (!world.is_alive(i)) {
            continue;
        }
        if (const bare::ecs::ScriptComponent* script = world.get_script(i)) {
            if (script->type_name == "MoveScript") {
                if (impl_->start_entity(reinterpret_cast<void*>(static_cast<uintptr_t>(i)), 0) !=
                    0) {
                    last_error_ = "StartEntity failed";
                    return false;
                }
            }
        }
    }
    return true;
#endif
}

void ScriptRuntime::on_play_stop() {
#ifdef _WIN32
    if (initialized_ && impl_->clear_scripts != nullptr) {
        impl_->clear_scripts(nullptr, 0);
    }
#endif
    set_active_world(nullptr);
}

void ScriptRuntime::update(bare::ecs::World& world, float dt) {
#ifdef _WIN32
    if (!initialized_ || impl_->update_all == nullptr) {
        return;
    }
    set_active_world(&world);
    float dt_value = dt;
    impl_->update_all(reinterpret_cast<void*>(&dt_value), 0);
#else
    (void)world;
    (void)dt;
#endif
}

void ScriptRuntime::shutdown() {
#ifdef _WIN32
    on_play_stop();
    if (impl_->context != nullptr) {
        auto* close = reinterpret_cast<int(__cdecl*)(void*)>(
            GetProcAddress(impl_->hostfxr_module, "hostfxr_close"));
        if (close != nullptr) {
            close(impl_->context);
        }
        impl_->context = nullptr;
    }
    if (impl_->hostfxr_module != nullptr) {
        FreeLibrary(impl_->hostfxr_module);
        impl_->hostfxr_module = nullptr;
    }
    impl_->load_fn = nullptr;
    impl_->register_native = nullptr;
    impl_->start_entity = nullptr;
    impl_->update_all = nullptr;
    impl_->clear_scripts = nullptr;
#endif
    initialized_ = false;
}

} // namespace bare::scripting