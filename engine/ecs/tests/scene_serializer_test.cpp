#include "doctest/doctest.h"

#include "bare/ecs/scene_serializer.hpp"

TEST_CASE("Scene JSON round-trip preserves entity count and transforms") {
    bare::ecs::World world;

    bare::ecs::Transform first{};
    first.position = {1.0f, 2.0f, 3.0f};
    first.scale = {2.0f, 2.0f, 2.0f};
    const auto e1 = world.create_entity();
    world.add_transform(e1, first);

    bare::ecs::Transform second{};
    second.position = {4.0f, 5.0f, 6.0f};
    second.scale = {0.5f, 1.0f, 1.5f};
    const auto e2 = world.create_entity();
    world.add_transform(e2, second);

    bare::ecs::SceneSerializer ser;
    const auto json = ser.to_json(world);

    bare::ecs::World loaded;
    ser.from_json(json, loaded);

    CHECK(loaded.entity_count() == 2);

    const auto* loaded_first = loaded.get_transform(0);
    REQUIRE(loaded_first != nullptr);
    CHECK(loaded_first->position.x == doctest::Approx(1.0f));
    CHECK(loaded_first->position.y == doctest::Approx(2.0f));
    CHECK(loaded_first->position.z == doctest::Approx(3.0f));
    CHECK(loaded_first->scale.x == doctest::Approx(2.0f));
    CHECK(loaded_first->scale.y == doctest::Approx(2.0f));
    CHECK(loaded_first->scale.z == doctest::Approx(2.0f));

    const auto* loaded_second = loaded.get_transform(1);
    REQUIRE(loaded_second != nullptr);
    CHECK(loaded_second->position.x == doctest::Approx(4.0f));
    CHECK(loaded_second->position.y == doctest::Approx(5.0f));
    CHECK(loaded_second->position.z == doctest::Approx(6.0f));
    CHECK(loaded_second->scale.x == doctest::Approx(0.5f));
    CHECK(loaded_second->scale.y == doctest::Approx(1.0f));
    CHECK(loaded_second->scale.z == doctest::Approx(1.5f));
}