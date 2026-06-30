#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include <chrono>

#include "bare/ecs/world.hpp"

TEST_CASE("ECS create 3 entities with Transform") {
    bare::ecs::World world;
    bare::ecs::Transform t{};
    t.position = {1, 2, 3};
    auto e1 = world.create_entity();
    auto e2 = world.create_entity();
    auto e3 = world.create_entity();
    world.add_transform(e1, t);
    CHECK(world.entity_count() == 3);
    auto* tr = world.get_transform(e1);
    REQUIRE(tr != nullptr);
    CHECK(tr->position.x == doctest::Approx(1.0f));
}

TEST_CASE("ECS hierarchy create delete reparent") {
    bare::ecs::World world;
    const auto parent = world.create_entity("Parent");
    const auto child = world.create_entity("Child");
    world.add_transform(parent, {});
    world.add_transform(child, {});
    world.set_parent(child, parent);
    CHECK(world.get_parent(child) == parent);
    CHECK(world.get_children(parent).size() == 1);

    world.set_parent(child, bare::ecs::kInvalidParent);
    CHECK(world.get_parent(child) == bare::ecs::kInvalidParent);

    world.destroy_entity(parent);
    CHECK_FALSE(world.is_alive(parent));
    CHECK(world.is_alive(child));
    CHECK(world.get_parent(child) == bare::ecs::kInvalidParent);
}

TEST_CASE("ECS 10K entities tick under 2ms") {
    bare::ecs::World world;
    for (uint32_t i = 0; i < 10000; ++i) {
        auto e = world.create_entity();
        world.add_transform(e, {});
    }
    auto start = std::chrono::high_resolution_clock::now();
    world.tick(0.016f);
    auto end = std::chrono::high_resolution_clock::now();
    auto ms = std::chrono::duration<float, std::milli>(end - start).count();
    CHECK(ms < 2.0f);
}