#pragma once

#include <filesystem>
#include <string>

#include "Project.hpp"
#include "bare/ecs/world.hpp"
#include "bare/render/device.hpp"

namespace bare::editor {

struct GltfImportResult {
    bare::ecs::EntityId entity = bare::ecs::kInvalidEntity;
    bare::render::MeshHandle mesh_handle = bare::render::kInvalidMeshHandle;
};

bool import_gltf_into_scene(Project& project,
                              bare::ecs::World& world,
                              const std::filesystem::path& source_gltf,
                              bare::render::IRenderDevice* render_device,
                              GltfImportResult& out_result,
                              std::string& out_error);

} // namespace bare::editor