#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"
#include "bare/core/types.hpp"

TEST_CASE("Vec3 default is zero") {
    bare::core::Vec3 v{};
    CHECK(v.x == 0.0f);
    CHECK(v.y == 0.0f);
    CHECK(v.z == 0.0f);
}