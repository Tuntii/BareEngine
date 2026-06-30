#include "doctest/doctest.h"

#include "bare/physics/portal_trigger.hpp"

TEST_CASE("Portal trigger sphere test") {
    bare::core::Vec3 center{10.0f, 0.0f, 0.0f};
    bare::core::Vec3 inside{10.5f, 0.0f, 0.0f};
    bare::core::Vec3 outside{20.0f, 0.0f, 0.0f};
    CHECK(bare::physics::point_in_sphere(inside, center, 2.0f));
    CHECK_FALSE(bare::physics::point_in_sphere(outside, center, 2.0f));
}