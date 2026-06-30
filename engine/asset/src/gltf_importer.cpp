#include "bare/asset/gltf_importer.hpp"

#include <cstring>
#include <fstream>
#include <sstream>

#include "nlohmann/json.hpp"

namespace bare::asset {
namespace {

std::vector<uint8_t> read_binary_file(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        return {};
    }
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(file),
                                std::istreambuf_iterator<char>());
}

std::vector<uint8_t> decode_base64(const std::string& encoded) {
    static const int8_t table[256] = {
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 62,
        -1, -1, -1, 63, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, -1, -1, -1, -1, -1, -1, -1, 0,
        1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22,
        23, 24, 25, -1, -1, -1, -1, -1, -1, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38,
        39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, -1, -1, -1, -1, -1};

    std::vector<uint8_t> out;
    int val = 0;
    int valb = -8;
    for (uint8_t c : encoded) {
        if (table[c] == -1) {
            break;
        }
        val = (val << 6) + table[c];
        valb += 6;
        if (valb >= 0) {
            out.push_back(static_cast<uint8_t>((val >> valb) & 0xFF));
            valb -= 8;
        }
    }
    return out;
}

const std::vector<uint8_t>& resolve_buffer(const nlohmann::json& gltf,
                                           const std::filesystem::path& base_dir, int buffer_index,
                                           std::string& out_error) {
    static const std::vector<uint8_t> kEmpty;
    if (!gltf.contains("buffers") || buffer_index < 0 ||
        buffer_index >= static_cast<int>(gltf["buffers"].size())) {
        out_error = "Invalid buffer index";
        return kEmpty;
    }

    const auto& buffer = gltf["buffers"][buffer_index];
    if (buffer.contains("uri")) {
        const std::string uri = buffer["uri"].get<std::string>();
        if (uri.rfind("data:", 0) == 0) {
            const auto comma = uri.find(',');
            if (comma == std::string::npos) {
                out_error = "Malformed data URI";
                return kEmpty;
            }
            static thread_local std::vector<uint8_t> decoded;
            decoded = decode_base64(uri.substr(comma + 1));
            return decoded;
        }
        static thread_local std::vector<uint8_t> file_data;
        file_data = read_binary_file(base_dir / uri);
        if (file_data.empty()) {
            out_error = "Failed to read buffer file";
        }
        return file_data;
    }

    out_error = "Buffer missing uri";
    return kEmpty;
}

bool read_vec3_accessor(const nlohmann::json& gltf, const std::filesystem::path& base_dir,
                        int accessor_index, std::vector<float>& out_xyz, std::string& out_error) {
    if (!gltf.contains("accessors") || accessor_index < 0 ||
        accessor_index >= static_cast<int>(gltf["accessors"].size())) {
        out_error = "Invalid accessor index";
        return false;
    }

    const auto& accessor = gltf["accessors"][accessor_index];
    const int buffer_view_index = accessor["bufferView"].get<int>();
    const auto& buffer_view = gltf["bufferViews"][buffer_view_index];
    const int buffer_index = buffer_view["buffer"].get<int>();
    const size_t byte_offset = buffer_view.value("byteOffset", 0);
    const size_t accessor_offset = accessor.value("byteOffset", 0);
    const int count = accessor["count"].get<int>();

    const auto& buffer = resolve_buffer(gltf, base_dir, buffer_index, out_error);
    if (buffer.empty()) {
        return false;
    }

    const size_t start = byte_offset + accessor_offset;
    out_xyz.resize(static_cast<size_t>(count) * 3);
    for (int i = 0; i < count; ++i) {
        const size_t offset = start + static_cast<size_t>(i) * sizeof(float) * 3;
        if (offset + sizeof(float) * 3 > buffer.size()) {
            out_error = "Accessor read out of bounds";
            out_xyz.clear();
            return false;
        }
        std::memcpy(out_xyz.data() + static_cast<size_t>(i) * 3, buffer.data() + offset,
                    sizeof(float) * 3);
    }
    return true;
}

bool read_index_accessor(const nlohmann::json& gltf, const std::filesystem::path& base_dir,
                         int accessor_index, std::vector<uint16_t>& out_indices,
                         std::string& out_error) {
    if (!gltf.contains("accessors") || accessor_index < 0 ||
        accessor_index >= static_cast<int>(gltf["accessors"].size())) {
        out_error = "Invalid accessor index";
        return false;
    }

    const auto& accessor = gltf["accessors"][accessor_index];
    const int buffer_view_index = accessor["bufferView"].get<int>();
    const auto& buffer_view = gltf["bufferViews"][buffer_view_index];
    const int buffer_index = buffer_view["buffer"].get<int>();
    const size_t byte_offset = buffer_view.value("byteOffset", 0);
    const size_t accessor_offset = accessor.value("byteOffset", 0);
    const int count = accessor["count"].get<int>();

    const auto& buffer = resolve_buffer(gltf, base_dir, buffer_index, out_error);
    if (buffer.empty()) {
        return false;
    }

    const size_t start = byte_offset + accessor_offset;
    out_indices.resize(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        const size_t offset = start + static_cast<size_t>(i) * sizeof(uint16_t);
        if (offset + sizeof(uint16_t) > buffer.size()) {
            out_error = "Index accessor read out of bounds";
            out_indices.clear();
            return false;
        }
        std::memcpy(&out_indices[static_cast<size_t>(i)], buffer.data() + offset,
                    sizeof(uint16_t));
    }
    return true;
}

} // namespace

