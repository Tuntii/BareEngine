#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "m1_checks.hpp"

TEST_CASE("M1 integration entry") {
    CHECK(run_m1_integration_checks() == 0);
}