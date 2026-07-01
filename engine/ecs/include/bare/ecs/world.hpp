#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "bare/core/types.hpp"

namespace bare::ecs {

using EntityId = uint32_t;
static constexpr EntityId kInvalidEntity = UINT32_MAX;
static constexpr EntityId kInvalidParent = UINT32_MAX;

struct Transform {
    bare::core::Vec3 position;
    bare::core::Vec3 rotation_euler{};
    bare::core::Vec3 scale{1, 1, 1};
};

static constexpr uint32_t kUnloadedMeshHandle = UINT32_MAX;

struct MeshRenderer {
    uint32_t mesh_handle = kUnloadedMeshHandle;
    std::string asset_path;
};

struct ScriptComponent {
    std::string type_name;
};

struct ZoneId {
    uint16_t zone_id = 0;
};

struct SpawnPoint {
    uint32_t mob_id = 0;
    float respawn_seconds = 30.0f;
};

struct Portal {
    uint16_t target_zone = 0;
    bare::core::Vec3 target_position{};
    float trigger_radius = 2.0f;
};

struct DialogBinding {
    std::string dialog_id;
};

struct LootBinding {
    std::string loot_table;
};

class World {
public:
    EntityId create_entity(const std::string& name = "Entity");
    void destroy_entity(EntityId id);
    bool is_alive(EntityId id) const;

    void set_name(EntityId id, const std::string& name);
    const std::string& get_name(EntityId id) const;

    void set_parent(EntityId child, EntityId parent);
    EntityId get_parent(EntityId id) const;
    const std::vector<EntityId>& get_children(EntityId id) const;
    std::vector<EntityId> get_root_entities() const;

    void add_transform(EntityId id, const Transform& t);
    Transform* get_transform(EntityId id);
    const Transform* get_transform(EntityId id) const;

    void add_mesh_renderer(EntityId id, const MeshRenderer& mesh);
    MeshRenderer* get_mesh_renderer(EntityId id);
    const MeshRenderer* get_mesh_renderer(EntityId id) const;

    void add_script(EntityId id, const ScriptComponent& script);
    ScriptComponent* get_script(EntityId id);
    const ScriptComponent* get_script(EntityId id) const;

    void add_zone_id(EntityId id, const ZoneId& zone);
    ZoneId* get_zone_id(EntityId id);
    const ZoneId* get_zone_id(EntityId id) const;

    void add_spawn_point(EntityId id, const SpawnPoint& spawn);
    SpawnPoint* get_spawn_point(EntityId id);
    const SpawnPoint* get_spawn_point(EntityId id) const;

    void add_portal(EntityId id, const Portal& portal);
    Portal* get_portal(EntityId id);
    const Portal* get_portal(EntityId id) const;

    void add_dialog_binding(EntityId id, const DialogBinding& binding);
    DialogBinding* get_dialog_binding(EntityId id);
    const DialogBinding* get_dialog_binding(EntityId id) const;

    void add_loot_binding(EntityId id, const LootBinding& binding);
    LootBinding* get_loot_binding(EntityId id);
    const LootBinding* get_loot_binding(EntityId id) const;

    EntityId find_entity_by_name(const std::string& name) const;

    uint32_t entity_count() const;
    uint32_t slot_count() const;
    void clear();
    void tick(float dt);

private:
    struct EntitySlot {
        bool alive = false;
        std::string name;
        EntityId parent = kInvalidParent;
        std::vector<EntityId> children;
        Transform transform{};
        bool has_transform = false;
        MeshRenderer mesh_renderer{};
        bool has_mesh = false;
        ScriptComponent script{};
        bool has_script = false;
        ZoneId zone_id{};
        bool has_zone = false;
        SpawnPoint spawn_point{};
        bool has_spawn = false;
        Portal portal{};
        bool has_portal = false;
        DialogBinding dialog_binding{};
        bool has_dialog = false;
        LootBinding loot_binding{};
        bool has_loot = false;
    };

    void remove_from_parent(EntityId child);

    std::vector<EntitySlot> slots_;
};

} // namespace bare::ecs