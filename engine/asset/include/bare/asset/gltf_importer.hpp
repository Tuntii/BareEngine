#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include "bare/asset/mesh_data.hpp"

namespace bare::asset {

class GltfImporter {
public:
    bool copy_external_resources(const std::filesystem::path& source_gltf,
                                 const std::filesystem::path& dest_gltf,
                                 std::string& out_error) const;
    std::optional<MeshData> import_file(const std::filesystem::path& gltf_path,
                                      std::string& out_error) const;
    std::optional<MeshData> import_json(const std::string& json_text,
                                      const std::filesystem::path& base_dir,
                                      std::string& out_error) const;
};

} // namespace bare::asset