#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"

#include "m4_checks.hpp"

TEST_CASE("M4 integration entry") {
    CHECK(run_m4_integration_checks() == 0);
}