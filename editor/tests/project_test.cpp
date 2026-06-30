#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <filesystem>

#include "Project.hpp"
#include "bare/ecs/scene_serializer.hpp"

TEST_CASE("Project create save reopen round-trips hierarchy and transforms") {
    const std::filesystem::path temp_root =
        std::filesystem::temp_directory_path() / "bareengine_m1_project_test";
    std::error_code ec;
    std::filesystem::remove_all(temp_root, ec);

    bare::editor::Project project;
    REQUIRE(project.create_new(temp_root, "TestProject"));

    bare::ecs::World world;
    const auto parent = world.create_entity("Parent");
    const auto child = world.create_entity("Child");
    bare::ecs::Transform parent_transform{};
    parent_transform.position = {1.0f, 2.0f, 3.0f};
    parent_transform.scale = {2.0f, 2.0f, 2.0f};
    world.add_transform(parent, parent_transform);
    bare::ecs::Transform child_transform{};
    child_transform.position = {4.0f, 5.0f, 6.0f};
    world.add_transform(child, child_transform);
    world.set_parent(child, parent);

    REQUIRE(project.save_scene(world));
    REQUIRE(project.save());

    bare::editor::Project reopened;
    REQUIRE(reopened.open(temp_root / "TestProject.bareproj"));

    bare::ecs::World loaded;
    REQUIRE(reopened.load_scene(loaded));

    CHECK(loaded.entity_count() == 2);
    CHECK(loaded.get_name(0) == "Parent");
    CHECK(loaded.get_name(1) == "Child");
    CHECK(loaded.get_parent(1) == 0);

    const bare::ecs::Transform* parent_loaded = loaded.get_transform(0);
    const bare::ecs::Transform* child_loaded = loaded.get_transform(1);
    REQUIRE(parent_loaded != nullptr);
    REQUIRE(child_loaded != nullptr);
    CHECK(parent_loaded->position.x == doctest::Approx(1.0f));
    CHECK(child_loaded->position.x == doctest::Approx(4.0f));
}