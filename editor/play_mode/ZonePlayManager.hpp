#pragma once

#include <cstdint>
#include <vector>

#include "Project.hpp"
#include "SpawnTable.hpp"
#include "ZoneDefinition.hpp"
#include "bare/ecs/world.hpp"

namespace bare::editor {

class ZonePlayManager {
public:
    void reset();
    bool start(const Project& project, bare::ecs::World& world, uint16_t start_zone);
    void update(const Project& project, bare::ecs::World& world, float dt);

    void notify_mob_killed(bare::ecs::World& world, bare::ecs::EntityId mob);

    uint16_t active_zone() const { return active_zone_; }
    const ZoneDefinition* active_zone_def() const;
    uint32_t spawned_mob_count() const { return spawned_mob_count_; }
    uint32_t pending_respawn_count() const {
        return static_cast<uint32_t>(pending_respawns_.size());
    }
    bool zone_scene_loaded() const { return zone_scene_loaded_; }

private:
    struct TrackedMob {
        bare::ecs::EntityId id = bare::ecs::kInvalidEntity;
        SpawnEntry entry{};
    };

    struct PendingRespawn {
        SpawnEntry entry{};
        float timer = 0.0f;
    };

    bool load_zone(const Project& project, uint16_t zone_id);
    bool activate_zone(const Project& project, bare::ecs::World& world, uint16_t zone_id,
                       bare::ecs::EntityId preserve_player,
                       const bare::core::Vec3* player_position_override);
    void despawn_mobs(bare::ecs::World& world);
    bare::ecs::EntityId spawn_mob_from_entry(bare::ecs::World& world, const SpawnEntry& entry,
                                             uint32_t index_offset);
    void spawn_zone_mobs(const Project& project, bare::ecs::World& world);
    void update_respawns(bare::ecs::World& world, float dt);
    void prune_dead_mobs(bare::ecs::World& world);
    bool try_portal_transition(const Project& project, bare::ecs::World& world);
    bare::ecs::EntityId find_player(const bare::ecs::World& world) const;

    uint16_t active_zone_ = 0;
    ZoneDefinition active_def_{};
    std::vector<TrackedMob> tracked_mobs_;
    std::vector<PendingRespawn> pending_respawns_;
    uint32_t spawned_mob_count_ = 0;
    float portal_cooldown_ = 0.0f;
    bool zone_scene_loaded_ = false;
};

} // namespace bare::editor