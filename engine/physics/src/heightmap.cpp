#include "bare/physics/heightmap.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>

namespace bare::physics {

bool HeightmapTerrain::create(uint32_t width, uint32_t height, float cell_size) {
    if (width == 0 || height == 0) {
        return false;
    }
    width_ = width;
    height_ = height;
    cell_size_ = cell_size;
    heights_.assign(static_cast<size_t>(width) * height, 0.0f);
    return true;
}

bool HeightmapTerrain::load_raw(const std::filesystem::path& path, uint32_t width,
                                uint32_t height, float cell_size) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        return false;
    }

    const size_t expected_bytes = static_cast<size_t>(width) * height * sizeof(float);
    std::vector<float> data(width * height);
    file.read(reinterpret_cast<char*>(data.data()),
              static_cast<std::streamsize>(expected_bytes));
    if (static_cast<size_t>(file.gcount()) != expected_bytes) {
        return false;
    }

    width_ = width;
    height_ = height;
    cell_size_ = cell_size;
    heights_ = std::move(data);
    return true;
}

bool HeightmapTerrain::save_raw(const std::filesystem::path& path) const {
    if (heights_.empty()) {
        return false;
    }

    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);

    std::ofstream file(path, std::ios::binary);
    if (!file.is_open()) {
        return false;
    }
    file.write(reinterpret_cast<const char*>(heights_.data()),
               static_cast<std::streamsize>(heights_.size() * sizeof(float)));
    return file.good();
}

void HeightmapTerrain::brush_raise(uint32_t center_x, uint32_t center_z, uint32_t radius,
                                   float strength) {
    if (heights_.empty()) {
        return;
    }

    const int32_t r = static_cast<int32_t>(radius);
    for (int32_t dz = -r; dz <= r; ++dz) {
        for (int32_t dx = -r; dx <= r; ++dx) {
            const int32_t x = static_cast<int32_t>(center_x) + dx;
            const int32_t z = static_cast<int32_t>(center_z) + dz;
            if (x < 0 || z < 0 || x >= static_cast<int32_t>(width_) ||
                z >= static_cast<int32_t>(height_)) {
                continue;
            }
            const float dist = std::sqrt(static_cast<float>(dx * dx + dz * dz));
            if (dist > static_cast<float>(radius)) {
                continue;
            }
            const float falloff = 1.0f - (dist / static_cast<float>(radius + 1));
            heights_[static_cast<size_t>(z) * width_ + static_cast<size_t>(x)] +=
                strength * falloff;
        }
    }
}

float HeightmapTerrain::get_cell(uint32_t x, uint32_t z) const {
    if (x >= width_ || z >= height_ || heights_.empty()) {
        return 0.0f;
    }
    return heights_[static_cast<size_t>(z) * width_ + x];
}

void HeightmapTerrain::set_cell(uint32_t x, uint32_t z, float height) {
    if (x >= width_ || z >= height_ || heights_.empty()) {
        return;
    }
    heights_[static_cast<size_t>(z) * width_ + x] = height;
}

float HeightmapTerrain::sample_height(float world_x, float world_z) const {
    if (heights_.empty()) {
        return 0.0f;
    }

    const float fx = world_x / cell_size_;
    const float fz = world_z / cell_size_;
    const int32_t x0 = static_cast<int32_t>(std::floor(fx));
    const int32_t z0 = static_cast<int32_t>(std::floor(fz));
    const int32_t x1 = x0 + 1;
    const int32_t z1 = z0 + 1;

    auto sample = [&](int32_t x, int32_t z) {
        if (x < 0 || z < 0 || x >= static_cast<int32_t>(width_) ||
            z >= static_cast<int32_t>(height_)) {
            return 0.0f;
        }
        return get_cell(static_cast<uint32_t>(x), static_cast<uint32_t>(z));
    };

    const float h00 = sample(x0, z0);
    const float h10 = sample(x1, z0);
    const float h01 = sample(x0, z1);
    const float h11 = sample(x1, z1);
    const float tx = fx - static_cast<float>(x0);
    const float tz = fz - static_cast<float>(z0);
    const float h0 = h00 + (h10 - h00) * tx;
    const float h1 = h01 + (h11 - h01) * tx;
    return h0 + (h1 - h0) * tz;
}

bool HeightmapTerrain::heights_equal(const HeightmapTerrain& other, float tolerance) const {
    if (width_ != other.width_ || height_ != other.height_ ||
        std::fabs(cell_size_ - other.cell_size_) > tolerance ||
        heights_.size() != other.heights_.size()) {
        return false;
    }
    for (size_t i = 0; i < heights_.size(); ++i) {
        if (std::fabs(heights_[i] - other.heights_[i]) > tolerance) {
            return false;
        }
    }
    return true;
}

} // namespace bare::physics