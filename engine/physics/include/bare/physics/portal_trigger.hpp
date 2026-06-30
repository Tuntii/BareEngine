#pragma once

#include "bare/core/types.hpp"

namespace bare::physics {

bool point_in_sphere(const bare::core::Vec3& point, const bare::core::Vec3& center,
                     float radius);

} // namespace bare::physics