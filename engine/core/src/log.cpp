#include "bare/core/log.hpp"

#include <cstdio>

namespace bare::core::log {

void info(const char* message) {
    std::fprintf(stdout, "[INFO] %s\n", message);
}

void error(const char* message) {
    std::fprintf(stderr, "[ERROR] %s\n", message);
}

} // namespace bare::core::log