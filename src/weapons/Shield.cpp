#include "weapons/Shield.h"

#include <algorithm>
#include <cmath>

#include "graphics/RasterAlgorithms.h"
#include "systems/CollisionSystem.h"

namespace raster {

int clampShieldRadius(float dragDistance) {
    const int r = static_cast<int>(std::lround(dragDistance));
    return std::clamp(r, config::kShieldMinRadius, config::kShieldMaxRadius);
}

float shieldCost(int radius) {
    // Linear from 25 energy (smallest) to 45 energy (largest).
    const float t = clampf(static_cast<float>(radius - config::kShieldMinRadius) /
                               static_cast<float>(config::kShieldMaxRadius - config::kShieldMinRadius),
                           0.0f, 1.0f);
    return std::round(lerpf(config::kShieldMinCost, config::kShieldMaxCost, t));
}

Shield makeShield(const Vec2& center, int radius) {
    Shield s;
    s.center = toPoint(center);
    s.radius = std::clamp(radius, config::kShieldMinRadius, config::kShieldMaxRadius);
    s.pixels = midpointCircle(s.center.x, s.center.y, s.radius);
    return s;
}

bool Shield::blocks(const Vec2& p0, const Vec2& p1, float objectRadius) const {
    constexpr float kHalfThickness = 2.0f;  // visual thickness of the ring
    return collision::segmentRingCollision(p0, p1, objectRadius + kHalfThickness, toVec2(center),
                                           static_cast<float>(radius));
}

}  // namespace raster
