#include "ZoneAuthoring.hpp"

#include "ZoneWorldSync.hpp"

namespace bare::editor {

std::filesystem::path spawn_table_path(const Project& project, const std::string& rel_path) {
    return project.data().root / rel_path;
}

bool persist_spawn_table(const Project& project, const std::string& rel_path,
                         const SpawnTable& table, std::string& out_error) {
    SpawnTableIO io;
    return io.save(spawn_table_path(project, rel_path), table, out_error);
}

bool link_spawn_table_to_zone(ZoneDefinition& zone, const std::string& rel_path) {
    for (const std::string& existing : zone.spawn_tables) {
        if (existing == rel_path) {
            return true;
        }
    }
    zone.spawn_tables.push_back(rel_path);
    return true;
}

bool persist_zone_with_scene(const Project& project, ZoneDefinition zone,
                             const SpawnTable& spawn_table,
                             const std::vector<ZoneSceneMarker>& markers,
                             std::string& out_error) {
    const std::string spawn_rel =
        "data/spawns/zone" + std::to_string(zone.zone_id) + "_mobs.json";
    if (!link_spawn_table_to_zone(zone, spawn_rel)) {
        out_error = "Failed to link spawn table";
        return false;
    }
    if (!persist_spawn_table(project, spawn_rel, spawn_table, out_error)) {
        return false;
    }

    bare::ecs::World scene_world;
    for (const ZoneSceneMarker& marker : markers) {
        const auto entity = scene_world.create_entity(marker.entity_name);
        bare::ecs::Transform transform{};
        transform.position = marker.position;
        scene_world.add_transform(entity, transform);
    }

    if (zone.scene_path.empty()) {
        zone.scene_path =
            (std::filesystem::path("scenes") /
             ("zone_" + std::to_string(zone.zone_id) + ".scene.json"))
                .generic_string();
    }

    if (!save_zone_scene(project, zone, scene_world)) {
        out_error = "Failed to save zone scene";
        return false;
    }

    ZoneDefinitionIO zone_io;
    return zone_io.save(zone_json_path(project, zone.zone_id), zone, out_error);
}

bare::ecs::EntityId ensure_play_player(bare::ecs::World& world, uint16_t zone_id,
                                       const bare::core::Vec3& position) {
    bare::ecs::EntityId player = world.find_entity_by_name("Player");
    if (player == bare::ecs::kInvalidEntity) {
        player = world.create_entity("Player");
        bare::ecs::Transform transform{};
        transform.position = position;
        world.add_transform(player, transform);
        bare::ecs::ZoneId zone{};
        zone.zone_id = zone_id;
        world.add_zone_id(player, zone);
        return player;
    }

    if (bare::ecs::Transform* transform = world.get_transform(player)) {
        transform->position = position;
    }
    if (bare::ecs::ZoneId* zone = world.get_zone_id(player)) {
        zone->zone_id = zone_id;
    } else {
        bare::ecs::ZoneId zone_component{};
        zone_component.zone_id = zone_id;
        world.add_zone_id(player, zone_component);
    }
    return player;
}

bool load_editor_zone(const Project& project, uint16_t zone_id, bare::ecs::World& world,
                      ZoneDefinition& out_def, bare::physics::HeightmapTerrain& terrain,
                      bool& out_has_terrain) {
    bool has_zone = false;
    load_editor_zone_state(project, zone_id, out_def, has_zone, terrain, out_has_terrain, world);
    return has_zone;
}

} // namespace bare::editor