#include "EditorApp.hpp"

#include <cstring>
#include <filesystem>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>

#include "CoreCLRHost.hpp"
#include "m1_checks.hpp"
#include "m2_checks.hpp"
#include "m3_checks.hpp"
#include "m4_checks.hpp"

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

int run_script_test() {
#ifndef _WIN32
    std::cerr << "CoreCLR hosting is only supported on Windows\n";
    return 1;
#else
    const std::filesystem::path script_dir =
        std::filesystem::path(BARE_SCRIPTING_OUTPUT_DIR);
    bare::scripting::CoreCLRHost host;
    if (!host.initialize(script_dir.string())) {
        std::cerr << "CoreCLRHost initialize failed: " << host.last_error() << '\n';
        return 1;
    }

    const std::string output = capture_stdout([&host]() {
        if (!host.run_hello_script()) {
            std::cerr << "run_hello_script failed: " << host.last_error() << '\n';
            std::exit(1);
        }
    });

    if (output.find("Hello from script") == std::string::npos) {
        std::cerr << "Expected stdout to contain \"Hello from script\", got: " << output << '\n';
        return 1;
    }

    std::cout << output;
    return 0;
#endif
}

} // namespace

int run_m1_test() {
    return run_m1_integration_checks();
}

int run_m2_test() {
    return run_m2_integration_checks();
}

int run_m3_test() {
    return run_m3_integration_checks();
}

int run_m4_test() {
    return run_m4_integration_checks();
}

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--test-script") == 0) {
            return run_script_test();
        }
        if (std::strcmp(argv[i], "--test-m1") == 0) {
            return run_m1_test();
        }
        if (std::strcmp(argv[i], "--test-m2") == 0) {
            return run_m2_test();
        }
        if (std::strcmp(argv[i], "--test-m3") == 0) {
            return run_m3_test();
        }
        if (std::strcmp(argv[i], "--test-m4") == 0) {
            return run_m4_test();
        }
    }

    bare::editor::EditorApp app;
    if (!app.init()) {
        return 1;
    }

    while (app.is_running()) {
        app.frame();
    }

    return 0;
}