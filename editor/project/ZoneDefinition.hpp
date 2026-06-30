#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "bare/core/types.hpp"

namespace bare::editor {

struct ZonePortalDef {
    std::string id;
    bare::core::Vec3 position{};
    uint16_t target_zone = 0;
    bare::core::Vec3 target_position{};
};

struct ZoneDefinition {
    uint16_t zone_id = 0;
    std::string name;
    bare::core::AABB bounds{};
    std::string terrain_path;
    std::string scene_path;
    std::vector<std::string> spawn_tables;
    std::vector<ZonePortalDef> portals;
};

class ZoneDefinitionIO {
public:
    bool load(const std::filesystem::path& path, ZoneDefinition& out_def,
              std::string& out_error) const;
    bool save(const std::filesystem::path& path, const ZoneDefinition& def,
              std::string& out_error) const;
};

} // namespace bare::editor