#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include "bare/ecs/world.hpp"

namespace bare::editor {

struct ProjectData {
    int version = 1;
    std::string name;
    std::filesystem::path root;
    std::filesystem::path default_scene;
    std::filesystem::path assets_root{"assets"};
    std::filesystem::path scripts_root{"scripts"};
    std::filesystem::path data_root{"data"};
};

class Project {
public:
    bool create_new(const std::filesystem::path& root, const std::string& name);
    bool open(const std::filesystem::path& bareproj_path);
    bool save() const;
    bool save_scene(const bare::ecs::World& world) const;
    bool load_scene(bare::ecs::World& world) const;

    const ProjectData& data() const { return data_; }
    bool is_open() const { return is_open_; }
    std::filesystem::path scene_path() const;
    std::filesystem::path assets_path() const;

private:
    bool write_bareproj() const;
    bool ensure_directories() const;

    ProjectData data_{};
    std::filesystem::path bareproj_path_;
    bool is_open_ = false;
};

} // namespace bare::editor