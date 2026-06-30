#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace bare::asset {

struct MeshVertex {
    float position[3];
    float color[4];
};

struct MeshData {
    std::vector<MeshVertex> vertices;
    std::vector<uint16_t> indices;
    std::string source_path;
};

} // namespace bare::asset