#include "GltfSceneImport.hpp"

#include <cstring>

#include "bare/asset/gltf_importer.hpp"

namespace bare::editor {

bool import_gltf_into_scene(Project& project,
                              bare::ecs::World& world,
                              const std::filesystem::path& source_gltf,
                              bare::render::IRenderDevice* render_device,
                              GltfImportResult& out_result,
                              std::string& out_error) {
    out_result = {};
    if (!project.is_open()) {
        out_error = "No project open";
        return false;
    }

    const std::filesystem::path dest_path =
        project.assets_path() / source_gltf.filename();
    std::error_code ec;
    std::filesystem::create_directories(project.assets_path(), ec);
    std::filesystem::copy_file(source_gltf, dest_path,
                               std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) {
        out_error = "Failed to copy glTF into project assets";
        return false;
    }

    bare::asset::GltfImporter importer;
    const bool is_glb = source_gltf.extension() == ".glb";
    if (!is_glb && !importer.copy_external_resources(source_gltf, dest_path, out_error)) {
        return false;
    }

    const auto mesh_data = importer.import_file(dest_path, out_error);
    if (!mesh_data.has_value() || mesh_data->vertices.empty()) {
        if (out_error.empty()) {
            out_error = "glTF import produced no geometry";
        }
        return false;
    }

    bare::render::MeshHandle handle = bare::render::kInvalidMeshHandle;
    if (render_device != nullptr) {
        std::vector<bare::render::MeshUploadVertex> upload_vertices(mesh_data->vertices.size());
        for (size_t i = 0; i < mesh_data->vertices.size(); ++i) {
            std::memcpy(upload_vertices[i].position, mesh_data->vertices[i].position,
                        sizeof(float) * 3);
            std::memcpy(upload_vertices[i].color, mesh_data->vertices[i].color, sizeof(float) * 4);
        }

        bare::render::MeshUploadDesc upload{};
        upload.vertices = upload_vertices.data();
        upload.vertex_count = static_cast<uint32_t>(upload_vertices.size());
        upload.indices = mesh_data->indices.data();
        upload.index_count = static_cast<uint32_t>(mesh_data->indices.size());
        handle = render_device->register_mesh(upload);
        if (handle == bare::render::kInvalidMeshHandle) {
            out_error = "GPU mesh registration failed";
            return false;
        }
    }

    const std::string relative_asset =
        (std::filesystem::path("assets") / source_gltf.filename()).generic_string();

    const auto entity = world.create_entity(source_gltf.stem().string());
    world.add_transform(entity, {});
    bare::ecs::MeshRenderer mesh_renderer{};
    mesh_renderer.mesh_handle = handle;
    mesh_renderer.asset_path = relative_asset;
    world.add_mesh_renderer(entity, mesh_renderer);

    out_result.entity = entity;
    out_result.mesh_handle = handle;
    return true;
}

} // namespace bare::editor