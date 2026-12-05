#include "weapons/Laser.h"

#include "systems/CollisionSystem.h"

namespace raster {

Laser makeLaser(const Vec2& from, const Vec2& to) {
    Laser laser;
    laser.start = toPoint(from);
    laser.end = toPoint(to);
    laser.pixels = bresenhamLine(laser.start.x, laser.start.y, laser.end.x, laser.end.y);
    return laser;
}

bool Laser::hits(const Vec2& center, float radius) const {
    // Cheap rejection with bounding boxes before testing every pixel.
    const float reach = radius + config::kLaserHalfWidth;
    const Vec2 a = toVec2(start);
    const Vec2 b = toVec2(end);
    const collision::AABB box{{std::fmin(a.x, b.x), std::fmin(a.y, b.y)},
                              {std::fmax(a.x, b.x), std::fmax(a.y, b.y)}};
    if (!collision::circleAABBCollision(center, reach, box)) return false;
    return collision::rasterCircleCollision(pixels, config::kLaserHalfWidth, center, radius);
}

}  // namespace raster
