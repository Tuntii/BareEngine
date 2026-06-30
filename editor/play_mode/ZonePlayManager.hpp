#pragma once

#include <cstdint>
#include <filesystem>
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

    uint16_t active_zone() const { return active_zone_; }
    const ZoneDefinition* active_zone_def() const;
    uint32_t spawned_mob_count() const { return spawned_mob_count_; }

private:
    bool load_zone(const Project& project, uint16_t zone_id);
    void despawn_mobs(bare::ecs::World& world);
    void spawn_zone_mobs(const Project& project, bare::ecs::World& world);
    bool try_portal_transition(const Project& project, bare::ecs::World& world);
    bare::ecs::EntityId find_player(const bare::ecs::World& world) const;

    uint16_t active_zone_ = 0;
    ZoneDefinition active_def_{};
    std::vector<bare::ecs::EntityId> spawned_mobs_;
    uint32_t spawned_mob_count_ = 0;
    float portal_cooldown_ = 0.0f;
};

} // namespace bare::editor