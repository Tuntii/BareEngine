#pragma once

#include "bare/ecs/world.hpp"
#include "bare/render/device.hpp"

namespace bare::editor {

// Returns whether an entity with a Transform should be drawn as a mesh.
// Transform-only entities (no MeshRenderer) must not draw — mesh handle 0 is valid.
bool resolve_entity_mesh_draw(const bare::ecs::World& world, bare::ecs::EntityId entity,
                              bare::render::MeshHandle& out_mesh_handle);

} // namespace bare::editor