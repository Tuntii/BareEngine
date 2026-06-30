#pragma once

#include <memory>
#include <string>

namespace bare::scripting {

// Hosts the .NET CoreCLR runtime for editor / play-mode scripting.
// Loads managed assemblies via hostfxr (nethost.dll) and invokes Behaviour lifecycle hooks.
class CoreCLRHost {
public:
    CoreCLRHost();
    ~CoreCLRHost();

    CoreCLRHost(const CoreCLRHost&) = delete;
    CoreCLRHost& operator=(const CoreCLRHost&) = delete;

    // script_dir must contain HelloScript.dll, HelloScript.runtimeconfig.json, and BareEngine.API.dll.
    bool initialize(const std::string& script_dir);
    bool run_hello_script();
    void shutdown();

    [[nodiscard]] bool is_initialized() const { return initialized_; }
    [[nodiscard]] const std::string& last_error() const { return last_error_; }

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    bool initialized_ = false;
    std::string last_error_;
};

} // namespace bare::scripting