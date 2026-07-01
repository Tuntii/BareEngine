#include "ZonePlayManager.hpp"

#include <algorithm>

#include "ZoneWorldSync.hpp"
#include "bare/physics/portal_trigger.hpp"

namespace bare::editor {

void ZonePlayManager::reset() {
    active_zone_ = 0;
    active_def_ = {};
    tracked_mobs_.clear();
    pending_respawns_.clear();
    spawned_mob_count_ = 0;
    portal_cooldown_ = 0.0f;
    zone_scene_loaded_ = false;
}

bool ZonePlayManager::load_zone(const Project& project, uint16_t zone_id) {
    std::string error;
    ZoneDefinition def{};
    if (!load_zone_definition(project, zone_id, def, error)) {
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
    for (const TrackedMob& mob : tracked_mobs_) {
        if (world.is_alive(mob.id)) {
            world.destroy_entity(mob.id);
        }
    }
    tracked_mobs_.clear();
    pending_respawns_.clear();
    spawned_mob_count_ = 0;
}

bare::ecs::EntityId ZonePlayManager::spawn_mob_from_entry(bare::ecs::World& world,
                                                          const SpawnEntry& entry,
                                                          uint32_t index_offset) {
    const std::string mob_name =
        "Mob_" + std::to_string(entry.mob_id) + "_" + std::to_string(index_offset);
    const auto mob = world.create_entity(mob_name);
    bare::ecs::Transform transform{};
    transform.position = entry.position;
    transform.position.x += static_cast<float>(index_offset) * 0.5f;
    world.add_transform(mob, transform);
    bare::ecs::SpawnPoint spawn{};
    spawn.mob_id = entry.mob_id;
    spawn.respawn_seconds = entry.respawn_seconds;
    world.add_spawn_point(mob, spawn);

    TrackedMob tracked{};
    tracked.id = mob;
    tracked.entry = entry;
    tracked_mobs_.push_back(tracked);
    ++spawned_mob_count_;
    return mob;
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
                spawn_mob_from_entry(world, entry, i);
            }
        }
    }
}

void ZonePlayManager::notify_mob_killed(bare::ecs::World& world, bare::ecs::EntityId mob) {
    for (auto it = tracked_mobs_.begin(); it != tracked_mobs_.end(); ++it) {
        if (it->id != mob) {
            continue;
        }

        PendingRespawn pending{};
        pending.entry = it->entry;
        pending.timer = it->entry.respawn_seconds;
        pending_respawns_.push_back(pending);

        if (world.is_alive(mob)) {
            world.destroy_entity(mob);
        }
        tracked_mobs_.erase(it);
        if (spawned_mob_count_ > 0) {
            --spawned_mob_count_;
        }
        return;
    }
}

void ZonePlayManager::prune_dead_mobs(bare::ecs::World& world) {
    for (auto it = tracked_mobs_.begin(); it != tracked_mobs_.end();) {
        if (world.is_alive(it->id)) {
            ++it;
            continue;
        }

        PendingRespawn pending{};
        pending.entry = it->entry;
        pending.timer = it->entry.respawn_seconds;
        pending_respawns_.push_back(pending);

        it = tracked_mobs_.erase(it);
        if (spawned_mob_count_ > 0) {
            --spawned_mob_count_;
        }
    }
}

void ZonePlayManager::update_respawns(bare::ecs::World& world, float dt) {
    for (auto& pending : pending_respawns_) {
        pending.timer -= dt;
    }

    pending_respawns_.erase(
        std::remove_if(pending_respawns_.begin(), pending_respawns_.end(),
                       [&](PendingRespawn& pending) {
                           if (pending.timer > 0.0f) {
                               return false;
                           }
                           spawn_mob_from_entry(world, pending.entry, 0);
                           return true;
                       }),
        pending_respawns_.end());
}

bool ZonePlayManager::activate_zone(const Project& project, bare::ecs::World& world,
                                    uint16_t zone_id, bare::ecs::EntityId preserve_player,
                                    const bare::core::Vec3* player_position_override) {
    despawn_mobs(world);

    bare::ecs::Transform saved_player{};
    bare::ecs::ZoneId saved_zone{};
    bool has_player = false;
    if (preserve_player != bare::ecs::kInvalidEntity && world.is_alive(preserve_player)) {
        if (const bare::ecs::Transform* transform = world.get_transform(preserve_player)) {
            saved_player = *transform;
            has_player = true;
        }
        if (const bare::ecs::ZoneId* zone = world.get_zone_id(preserve_player)) {
            saved_zone = *zone;
        } else {
            saved_zone.zone_id = zone_id;
        }
    }

    if (!load_zone(project, zone_id)) {
        return false;
    }

    remove_zone_portal_entities(world);
    zone_scene_loaded_ = false;
    if (zone_scene_exists(project, active_def_)) {
        if (!load_zone_scene(project, active_def_, world)) {
            return false;
        }
        zone_scene_loaded_ = true;
    }
    sync_zone_portals_to_world(world, active_def_);

    bare::ecs::EntityId player = world.find_entity_by_name("Player");
    if (player == bare::ecs::kInvalidEntity && has_player) {
        player = world.create_entity("Player");
        world.add_transform(player, saved_player);
        world.add_zone_id(player, saved_zone);
    } else if (player != bare::ecs::kInvalidEntity) {
        if (bare::ecs::ZoneId* zone = world.get_zone_id(player)) {
            zone->zone_id = zone_id;
        } else {
            bare::ecs::ZoneId zone_component{};
            zone_component.zone_id = zone_id;
            world.add_zone_id(player, zone_component);
        }
    }

    if (player_position_override != nullptr) {
        if (bare::ecs::Transform* transform = world.get_transform(player)) {
            transform->position = *player_position_override;
        }
    }

    spawn_zone_mobs(project, world);
    return true;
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
        const bare::core::Vec3 target_position = portal->target_position;
        if (!activate_zone(project, world, target_zone, player, &target_position)) {
            return false;
        }

        portal_cooldown_ = 0.5f;
        return true;
    }

    return false;
}

bool ZonePlayManager::start(const Project& project, bare::ecs::World& world, uint16_t start_zone) {
    reset();
    const bare::ecs::EntityId player = find_player(world);
    return activate_zone(project, world, start_zone, player, nullptr);
}

void ZonePlayManager::update(const Project& project, bare::ecs::World& world, float dt) {
    if (active_zone_ == 0) {
        return;
    }

    if (portal_cooldown_ > 0.0f) {
        portal_cooldown_ -= dt;
    }

    prune_dead_mobs(world);
    update_respawns(world, dt);
    (void)try_portal_transition(project, world);
}

const ZoneDefinition* ZonePlayManager::active_zone_def() const {
    if (active_zone_ == 0) {
        return nullptr;
    }
    return &active_def_;
}

} // namespace bare::editor