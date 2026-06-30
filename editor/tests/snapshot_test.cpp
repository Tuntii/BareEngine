#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "Snapshot.hpp"
#include "bare/ecs/world.hpp"

TEST_CASE("Play snapshot restores transform after stop") {
    bare::ecs::World edit_world;
    auto e = edit_world.create_entity();
    bare::ecs::Transform t{};
    t.position = {0, 0, 0};
    edit_world.add_transform(e, t);
    bare::editor::Snapshot snap;
    snap.capture(edit_world);
    auto* tr = edit_world.get_transform(e);
    tr->position.x = 99.0f;
    snap.restore(edit_world);
    CHECK(edit_world.get_transform(e)->position.x == doctest::Approx(0.0f));
}