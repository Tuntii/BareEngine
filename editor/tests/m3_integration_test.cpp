#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "m3_checks.hpp"

TEST_CASE("M3 integration entry") {
    CHECK(run_m3_integration_checks() == 0);
}