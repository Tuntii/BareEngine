#include "bare/physics/portal_trigger.hpp"

#include <cmath>

namespace bare::physics {

bool point_in_sphere(const bare::core::Vec3& point, const bare::core::Vec3& center,
                     float radius) {
    const float dx = point.x - center.x;
    const float dy = point.y - center.y;
    const float dz = point.z - center.z;
    return (dx * dx + dy * dy + dz * dz) <= (radius * radius);
}

} // namespace bare::physics