#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "m2_checks.hpp"

TEST_CASE("M2 integration entry") {
    CHECK(run_m2_integration_checks() == 0);
}