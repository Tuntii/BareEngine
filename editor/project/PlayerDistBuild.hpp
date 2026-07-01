#pragma once

#include <filesystem>
#include <string>

#include "Project.hpp"

namespace bare::editor {

struct PlayerDistResult {
    std::filesystem::path dist_root;
    std::filesystem::path player_exe;
    bool success = false;
};

bool build_player_dist(const Project& project, const std::filesystem::path& bareplayer_exe,
                       const std::filesystem::path& dist_root, PlayerDistResult& out_result,
                       std::string& out_error);

} // namespace bare::editor