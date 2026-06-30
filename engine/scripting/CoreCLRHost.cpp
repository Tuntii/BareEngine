#include "CoreCLRHost.hpp"

#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

#include "bare/core/log.hpp"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <nethost.h>
#include <hostfxr.h>
#include <coreclr_delegates.h>
#endif

namespace bare::scripting {
namespace {

#ifdef _WIN32
std::wstring utf8_to_wide(const std::string& text) {
    if (text.empty()) {
        return {};
    }
    const int size =
        MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring wide(static_cast<size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), wide.data(),
                        size);
    return wide;
}

std::string wide_to_utf8(const std::wstring& text) {
    if (text.empty()) {
        return {};
    }
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()),
                                         nullptr, 0, nullptr, nullptr);
    std::string narrow(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), narrow.data(),
                        size, nullptr, nullptr);
    return narrow;
}

std::string hresult_message(const std::string& context, const std::int32_t code) {
    std::ostringstream stream;
    stream << context << " (HRESULT=0x" << std::hex << static_cast<std::uint32_t>(code) << ")";
    return stream.str();
}

bool file_exists(const std::filesystem::path& path) {
    std::error_code ec;
    return std::filesystem::is_regular_file(path, ec);
}

std::wstring find_dotnet_root() {
    if (const wchar_t* dotnet_root = _wgetenv(L"DOTNET_ROOT"); dotnet_root != nullptr &&
                                                                 dotnet_root[0] != L'\0') {
        return dotnet_root;
    }

    const wchar_t* path_env = _wgetenv(L"PATH");
    if (path_env == nullptr) {
        return {};
    }

    std::wstringstream stream(path_env);
    std::wstring entry;
    while (std::getline(stream, entry, L';')) {
        if (entry.empty()) {
            continue;
        }
        const std::filesystem::path dotnet_exe = std::filesystem::path(entry) / L"dotnet.exe";
        std::error_code ec;
        if (std::filesystem::exists(dotnet_exe, ec)) {
            return std::filesystem::path(entry).parent_path().wstring();
        }
    }

    return {};
}

using hostfxr_initialize_for_runtime_config_fn = std::int32_t(__cdecl*)(
    const char_t* runtime_config_path, const hostfxr_initialize_parameters* parameters,
    hostfxr_handle* host_context_handle);
using hostfxr_get_runtime_delegate_fn = std::int32_t(__cdecl*)(hostfxr_handle host_context_handle,
                                                               hostfxr_delegate_type type,
                                                               void** delegate);
using hostfxr_close_fn = std::int32_t(__cdecl*)(hostfxr_handle host_context_handle);
using hostfxr_set_error_writer_fn = hostfxr_error_writer_fn(__cdecl*)(hostfxr_error_writer_fn);
#endif

} // namespace

struct CoreCLRHost::Impl {
#ifdef _WIN32
    HMODULE hostfxr_module = nullptr;
    hostfxr_handle context = nullptr;
    hostfxr_initialize_for_runtime_config_fn initialize_for_runtime_config = nullptr;
    hostfxr_get_runtime_delegate_fn get_runtime_delegate = nullptr;
    hostfxr_close_fn close = nullptr;
    load_assembly_and_get_function_pointer_fn load_assembly_and_get_function_pointer = nullptr;
    std::wstring script_dir;
#endif
};

CoreCLRHost::CoreCLRHost() : impl_(std::make_unique<Impl>()) {}

CoreCLRHost::~CoreCLRHost() {
    shutdown();
}

