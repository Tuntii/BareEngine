#pragma once

#include <filesystem>
#include <string>

namespace bare::editor {

struct ItemDefinition {
    std::string item_id;
    std::string name;
    std::string type;
    float stat_value = 0.0f;
    std::string effect_type;
};

class ItemDefinitionIO {
public:
    bool load(const std::filesystem::path& path, ItemDefinition& out_item,
              std::string& out_error) const;
    bool save(const std::filesystem::path& path, const ItemDefinition& item,
              std::string& out_error) const;
};

} // namespace bare::editor