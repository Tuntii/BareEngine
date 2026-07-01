#include "AssetCatalog.hpp"

#include <algorithm>
#include <cstring>

#include "bare/asset/gltf_importer.hpp"

namespace bare::editor {
namespace {

std::string lowercase_extension(const std::filesystem::path& path) {
    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext;
}

bool import_gltf_asset_at_path(Project& project, bare::ecs::World& world,
                               const std::filesystem::path& asset_path,
                               bare::render::IRenderDevice* render_device,
                               GltfImportResult& out_result, std::string& out_error) {
    out_result = {};
    if (!project.is_open()) {
        out_error = "No project open";
        return false;
    }

    bare::asset::GltfImporter importer;
    const auto mesh_data = importer.import_file(asset_path, out_error);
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

    const std::filesystem::path assets_root = project.assets_path();
    std::error_code ec;
    const std::filesystem::path relative =
        std::filesystem::relative(asset_path, assets_root, ec);
    const std::string relative_asset =
        (std::filesystem::path("assets") / relative).generic_string();

    const auto entity = world.create_entity(asset_path.stem().string());
    world.add_transform(entity, {});
    bare::ecs::MeshRenderer mesh_renderer{};
    mesh_renderer.mesh_handle = handle;
    mesh_renderer.asset_path = relative_asset;
    world.add_mesh_renderer(entity, mesh_renderer);

    out_result.entity = entity;
    out_result.mesh_handle = handle;
    return true;
}

} // namespace

AssetKind classify_asset_extension(const std::string& extension) {
    if (extension == ".gltf") {
        return AssetKind::Gltf;
    }
    if (extension == ".glb") {
        return AssetKind::GltfBinary;
    }
    if (extension == ".png" || extension == ".jpg" || extension == ".jpeg" ||
        extension == ".bmp" || extension == ".tga") {
        return AssetKind::Image;
    }
    if (extension == ".json") {
        return AssetKind::Json;
    }
    if (!extension.empty()) {
        return AssetKind::Other;
    }
    return AssetKind::Unknown;
}

bool enumerate_project_assets(const Project& project, std::vector<AssetEntry>& out_entries) {
    out_entries.clear();
    if (!project.is_open()) {
        return false;
    }

    const std::filesystem::path assets_root = project.assets_path();
    std::error_code ec;
    if (!std::filesystem::exists(assets_root, ec)) {
        return true;
    }

    for (const auto& dir_entry :
         std::filesystem::recursive_directory_iterator(assets_root, ec)) {
        if (ec || !dir_entry.is_regular_file()) {
            continue;
        }

        AssetEntry entry{};
        entry.absolute_path = dir_entry.path();
        entry.relative_path =
            std::filesystem::relative(entry.absolute_path, assets_root, ec);
        if (ec) {
            continue;
        }
        entry.extension = lowercase_extension(entry.absolute_path);
        entry.kind = classify_asset_extension(entry.extension);
        out_entries.push_back(std::move(entry));
    }

    std::sort(out_entries.begin(), out_entries.end(),
              [](const AssetEntry& a, const AssetEntry& b) {
                  return a.relative_path.generic_string() < b.relative_path.generic_string();
              });
    return true;
}

bool query_asset_thumbnail(const Project& project, const AssetEntry& entry,
                           AssetThumbnailInfo& out_info, std::string& out_error) {
    out_info = {};
    if (!project.is_open()) {
        out_error = "No project open";
        return false;
    }

    out_info.label = entry.relative_path.stem().string();
    if (entry.kind == AssetKind::Gltf || entry.kind == AssetKind::GltfBinary) {
        bare::asset::GltfImporter importer;
        const auto mesh_data = importer.import_file(entry.absolute_path, out_error);
        if (!mesh_data.has_value()) {
            return false;
        }
        out_info.supported = true;
        out_info.vertex_count = static_cast<uint32_t>(mesh_data->vertices.size());
        out_info.index_count = static_cast<uint32_t>(mesh_data->indices.size());
        out_info.label = entry.relative_path.filename().string();
        return true;
    }

    if (entry.kind == AssetKind::Image) {
        out_info.supported = true;
        out_info.label = entry.relative_path.filename().string();
        return true;
    }

    out_info.supported = false;
    out_info.label = entry.relative_path.filename().string();
    return true;
}

bool place_asset_in_scene(Project& project, bare::ecs::World& world, const AssetEntry& entry,
                          bare::render::IRenderDevice* render_device, GltfImportResult& out_result,
                          std::string& out_error) {
    if (!project.is_open()) {
        out_error = "No project open";
        return false;
    }

    if (entry.kind == AssetKind::Gltf || entry.kind == AssetKind::GltfBinary) {
        return import_gltf_asset_at_path(project, world, entry.absolute_path, render_device,
                                         out_result, out_error);
    }

    out_error = "Asset type is not placeable in scene";
    return false;
}

} // namespace bare::editor