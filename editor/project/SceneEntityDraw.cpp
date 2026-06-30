#include "SceneEntityDraw.hpp"

namespace bare::editor {

bool resolve_entity_mesh_draw(const bare::ecs::World& world, bare::ecs::EntityId entity,
                              bare::render::MeshHandle& out_mesh_handle) {
    out_mesh_handle = bare::render::kInvalidMeshHandle;
    if (!world.is_alive(entity) || world.get_transform(entity) == nullptr) {
        return false;
    }

    const bare::ecs::MeshRenderer* mesh = world.get_mesh_renderer(entity);
    if (mesh == nullptr || mesh->mesh_handle == bare::ecs::kUnloadedMeshHandle) {
        return false;
    }

    out_mesh_handle = mesh->mesh_handle;
    return true;
}

} // namespace bare::editor