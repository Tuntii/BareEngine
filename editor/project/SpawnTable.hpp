#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "bare/core/types.hpp"

namespace bare::editor {

struct SpawnEntry {
    uint32_t mob_id = 0;
    uint32_t count = 1;
    bare::core::Vec3 position{};
    float respawn_seconds = 30.0f;
};

struct SpawnTable {
    std::string name;
    std::vector<SpawnEntry> spawns;
};

class SpawnTableIO {
public:
    bool load(const std::filesystem::path& path, SpawnTable& out_table,
              std::string& out_error) const;
    bool save(const std::filesystem::path& path, const SpawnTable& table,
              std::string& out_error) const;
};

} // namespace bare::editor