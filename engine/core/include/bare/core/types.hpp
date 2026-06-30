#pragma once

#include <cstdint>

namespace bare::core {

struct Vec3 { float x = 0, y = 0, z = 0; };

struct alignas(16) Mat4 { float m[16]{}; };

struct AABB { Vec3 min{}, max{}; };

} // namespace bare::core