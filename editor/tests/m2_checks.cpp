#include "m2_checks.hpp"

#include <cmath>
#include <filesystem>
#include <iostream>

#include "PlayModeHost.hpp"
#include "Project.hpp"
#include "SpawnTable.hpp"
#include "ZoneDefinition.hpp"
#include "ZonePlayManager.hpp"
#include "ZoneWorldSync.hpp"
#include "bare/physics/heightmap.hpp"

namespace {

bool bounds_equal(const bare::core::AABB& a, const bare::core::AABB& b, float tol = 0.001f) {
    return std::fabs(a.min.x - b.min.x) < tol && std::fabs(a.min.z - b.min.z) < tol &&
           std::fabs(a.max.x - b.max.x) < tol && std::fabs(a.max.z - b.max.z) < tol;
}

} // namespace

int run_m2_integration_checks() {
    int failures = 0;
    auto pass = [&](const char* marker) { std::cout << marker << '\n'; };
    auto fail = [&](const char* marker) {
        std::cout << marker << '\n';
        ++failures;
    };

    const std::filesystem::path temp_root =
        std::filesystem::temp_directory_path() / "bareengine_m2_integration";
    std::error_code ec;
    std::filesystem::remove_all(temp_root, ec);

    bare::editor::Project project;
    if (!project.create_new(temp_root, "M2Project")) {
        fail("[FAIL] criterion1_terrain_roundtrip");
        return 1;
    }

    bare::physics::HeightmapTerrain terrain;
    if (!terrain.create(16, 16, 1.0f)) {
        fail("[FAIL] criterion1_terrain_roundtrip");
        return 1;
    }

    const float before_center = terrain.get_cell(8, 8);
    if (!bare::editor::apply_terrain_brush_at(terrain, 8.0f, 8.0f, 3, 2.5f) ||
        terrain.get_cell(8, 8) <= before_center) {
        fail("[FAIL] criterion1_terrain_roundtrip");
        return 1;
    }

    const std::filesystem::path terrain_path =
        project.assets_path() / "terrain" / "test_heightmap.raw";
    std::filesystem::create_directories(terrain_path.parent_path(), ec);
    if (!terrain.save_raw(terrain_path)) {
        fail("[FAIL] criterion1_terrain_roundtrip");
        return 1;
    }

    bare::physics::HeightmapTerrain reloaded;
    if (!reloaded.load_raw(terrain_path, 16, 16, 1.0f) || !terrain.heights_equal(reloaded)) {
        fail("[FAIL] criterion1_terrain_roundtrip");
    } else {
        pass("[PASS] criterion1_terrain_roundtrip");
    }

    bare::editor::ZoneDefinition zone1{};
    zone1.zone_id = 1;
    zone1.name = "ZoneOne";
    zone1.bounds.min = {-100.0f, 0.0f, -100.0f};
    zone1.bounds.max = {100.0f, 50.0f, 100.0f};
    zone1.terrain_path = "assets/terrain/test_heightmap.raw";
    zone1.spawn_tables = {"data/spawns/zone1_mobs.json"};
    zone1.portals.push_back(
        bare::editor::ZonePortalDef{"to_zone2", {1.0f, 0.0f, 0.0f}, 2, {-10.0f, 0.0f, 0.0f}});

    bare::editor::ZoneDefinition zone2{};
    zone2.zone_id = 2;
    zone2.name = "ZoneTwo";
    zone2.bounds.min = {-200.0f, 0.0f, -200.0f};
    zone2.bounds.max = {200.0f, 80.0f, 200.0f};
    zone2.spawn_tables = {"data/spawns/zone2_mobs.json"};

    const std::filesystem::path zones_dir =
        project.data().root / project.data().data_root / "zones";
    const std::filesystem::path spawns_dir =
        project.data().root / project.data().data_root / "spawns";
    std::filesystem::create_directories(zones_dir, ec);
    std::filesystem::create_directories(spawns_dir, ec);

    bare::editor::ZoneDefinitionIO zone_io;
    std::string zone_error;
    if (!zone_io.save(zones_dir / "zone_1.json", zone1, zone_error) ||
        !zone_io.save(zones_dir / "zone_2.json", zone2, zone_error)) {
        fail("[FAIL] criterion2_zone_bounds");
        return failures > 0 ? 1 : 0;
    }

    bare::editor::ZoneDefinition loaded_zone{};
    if (!zone_io.load(zones_dir / "zone_1.json", loaded_zone, zone_error) ||
        loaded_zone.zone_id != 1 || !bounds_equal(loaded_zone.bounds, zone1.bounds) ||
        loaded_zone.portals.empty()) {
        fail("[FAIL] criterion2_zone_bounds");
    } else {
        pass("[PASS] criterion2_zone_bounds");
    }

    bare::editor::SpawnTable zone1_spawns{};
    zone1_spawns.name = "Zone1Mobs";
    zone1_spawns.spawns.push_back({101, 2, {5.0f, 0.0f, 5.0f}, 0.2f});

    bare::editor::SpawnTable zone2_spawns{};
    zone2_spawns.name = "Zone2Mobs";
    zone2_spawns.spawns.push_back({202, 1, {1.0f, 0.0f, 1.0f}, 20.0f});

    bare::editor::SpawnTableIO spawn_io;
    std::string spawn_error;
    spawn_io.save(spawns_dir / "zone1_mobs.json", zone1_spawns, spawn_error);
    spawn_io.save(spawns_dir / "zone2_mobs.json", zone2_spawns, spawn_error);

    bare::ecs::World portal_world;
    const auto player = portal_world.create_entity("Player");
    bare::ecs::Transform player_transform{};
    player_transform.position = {0.0f, 0.0f, 0.0f};
    portal_world.add_transform(player, player_transform);
    bare::ecs::ZoneId player_zone{};
    player_zone.zone_id = 1;
    portal_world.add_zone_id(player, player_zone);

    bare::editor::PlayModeHost play_host;
    play_host.set_project(&project);
    if (!play_host.start(portal_world)) {
        fail("[FAIL] criterion3_portal_zone_switch");
    } else {
        if (portal_world.find_entity_by_name("Portal_to_zone2") == bare::ecs::kInvalidEntity) {
            fail("[FAIL] criterion3_portal_zone_switch");
        } else if (bare::ecs::Transform* moved = portal_world.get_transform(player)) {
            moved->position = {1.5f, 0.0f, 0.0f};
            play_host.update(portal_world, 0.1f);

            const uint16_t active_zone = play_host.zone_manager().active_zone();
            const bare::ecs::Transform* after = portal_world.get_transform(player);
            if (active_zone != 2 || after == nullptr ||
                std::fabs(after->position.x + 10.0f) > 0.01f) {
                fail("[FAIL] criterion3_portal_zone_switch");
            } else {
                pass("[PASS] criterion3_portal_zone_switch");
            }
        } else {
            fail("[FAIL] criterion3_portal_zone_switch");
        }
    }
    play_host.stop(portal_world);

    bare::ecs::World spawn_world;
    bare::editor::ZonePlayManager spawn_manager;
    if (!spawn_manager.start(project, spawn_world, 1) ||
        spawn_manager.spawned_mob_count() != 2) {
        fail("[FAIL] criterion4_spawn_table_play");
    } else {
        const bare::ecs::EntityId first_mob = spawn_world.find_entity_by_name("Mob_101");
        spawn_manager.notify_mob_killed(spawn_world, first_mob);
        if (spawn_manager.spawned_mob_count() != 1) {
            fail("[FAIL] criterion4_spawn_table_play");
        } else {
            spawn_manager.update(project, spawn_world, 0.25f);
            if (spawn_manager.spawned_mob_count() != 2 ||
                spawn_manager.pending_respawn_count() != 0) {
                fail("[FAIL] criterion4_spawn_table_play");
            } else {
                pass("[PASS] criterion4_spawn_table_play");
            }
        }
    }

    return failures > 0 ? 1 : 0;
}