#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <filesystem>

#include "bare/physics/heightmap.hpp"

TEST_CASE("Heightmap brush mutate and raw round-trip") {
    bare::physics::HeightmapTerrain terrain;
    REQUIRE(terrain.create(8, 8, 2.0f));

    terrain.brush_raise(4, 4, 2, 5.0f);
    CHECK(terrain.get_cell(4, 4) > 0.0f);

    const std::filesystem::path temp_path =
        std::filesystem::temp_directory_path() / "bareengine_heightmap_test.raw";
    REQUIRE(terrain.save_raw(temp_path));

    bare::physics::HeightmapTerrain loaded;
    REQUIRE(loaded.load_raw(temp_path, 8, 8, 2.0f));
    CHECK(terrain.heights_equal(loaded));
}