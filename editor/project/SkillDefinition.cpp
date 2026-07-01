#include "SkillDefinition.hpp"

#include <fstream>

#include "nlohmann/json.hpp"

namespace bare::editor {

bool SkillDefinitionIO::load(const std::filesystem::path& path, SkillDefinition& out_skill,
                              std::string& out_error) const {
    std::ifstream file(path);
    if (!file.is_open()) {
        out_error = "Failed to open skill file";
        return false;
    }

    nlohmann::json j;
    try {
        file >> j;
    } catch (const std::exception&) {
        out_error = "Invalid skill JSON";
        return false;
    }

    out_skill = {};
    out_skill.skill_id = j.value("skill_id", "");
    out_skill.name = j.value("name", "");
    out_skill.damage = j.value("damage", 0.0f);
    out_skill.cooldown_seconds = j.value("cooldown_seconds", 0.0f);
    if (j.contains("effect") && j["effect"].is_object()) {
        const auto& effect = j["effect"];
        out_skill.effect_type = effect.value("type", "");
        out_skill.effect_element = effect.value("element", "");
    } else {
        out_skill.effect_type = j.value("effect_type", "");
        out_skill.effect_element = j.value("effect_element", "");
    }
    return !out_skill.skill_id.empty();
}

bool SkillDefinitionIO::save(const std::filesystem::path& path, const SkillDefinition& skill,
                             std::string& out_error) const {
    nlohmann::json j;
    j["skill_id"] = skill.skill_id;
    j["name"] = skill.name;
    j["damage"] = skill.damage;
    j["cooldown_seconds"] = skill.cooldown_seconds;
    j["effect"] = {{"type", skill.effect_type}, {"element", skill.effect_element}};

    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);

    std::ofstream file(path);
    if (!file.is_open()) {
        out_error = "Failed to write skill file";
        return false;
    }
    file << j.dump(2);
    return true;
}

} // namespace bare::editor