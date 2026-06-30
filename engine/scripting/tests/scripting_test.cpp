#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include "CoreCLRHost.hpp"

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {

std::string capture_stdout(const std::function<void()>& action) {
#ifdef _WIN32
    int pipe_fds[2] = {};
    if (_pipe(pipe_fds, 65536, _O_TEXT) != 0) {
        return {};
    }

    const int stdout_fd = _fileno(stdout);
    const int saved_stdout = _dup(stdout_fd);
    if (saved_stdout == -1) {
        _close(pipe_fds[0]);
        _close(pipe_fds[1]);
        return {};
    }

    _dup2(pipe_fds[1], stdout_fd);
    _close(pipe_fds[1]);

    action();

    fflush(stdout);
    _dup2(saved_stdout, stdout_fd);
    _close(saved_stdout);

    FILE* read_stream = _fdopen(pipe_fds[0], "r");
    if (read_stream == nullptr) {
        _close(pipe_fds[0]);
        return {};
    }

    std::ostringstream captured;
    char buffer[512];
    while (std::fgets(buffer, sizeof(buffer), read_stream) != nullptr) {
        captured << buffer;
    }
    std::fclose(read_stream);
    return captured.str();
#else
    action();
    return {};
#endif
}

} // namespace

TEST_CASE("CoreCLR host runs HelloScript Awake") {
#ifndef _WIN32
    MESSAGE("CoreCLR hosting is only supported on Windows");
#else
    const std::filesystem::path script_dir = BARE_SCRIPTING_OUTPUT_DIR;
    REQUIRE(std::filesystem::exists(script_dir / "HelloScript.dll"));
    REQUIRE(std::filesystem::exists(script_dir / "HelloScript.runtimeconfig.json"));
    REQUIRE(std::filesystem::exists(script_dir / "BareEngine.API.dll"));

    bare::scripting::CoreCLRHost host;
    REQUIRE(host.initialize(script_dir.string()));

    const std::string output = capture_stdout([&host]() {
        const bool ok = host.run_hello_script();
        REQUIRE(ok);
    });

    CHECK(output.find("Hello from script") != std::string::npos);
#endif
}