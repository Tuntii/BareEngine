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

TEST_CASE("glTF copy_external_resources copies sidecar bin") {
    const std::filesystem::path fixture =
        std::filesystem::path(CMAKE_SOURCE_DIR) / "tests" / "fixtures" / "triangle.gltf";
    const std::filesystem::path temp_root =
        std::filesystem::temp_directory_path() / "bareengine_gltf_copy_test";
    std::error_code ec;
    std::filesystem::remove_all(temp_root, ec);
    std::filesystem::create_directories(temp_root, ec);

    const std::filesystem::path dest_gltf = temp_root / "triangle.gltf";
    std::filesystem::copy_file(fixture, dest_gltf,
                               std::filesystem::copy_options::overwrite_existing, ec);
    REQUIRE_FALSE(ec);

    bare::asset::GltfImporter importer;
    std::string error;
    REQUIRE(importer.copy_external_resources(fixture, dest_gltf, error));

    const std::filesystem::path dest_bin = temp_root / "triangle.bin";
    CHECK(std::filesystem::exists(dest_bin));

    const auto mesh = importer.import_file(dest_gltf, error);
    REQUIRE(mesh.has_value());
    CHECK(mesh->vertices.size() == 3);
}