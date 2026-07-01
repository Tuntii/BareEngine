#include "PlayerDistBuild.hpp"

#include <fstream>

namespace bare::editor {
namespace {

bool should_skip_project_path(const std::filesystem::path& relative) {
    for (const std::filesystem::path& part : relative) {
        if (part == "dist") {
            return true;
        }
    }
    return false;
}

bool copy_tree(const std::filesystem::path& source, const std::filesystem::path& destination,
               std::string& out_error) {
    std::error_code ec;
    std::filesystem::create_directories(destination, ec);
    for (const auto& entry :
         std::filesystem::recursive_directory_iterator(source, ec)) {
        if (ec) {
            out_error = "Failed to enumerate project files";
            return false;
        }

        const std::filesystem::path relative =
            std::filesystem::relative(entry.path(), source, ec);
        if (ec) {
            out_error = "Failed to compute relative project path";
            return false;
        }
        if (should_skip_project_path(relative)) {
            continue;
        }

        const std::filesystem::path target = destination / relative;
        if (entry.is_directory()) {
            std::filesystem::create_directories(target, ec);
            continue;
        }

        std::filesystem::create_directories(target.parent_path(), ec);
        std::filesystem::copy_file(entry.path(), target,
                                   std::filesystem::copy_options::overwrite_existing, ec);
        if (ec) {
            out_error = "Failed to copy project file: " + entry.path().string();
            return false;
        }
    }
    return true;
}

} // namespace

bool build_player_dist(const Project& project, const std::filesystem::path& bareplayer_exe,
                       const std::filesystem::path& dist_root, PlayerDistResult& out_result,
                       std::string& out_error) {
    out_result = {};
    if (!project.is_open()) {
        out_error = "No project open";
        return false;
    }

    if (!std::filesystem::exists(bareplayer_exe)) {
        out_error = "BarePlayer executable not found: " + bareplayer_exe.string();
        return false;
    }

    std::error_code ec;
    std::filesystem::remove_all(dist_root, ec);
    std::filesystem::create_directories(dist_root, ec);

    const std::filesystem::path project_payload = dist_root / "project";
    if (!copy_tree(project.data().root, project_payload, out_error)) {
        return false;
    }

    const std::filesystem::path player_output =
        dist_root / (project.data().name + ".exe");
    std::filesystem::copy_file(bareplayer_exe, player_output,
                               std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) {
        out_error = "Failed to copy BarePlayer executable";
        return false;
    }

    const std::filesystem::path marker = dist_root / "player_dist_manifest.txt";
    std::ofstream marker_file(marker);
    if (!marker_file.is_open()) {
        out_error = "Failed to write dist manifest";
        return false;
    }
    marker_file << "project=" << project.data().name << '\n';
    marker_file << "player=" << player_output.filename().string() << '\n';
    marker_file << "payload=" << project_payload.generic_string() << '\n';

    out_result.dist_root = dist_root;
    out_result.player_exe = player_output;
    out_result.success = true;
    return true;
}

} // namespace bare::editor