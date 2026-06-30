#include "ZonePlayManager.hpp"

#include "bare/physics/portal_trigger.hpp"

namespace bare::editor {

void ZonePlayManager::reset() {
    active_zone_ = 0;
    active_def_ = {};
    spawned_mobs_.clear();
    spawned_mob_count_ = 0;
    portal_cooldown_ = 0.0f;
}

bool ZonePlayManager::load_zone(const Project& project, uint16_t zone_id) {
    const std::filesystem::path zone_path =
        project.data().root / project.data().data_root / "zones" /
        ("zone_" + std::to_string(zone_id) + ".json");

    ZoneDefinitionIO io;
    std::string error;
    ZoneDefinition def{};
    if (!io.load(zone_path, def, error)) {
        return false;
    }

    active_zone_ = zone_id;
    active_def_ = def;
    return true;
}

bare::ecs::EntityId ZonePlayManager::find_player(const bare::ecs::World& world) const {
    const bare::ecs::EntityId by_name = world.find_entity_by_name("Player");
    if (by_name != bare::ecs::kInvalidEntity) {
        return by_name;
    }

    for (bare::ecs::EntityId i = 0; i < world.slot_count(); ++i) {
        if (!world.is_alive(i)) {
            continue;
        }
        if (world.get_script(i) != nullptr) {
            return i;
        }
    }
    return bare::ecs::kInvalidEntity;
}

void ZonePlayManager::despawn_mobs(bare::ecs::World& world) {
    for (const auto mob : spawned_mobs_) {
        if (world.is_alive(mob)) {
            world.destroy_entity(mob);
        }
    }
    spawned_mobs_.clear();
    spawned_mob_count_ = 0;
}

void ZonePlayManager::spawn_zone_mobs(const Project& project, bare::ecs::World& world) {
    SpawnTableIO spawn_io;
    std::string error;

    for (const std::string& table_rel : active_def_.spawn_tables) {
        const std::filesystem::path table_path = project.data().root / table_rel;
        SpawnTable table{};
        if (!spawn_io.load(table_path, table, error)) {
            continue;
        }

        for (const SpawnEntry& entry : table.spawns) {
            for (uint32_t i = 0; i < entry.count; ++i) {
                const auto mob = world.create_entity("Mob_" + std::to_string(entry.mob_id));
                bare::ecs::Transform transform{};
                transform.position = entry.position;
                transform.position.x += static_cast<float>(i) * 0.5f;
                world.add_transform(mob, transform);
                bare::ecs::SpawnPoint spawn{};
                spawn.mob_id = entry.mob_id;
                spawn.respawn_seconds = entry.respawn_seconds;
                world.add_spawn_point(mob, spawn);
                spawned_mobs_.push_back(mob);
                ++spawned_mob_count_;
            }
        }
    }
}

bool ZonePlayManager::try_portal_transition(const Project& project, bare::ecs::World& world) {
    if (portal_cooldown_ > 0.0f) {
        return false;
    }

    const bare::ecs::EntityId player = find_player(world);
    if (player == bare::ecs::kInvalidEntity) {
        return false;
    }
    const bare::ecs::Transform* player_transform = world.get_transform(player);
    if (player_transform == nullptr) {
        return false;
    }

    for (bare::ecs::EntityId i = 0; i < world.slot_count(); ++i) {
        if (!world.is_alive(i)) {
            continue;
        }
        const bare::ecs::Portal* portal = world.get_portal(i);
        const bare::ecs::Transform* portal_transform = world.get_transform(i);
        if (portal == nullptr || portal_transform == nullptr) {
            continue;
        }

        if (!bare::physics::point_in_sphere(player_transform->position, portal_transform->position,
                                            portal->trigger_radius)) {
            continue;
        }

        const uint16_t target_zone = portal->target_zone;
        despawn_mobs(world);
        if (!load_zone(project, target_zone)) {
            return false;
        }

        if (bare::ecs::Transform* mutable_player = world.get_transform(player)) {
            mutable_player->position = portal->target_position;
        }
        if (bare::ecs::ZoneId* zone = world.get_zone_id(player)) {
            zone->zone_id = target_zone;
        } else {
            bare::ecs::ZoneId zone_component{};
            zone_component.zone_id = target_zone;
            world.add_zone_id(player, zone_component);
        }

        spawn_zone_mobs(project, world);
        portal_cooldown_ = 0.5f;
        return true;
    }

    return false;
}

bool ZonePlayManager::start(const Project& project, bare::ecs::World& world, uint16_t start_zone) {
    reset();
    if (!load_zone(project, start_zone)) {
        return false;
    }
    spawn_zone_mobs(project, world);
    return true;
}

void ZonePlayManager::update(const Project& project, bare::ecs::World& world, float dt) {
    if (active_zone_ == 0) {
        return;
    }

    if (portal_cooldown_ > 0.0f) {
        portal_cooldown_ -= dt;
    }

    (void)try_portal_transition(project, world);
}

const ZoneDefinition* ZonePlayManager::active_zone_def() const {
    if (active_zone_ == 0) {
        return nullptr;
    }
    return &active_def_;
}

} // namespace bare::editor