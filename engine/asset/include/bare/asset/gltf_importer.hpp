#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include "bare/asset/mesh_data.hpp"

namespace bare::asset {

class GltfImporter {
public:
    std::optional<MeshData> import_file(const std::filesystem::path& gltf_path,
                                      std::string& out_error) const;
    std::optional<MeshData> import_json(const std::string& json_text,
                                      const std::filesystem::path& base_dir,
                                      std::string& out_error) const;
};

} // namespace bare::asset