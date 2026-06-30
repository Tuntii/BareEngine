#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <filesystem>

#include "bare/asset/gltf_importer.hpp"

TEST_CASE("glTF importer loads triangle fixture") {
    const std::filesystem::path fixture =
        std::filesystem::path(CMAKE_SOURCE_DIR) / "tests" / "fixtures" / "triangle.gltf";
    bare::asset::GltfImporter importer;
    std::string error;
    const auto mesh = importer.import_file(fixture, error);
    REQUIRE(mesh.has_value());
    CHECK(mesh->vertices.size() == 3);
    CHECK(mesh->indices.size() == 3);
}