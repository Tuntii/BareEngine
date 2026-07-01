#pragma once

#include <filesystem>
#include <string>

namespace bare::editor {

struct SkillDefinition {
    std::string skill_id;
    std::string name;
    float damage = 0.0f;
    float cooldown_seconds = 0.0f;
    std::string effect_type;
    std::string effect_element;
};

class SkillDefinitionIO {
public:
    bool load(const std::filesystem::path& path, SkillDefinition& out_skill,
              std::string& out_error) const;
    bool save(const std::filesystem::path& path, const SkillDefinition& skill,
              std::string& out_error) const;
};

} // namespace bare::editor