bool GltfImporter::copy_external_resources(const std::filesystem::path& source_gltf,
                                           const std::filesystem::path& dest_gltf,
                                           std::string& out_error) const {
    if (source_gltf.extension() == ".glb") {
        return true;
    }

    std::ifstream file(source_gltf);
    if (!file.is_open()) {
        out_error = "Failed to open source glTF";
        return false;
    }

    nlohmann::json gltf;
    try {
        file >> gltf;
    } catch (const std::exception&) {
        out_error = "Invalid glTF JSON";
        return false;
    }

    if (!gltf.contains("buffers") || !gltf["buffers"].is_array()) {
        return true;
    }

    const std::filesystem::path source_dir = source_gltf.parent_path();
    const std::filesystem::path dest_dir = dest_gltf.parent_path();
    std::error_code ec;
    std::filesystem::create_directories(dest_dir, ec);

    for (const auto& buffer : gltf["buffers"]) {
        if (!buffer.contains("uri")) {
            continue;
        }
        const std::string uri = buffer["uri"].get<std::string>();
        if (uri.rfind("data:", 0) == 0) {
            continue;
        }

        const std::filesystem::path source_file = source_dir / uri;
        const std::filesystem::path dest_file = dest_dir / uri;
        std::filesystem::create_directories(dest_file.parent_path(), ec);
        if (!std::filesystem::exists(source_file)) {
            out_error = "Missing glTF sidecar: " + source_file.string();
            return false;
        }
        std::filesystem::copy_file(source_file, dest_file,
                                   std::filesystem::copy_options::overwrite_existing, ec);
        if (ec) {
            out_error = "Failed to copy sidecar: " + uri;
            return false;
        }
    }

    return true;
}

std::optional<MeshData> GltfImporter::import_file(const std::filesystem::path& gltf_path,
                                                  std::string& out_error) const {
    std::ifstream file(gltf_path);
    if (!file.is_open()) {
        out_error = "Failed to open glTF file";
        return std::nullopt;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    return import_json(buffer.str(), gltf_path.parent_path(), out_error);
}

std::optional<MeshData> GltfImporter::import_json(const std::string& json_text,
                                                const std::filesystem::path& base_dir,
                                                std::string& out_error) const {
    nlohmann::json gltf;
    try {
        gltf = nlohmann::json::parse(json_text);
    } catch (const std::exception&) {
        out_error = "Invalid glTF JSON";
        return std::nullopt;
    }

    if (!gltf.contains("meshes") || gltf["meshes"].empty()) {
        out_error = "glTF has no meshes";
        return std::nullopt;
    }

    const auto& mesh = gltf["meshes"][0];
    if (!mesh.contains("primitives") || mesh["primitives"].empty()) {
        out_error = "glTF mesh has no primitives";
        return std::nullopt;
    }

    const auto& primitive = mesh["primitives"][0];
    if (!primitive.contains("attributes") || !primitive["attributes"].contains("POSITION")) {
        out_error = "glTF primitive missing POSITION";
        return std::nullopt;
    }

    std::vector<float> position_flat;
    if (!read_vec3_accessor(gltf, base_dir, primitive["attributes"]["POSITION"].get<int>(),
                            position_flat, out_error)) {
        return std::nullopt;
    }

    std::vector<uint16_t> indices;
    if (primitive.contains("indices")) {
        if (!read_index_accessor(gltf, base_dir, primitive["indices"].get<int>(), indices,
                                 out_error)) {
            return std::nullopt;
        }
    } else {
        for (uint16_t i = 0; i < position_flat.size() / 3; ++i) {
            indices.push_back(i);
        }
    }

    MeshData data{};
    data.vertices.resize(position_flat.size() / 3);
    for (size_t i = 0; i < data.vertices.size(); ++i) {
        data.vertices[i].position[0] = position_flat[i * 3 + 0];
        data.vertices[i].position[1] = position_flat[i * 3 + 1];
        data.vertices[i].position[2] = position_flat[i * 3 + 2];
        data.vertices[i].color[0] = 0.8f;
        data.vertices[i].color[1] = 0.6f;
        data.vertices[i].color[2] = 0.2f;
        data.vertices[i].color[3] = 1.0f;
    }
    data.indices = std::move(indices);
    return data;
}

} // namespace bare::asset