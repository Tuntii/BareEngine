#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>

#include "Project.hpp"
#include "bare/ecs/world.hpp"

namespace {

std::filesystem::path resolve_project_bareproj(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--project") == 0 && i + 1 < argc) {
            return std::filesystem::path(argv[i + 1]);
        }
    }

    const std::filesystem::path cwd = std::filesystem::current_path();
    const std::filesystem::path sibling = cwd / "project";
    if (std::filesystem::exists(sibling)) {
        for (const auto& entry : std::filesystem::directory_iterator(sibling)) {
            if (entry.path().extension() == ".bareproj") {
                return entry.path();
            }
        }
    }

    for (const auto& entry : std::filesystem::directory_iterator(cwd)) {
        if (entry.path().extension() == ".bareproj") {
            return entry.path();
        }
    }
    return {};
}

int run_smoke_test(int argc, char** argv) {
    const std::filesystem::path bareproj_path = resolve_project_bareproj(argc, argv);
    if (bareproj_path.empty()) {
        std::cerr << "No .bareproj found for player smoke test\n";
        return 1;
    }

    bare::editor::Project project;
    bare::ecs::World world;
    if (!project.open(bareproj_path)) {
        std::cerr << "Failed to open project: " << bareproj_path << '\n';
        return 1;
    }

    if (!project.load_scene(world)) {
        std::cerr << "Failed to load scene for project: " << project.data().name << '\n';
        return 1;
    }

    std::cout << "[PASS] player_project_loaded name=" << project.data().name
              << " entities=" << world.entity_count() << '\n';
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--test-smoke") == 0) {
            return run_smoke_test(argc, argv);
        }
    }

    return run_smoke_test(argc, argv);
}