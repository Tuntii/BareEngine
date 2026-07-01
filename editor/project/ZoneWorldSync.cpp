#include "ZoneWorldSync.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>

#include "bare/ecs/scene_serializer.hpp"

namespace bare::editor {
namespace {

std::string default_zone_scene_rel(uint16_t zone_id) {
    return (std::filesystem::path("scenes") / ("zone_" + std::to_string(zone_id) + ".scene.json"))
        .generic_string();
}

bool infer_heightmap_dimensions(const std::filesystem::path& path, uint32_t& out_width,
                                uint32_t& out_height) {
    std::error_code ec;
    const auto file_size = std::filesystem::file_size(path, ec);
    if (ec || file_size % sizeof(float) != 0) {
        return false;
    }
    const uint32_t cell_count = static_cast<uint32_t>(file_size / sizeof(float));
    const uint32_t dim = static_cast<uint32_t>(std::sqrt(static_cast<double>(cell_count)));
    if (dim == 0 || dim * dim != cell_count) {
        return false;
    }
    out_width = dim;
    out_height = dim;
    return true;
}

} // namespace

std::filesystem::path zone_json_path(const Project& project, uint16_t zone_id) {
    return project.data().root / project.data().data_root / "zones" /
           ("zone_" + std::to_string(zone_id) + ".json");
}

std::filesystem::path zone_scene_path(const Project& project, const ZoneDefinition& def) {
    const std::string rel = def.scene_path.empty() ? default_zone_scene_rel(def.zone_id)
                                                   : def.scene_path;
    return project.data().root / rel;
}

bool load_zone_definition(const Project& project, uint16_t zone_id, ZoneDefinition& out_def,
                          std::string& out_error) {
    ZoneDefinitionIO io;
    return io.load(zone_json_path(project, zone_id), out_def, out_error);
}

bool load_zone_terrain(const Project& project, const ZoneDefinition& def,
                       bare::physics::HeightmapTerrain& terrain) {
    if (def.terrain_path.empty()) {
        return false;
    }

    const std::filesystem::path terrain_file = project.data().root / def.terrain_path;
    uint32_t width = 0;
    uint32_t height = 0;
    if (!infer_heightmap_dimensions(terrain_file, width, height)) {
        return false;
    }
    return terrain.load_raw(terrain_file, width, height, 1.0f);
}

bool zone_scene_exists(const Project& project, const ZoneDefinition& def) {
    std::error_code ec;
    return std::filesystem::exists(zone_scene_path(project, def), ec);
}

bool load_zone_scene(const Project& project, const ZoneDefinition& def, bare::ecs::World& world) {
    const std::filesystem::path scene_path = zone_scene_path(project, def);
    std::ifstream file(scene_path);
    if (!file.is_open()) {
        return false;
    }

    nlohmann::json scene_json;
    try {
        file >> scene_json;
    } catch (const std::exception&) {
        return false;
    }

    bare::ecs::SceneSerializer serializer;
    serializer.from_json(scene_json, world);
    return true;
}

bool save_zone_scene(const Project& project, ZoneDefinition& def, const bare::ecs::World& world) {
    if (def.scene_path.empty()) {
        def.scene_path = default_zone_scene_rel(def.zone_id);
    }

    const std::filesystem::path scene_path = zone_scene_path(project, def);
    std::error_code ec;
    std::filesystem::create_directories(scene_path.parent_path(), ec);

    bare::ecs::SceneSerializer serializer;
    const nlohmann::json scene_json = serializer.to_json(world);

    std::ofstream file(scene_path);
    if (!file.is_open()) {
        return false;
    }
    file << scene_json.dump(2);
    return file.good();
}

bool load_zone_scene_if_present(const Project& project, const ZoneDefinition& def,
                                bare::ecs::World& world) {
    if (!zone_scene_exists(project, def)) {
        return true;
    }
    return load_zone_scene(project, def, world);
}

void remove_zone_portal_entities(bare::ecs::World& world) {
    std::vector<bare::ecs::EntityId> to_remove;
    for (bare::ecs::EntityId i = 0; i < world.slot_count(); ++i) {
        if (!world.is_alive(i)) {
            continue;
        }
        const std::string& name = world.get_name(i);
        if (name.rfind("Portal_", 0) == 0) {
            to_remove.push_back(i);
        }
    }
    for (const auto id : to_remove) {
        world.destroy_entity(id);
    }
}

void sync_zone_portals_to_world(bare::ecs::World& world, const ZoneDefinition& def,
                                float default_trigger_radius) {
    for (const ZonePortalDef& portal_def : def.portals) {
        const std::string entity_name = "Portal_" + portal_def.id;
        if (world.find_entity_by_name(entity_name) != bare::ecs::kInvalidEntity) {
            continue;
        }

        const auto entity = world.create_entity(entity_name);
        bare::ecs::Transform transform{};
        transform.position = portal_def.position;
        world.add_transform(entity, transform);

        bare::ecs::Portal portal{};
        portal.target_zone = portal_def.target_zone;
        portal.target_position = portal_def.target_position;
        portal.trigger_radius = default_trigger_radius;
        world.add_portal(entity, portal);
    }
}

void world_to_heightmap_cell(float world_x, float world_z, float cell_size, uint32_t width,
                             uint32_t height, uint32_t& out_x, uint32_t& out_z) {
    const int32_t x = static_cast<int32_t>(std::floor(world_x / cell_size));
    const int32_t z = static_cast<int32_t>(std::floor(world_z / cell_size));
    const int32_t max_x = static_cast<int32_t>(width) - 1;
    const int32_t max_z = static_cast<int32_t>(height) - 1;
    out_x = static_cast<uint32_t>(std::clamp(x, 0, max_x));
    out_z = static_cast<uint32_t>(std::clamp(z, 0, max_z));
}

bool apply_terrain_brush_at(bare::physics::HeightmapTerrain& terrain, float world_x,
                            float world_z, uint32_t radius, float strength) {
    if (terrain.width() == 0 || terrain.height() == 0) {
        return false;
    }

    uint32_t cx = 0;
    uint32_t cz = 0;
    world_to_heightmap_cell(world_x, world_z, terrain.cell_size(), terrain.width(),
                           terrain.height(), cx, cz);
    terrain.brush_raise(cx, cz, radius, strength);
    return true;
}

void load_editor_zone_state(const Project& project, uint16_t zone_id, ZoneDefinition& out_zone,
                            bool& out_has_zone, bare::physics::HeightmapTerrain& terrain,
                            bool& out_has_terrain, bare::ecs::World& world) {
    out_has_zone = false;
    out_has_terrain = false;

    std::string error;
    if (!load_zone_definition(project, zone_id, out_zone, error)) {
        return;
    }
    out_has_zone = true;

    if (load_zone_terrain(project, out_zone, terrain)) {
        out_has_terrain = true;
    }

    (void)load_zone_scene_if_present(project, out_zone, world);
    sync_zone_portals_to_world(world, out_zone);
}

} // namespace bare::editor