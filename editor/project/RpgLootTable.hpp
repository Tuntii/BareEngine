#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace bare::editor {

struct RpgLootEntry {
    std::string item_id;
    uint32_t count = 1;
    uint32_t weight = 100;
};

struct RpgLootTable {
    std::string name;
    std::vector<RpgLootEntry> entries;
};

class RpgLootTableIO {
public:
    bool load(const std::filesystem::path& path, RpgLootTable& out_table,
              std::string& out_error) const;
    bool save(const std::filesystem::path& path, const RpgLootTable& table,
              std::string& out_error) const;
};

} // namespace bare::editor