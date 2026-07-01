#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "GltfSceneImport.hpp"
#include "Project.hpp"
#include "bare/ecs/world.hpp"
#include "bare/render/device.hpp"

namespace bare::editor {

enum class AssetKind { Unknown, Gltf, GltfBinary, Image, Json, Other };

struct AssetEntry {
    std::filesystem::path relative_path;
    std::filesystem::path absolute_path;
    AssetKind kind = AssetKind::Unknown;
    std::string extension;
};

struct AssetThumbnailInfo {
    bool supported = false;
    std::string label;
    uint32_t vertex_count = 0;
    uint32_t index_count = 0;
};

bool enumerate_project_assets(const Project& project, std::vector<AssetEntry>& out_entries);

bool query_asset_thumbnail(const Project& project, const AssetEntry& entry,
                           AssetThumbnailInfo& out_info, std::string& out_error);

bool place_asset_in_scene(Project& project, bare::ecs::World& world, const AssetEntry& entry,
                          bare::render::IRenderDevice* render_device, GltfImportResult& out_result,
                          std::string& out_error);

AssetKind classify_asset_extension(const std::string& extension);

} // namespace bare::editor