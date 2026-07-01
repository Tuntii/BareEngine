#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "Project.hpp"
#include "SpawnTable.hpp"
#include "ZoneDefinition.hpp"
#include "bare/ecs/world.hpp"
#include "bare/physics/heightmap.hpp"

namespace bare::editor {

struct ZoneSceneMarker {
    std::string entity_name;
    bare::core::Vec3 position{};
};

std::filesystem::path spawn_table_path(const Project& project, const std::string& rel_path);

bool persist_spawn_table(const Project& project, const std::string& rel_path,
                         const SpawnTable& table, std::string& out_error);

bool link_spawn_table_to_zone(ZoneDefinition& zone, const std::string& rel_path);

bool persist_zone_with_scene(const Project& project, ZoneDefinition zone,
                             const SpawnTable& spawn_table,
                             const std::vector<ZoneSceneMarker>& markers,
                             std::string& out_error);

bare::ecs::EntityId ensure_play_player(bare::ecs::World& world, uint16_t zone_id,
                                       const bare::core::Vec3& position = {});

bool load_editor_zone(const Project& project, uint16_t zone_id, bare::ecs::World& world,
                      ZoneDefinition& out_def, bare::physics::HeightmapTerrain& terrain,
                      bool& out_has_terrain);

} // namespace bare::editor