bool CoreCLRHost::initialize(const std::string& script_dir) {
#ifndef _WIN32
    last_error_ = "CoreCLR hosting is only supported on Windows";
    BARE_LOG_ERROR(last_error_.c_str());
    return false;
#else
    if (initialized_) {
        return true;
    }

    const std::filesystem::path script_path = std::filesystem::absolute(script_dir);
    const std::filesystem::path hello_dll = script_path / "HelloScript.dll";
    const std::filesystem::path runtime_config = script_path / "HelloScript.runtimeconfig.json";
    const std::filesystem::path api_dll = script_path / "BareEngine.API.dll";

    if (!file_exists(hello_dll)) {
        last_error_ = "HelloScript.dll not found in " + script_path.string();
        BARE_LOG_ERROR(last_error_.c_str());
        return false;
    }
    if (!file_exists(runtime_config)) {
        last_error_ = "HelloScript.runtimeconfig.json not found in " + script_path.string();
        BARE_LOG_ERROR(last_error_.c_str());
        return false;
    }
    if (!file_exists(api_dll)) {
        last_error_ = "BareEngine.API.dll not found in " + script_path.string();
        BARE_LOG_ERROR(last_error_.c_str());
        return false;
    }

    wchar_t hostfxr_path_buffer[MAX_PATH];
    std::size_t hostfxr_path_size = sizeof(hostfxr_path_buffer) / sizeof(wchar_t);

    const std::wstring dotnet_root = find_dotnet_root();
    get_hostfxr_parameters params{};
    params.size = sizeof(params);
    params.assembly_path = hello_dll.wstring().c_str();
    if (!dotnet_root.empty()) {
        params.dotnet_root = dotnet_root.c_str();
    }

    const std::int32_t locate_result =
        get_hostfxr_path(hostfxr_path_buffer, &hostfxr_path_size,
                         dotnet_root.empty() ? &params : &params);
    if (locate_result != 0) {
        last_error_ = hresult_message("get_hostfxr_path failed", locate_result);
        BARE_LOG_ERROR(last_error_.c_str());
        return false;
    }

    impl_->hostfxr_module = LoadLibraryW(hostfxr_path_buffer);
    if (impl_->hostfxr_module == nullptr) {
        last_error_ = "Failed to load hostfxr from " + wide_to_utf8(hostfxr_path_buffer);
        BARE_LOG_ERROR(last_error_.c_str());
        return false;
    }

    auto* set_error_writer = reinterpret_cast<hostfxr_set_error_writer_fn>(
        GetProcAddress(impl_->hostfxr_module, "hostfxr_set_error_writer"));
    if (set_error_writer != nullptr) {
        set_error_writer(
            [](const char_t* message) { BARE_LOG_ERROR(wide_to_utf8(message).c_str()); });
    }

    impl_->initialize_for_runtime_config =
        reinterpret_cast<hostfxr_initialize_for_runtime_config_fn>(
            GetProcAddress(impl_->hostfxr_module, "hostfxr_initialize_for_runtime_config"));
    impl_->get_runtime_delegate = reinterpret_cast<hostfxr_get_runtime_delegate_fn>(
        GetProcAddress(impl_->hostfxr_module, "hostfxr_get_runtime_delegate"));
    impl_->close = reinterpret_cast<hostfxr_close_fn>(
        GetProcAddress(impl_->hostfxr_module, "hostfxr_close"));

    if (impl_->initialize_for_runtime_config == nullptr || impl_->get_runtime_delegate == nullptr ||
        impl_->close == nullptr) {
        last_error_ = "Failed to resolve hostfxr exports";
        BARE_LOG_ERROR(last_error_.c_str());
        shutdown();
        return false;
    }

    hostfxr_initialize_parameters init_params{};
    init_params.size = sizeof(init_params);
    if (!dotnet_root.empty()) {
        init_params.dotnet_root = dotnet_root.c_str();
    }

    const std::int32_t init_result = impl_->initialize_for_runtime_config(
        runtime_config.wstring().c_str(), &init_params, &impl_->context);
    if (init_result != 0 || impl_->context == nullptr) {
        last_error_ = hresult_message("hostfxr_initialize_for_runtime_config failed", init_result);
        BARE_LOG_ERROR(last_error_.c_str());
        shutdown();
        return false;
    }

    void* load_delegate = nullptr;
    const std::int32_t delegate_result = impl_->get_runtime_delegate(
        impl_->context, hdt_load_assembly_and_get_function_pointer, &load_delegate);
    if (delegate_result != 0 || load_delegate == nullptr) {
        last_error_ =
            hresult_message("hostfxr_get_runtime_delegate(load_assembly) failed", delegate_result);
        BARE_LOG_ERROR(last_error_.c_str());
        shutdown();
        return false;
    }

    impl_->load_assembly_and_get_function_pointer =
        reinterpret_cast<load_assembly_and_get_function_pointer_fn>(load_delegate);
    impl_->script_dir = script_path.wstring();
    initialized_ = true;
    return true;
#endif
}

bool CoreCLRHost::run_hello_script() {
#ifndef _WIN32
    last_error_ = "CoreCLR hosting is only supported on Windows";
    return false;
#else
    if (!initialized_ || impl_->load_assembly_and_get_function_pointer == nullptr) {
        last_error_ = "CoreCLRHost is not initialized";
        BARE_LOG_ERROR(last_error_.c_str());
        return false;
    }

    const std::filesystem::path hello_dll =
        std::filesystem::path(impl_->script_dir) / L"HelloScript.dll";
    void* bootstrap_fn = nullptr;
    const std::int32_t load_result = impl_->load_assembly_and_get_function_pointer(
        hello_dll.wstring().c_str(), L"HelloScriptBootstrap, HelloScript", L"Run", nullptr, nullptr,
        &bootstrap_fn);
    if (load_result != 0 || bootstrap_fn == nullptr) {
        last_error_ = hresult_message("load_assembly_and_get_function_pointer(Run) failed",
                                        load_result);
        BARE_LOG_ERROR(last_error_.c_str());
        return false;
    }

    const auto run = reinterpret_cast<component_entry_point_fn>(bootstrap_fn);
    const std::int32_t run_result = run(nullptr, 0);
    if (run_result != 0) {
        last_error_ = hresult_message("HelloScriptBootstrap.Run failed", run_result);
        BARE_LOG_ERROR(last_error_.c_str());
        return false;
    }

    return true;
#endif
}

void CoreCLRHost::shutdown() {
#ifdef _WIN32
    if (impl_->context != nullptr && impl_->close != nullptr) {
        impl_->close(impl_->context);
        impl_->context = nullptr;
    }

    if (impl_->hostfxr_module != nullptr) {
        FreeLibrary(impl_->hostfxr_module);
        impl_->hostfxr_module = nullptr;
    }

    impl_->initialize_for_runtime_config = nullptr;
    impl_->get_runtime_delegate = nullptr;
    impl_->close = nullptr;
    impl_->load_assembly_and_get_function_pointer = nullptr;
#endif
    initialized_ = false;
}

} // namespace bare::scripting