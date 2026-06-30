#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

namespace bare::physics {

class HeightmapTerrain {
public:
    bool create(uint32_t width, uint32_t height, float cell_size = 1.0f);
    bool load_raw(const std::filesystem::path& path, uint32_t width, uint32_t height,
                  float cell_size = 1.0f);
    bool save_raw(const std::filesystem::path& path) const;

    void brush_raise(uint32_t center_x, uint32_t center_z, uint32_t radius, float strength);

    float sample_height(float world_x, float world_z) const;
    float get_cell(uint32_t x, uint32_t z) const;
    void set_cell(uint32_t x, uint32_t z, float height);

    uint32_t width() const { return width_; }
    uint32_t height() const { return height_; }
    float cell_size() const { return cell_size_; }
    const std::vector<float>& heights() const { return heights_; }

    bool heights_equal(const HeightmapTerrain& other, float tolerance = 0.001f) const;

private:
    uint32_t width_ = 0;
    uint32_t height_ = 0;
    float cell_size_ = 1.0f;
    std::vector<float> heights_;
};

} // namespace bare::physics