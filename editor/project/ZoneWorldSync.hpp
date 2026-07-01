#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

#include "Project.hpp"
#include "ZoneDefinition.hpp"
#include "bare/ecs/world.hpp"
#include "bare/physics/heightmap.hpp"

namespace bare::editor {

std::filesystem::path zone_json_path(const Project& project, uint16_t zone_id);
std::filesystem::path zone_scene_path(const Project& project, const ZoneDefinition& def);

bool load_zone_definition(const Project& project, uint16_t zone_id, ZoneDefinition& out_def,
                          std::string& out_error);
bool load_zone_terrain(const Project& project, const ZoneDefinition& def,
                       bare::physics::HeightmapTerrain& terrain);
bool zone_scene_exists(const Project& project, const ZoneDefinition& def);
bool load_zone_scene(const Project& project, const ZoneDefinition& def, bare::ecs::World& world);
bool save_zone_scene(const Project& project, ZoneDefinition& def, const bare::ecs::World& world);
bool load_zone_scene_if_present(const Project& project, const ZoneDefinition& def,
                                bare::ecs::World& world);

void sync_zone_portals_to_world(bare::ecs::World& world, const ZoneDefinition& def,
                                float default_trigger_radius = 2.0f);
void remove_zone_portal_entities(bare::ecs::World& world);

void world_to_heightmap_cell(float world_x, float world_z, float cell_size, uint32_t width,
                             uint32_t height, uint32_t& out_x, uint32_t& out_z);

bool apply_terrain_brush_at(bare::physics::HeightmapTerrain& terrain, float world_x,
                            float world_z, uint32_t radius, float strength);

void load_editor_zone_state(const Project& project, uint16_t zone_id, ZoneDefinition& out_zone,
                            bool& out_has_zone, bare::physics::HeightmapTerrain& terrain,
                            bool& out_has_terrain, bare::ecs::World& world);

} // namespace bare::editor