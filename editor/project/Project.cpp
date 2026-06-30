#include "Project.hpp"

#include <fstream>

#include "bare/ecs/scene_serializer.hpp"
#include "nlohmann/json.hpp"

namespace bare::editor {

namespace {

std::string path_to_string(const std::filesystem::path& path) {
    return path.generic_string();
}

} // namespace

bool Project::create_new(const std::filesystem::path& root, const std::string& name) {
    data_ = {};
    data_.name = name;
    data_.root = std::filesystem::absolute(root);
    data_.default_scene = std::filesystem::path("scenes") / "main.scene.json";
    data_.assets_root = "assets";
    data_.scripts_root = "scripts";
    data_.data_root = "data";
    bareproj_path_ = data_.root / (name + ".bareproj");
    is_open_ = true;
    return ensure_directories() && write_bareproj();
}

bool Project::open(const std::filesystem::path& bareproj_path) {
    std::ifstream file(bareproj_path);
    if (!file.is_open()) {
        return false;
    }

    nlohmann::json j;
    file >> j;

    data_ = {};
    data_.version = j.value("version", 1);
    data_.name = j.value("name", "Project");
    data_.root = std::filesystem::absolute(bareproj_path.parent_path());
    if (j.contains("default_scene")) {
        data_.default_scene = j["default_scene"].get<std::string>();
    }
    if (j.contains("assets_root")) {
        data_.assets_root = j["assets_root"].get<std::string>();
    }
    if (j.contains("scripts_root")) {
        data_.scripts_root = j["scripts_root"].get<std::string>();
    }
    if (j.contains("data_root")) {
        data_.data_root = j["data_root"].get<std::string>();
    }

    bareproj_path_ = std::filesystem::absolute(bareproj_path);
    is_open_ = true;
    return true;
}

bool Project::save() const {
    if (!is_open_) {
        return false;
    }
    return write_bareproj();
}

bool Project::save_scene(const bare::ecs::World& world) const {
    if (!is_open_) {
        return false;
    }

    const std::filesystem::path scene_path = this->scene_path();
    std::error_code ec;
    std::filesystem::create_directories(scene_path.parent_path(), ec);

    bare::ecs::SceneSerializer serializer;
    const nlohmann::json scene_json = serializer.to_json(world);

    std::ofstream file(scene_path);
    if (!file.is_open()) {
        return false;
    }
    file << scene_json.dump(2);
    return true;
}

bool Project::load_scene(bare::ecs::World& world) const {
    if (!is_open_) {
        return false;
    }

    const std::filesystem::path scene_path = this->scene_path();
    std::ifstream file(scene_path);
    if (!file.is_open()) {
        return false;
    }

    nlohmann::json scene_json;
    file >> scene_json;

    bare::ecs::SceneSerializer serializer;
    serializer.from_json(scene_json, world);
    return true;
}

std::filesystem::path Project::scene_path() const {
    return data_.root / data_.default_scene;
}

std::filesystem::path Project::assets_path() const {
    return data_.root / data_.assets_root;
}

bool Project::write_bareproj() const {
    nlohmann::json j;
    j["version"] = data_.version;
    j["name"] = data_.name;
    j["default_scene"] = path_to_string(data_.default_scene);
    j["assets_root"] = path_to_string(data_.assets_root);
    j["scripts_root"] = path_to_string(data_.scripts_root);
    j["data_root"] = path_to_string(data_.data_root);

    std::ofstream file(bareproj_path_);
    if (!file.is_open()) {
        return false;
    }
    file << j.dump(2);
    return true;
}

bool Project::ensure_directories() const {
    std::error_code ec;
    std::filesystem::create_directories(data_.root / data_.assets_root, ec);
    std::filesystem::create_directories(data_.root / data_.scripts_root, ec);
    std::filesystem::create_directories(data_.root / data_.data_root, ec);
    std::filesystem::create_directories(scene_path().parent_path(), ec);
    return true;
}

} // namespace bare::editor