#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"
#include "bare/core/types.hpp"
#include "bare/core/simd_math.hpp"

TEST_CASE("Vec3 default is zero") {
    bare::core::Vec3 v{};
    CHECK(v.x == 0.0f);
    CHECK(v.y == 0.0f);
    CHECK(v.z == 0.0f);
}

TEST_CASE("simd mat4 multiply identity") {
    bare::core::Mat4 a{};
    bare::core::Mat4 b{};
    for (int i = 0; i < 4; ++i) a.m[i * 4 + i] = 1.0f;
    for (int i = 0; i < 4; ++i) b.m[i * 4 + i] = 1.0f;
    auto r = bare::core::simd::multiply(a, b);
    CHECK(r.m[0] == doctest::Approx(1.0f));
    CHECK(r.m[5] == doctest::Approx(1.0f));
}