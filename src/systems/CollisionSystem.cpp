#include "systems/CollisionSystem.h"

#include <algorithm>

namespace raster {
namespace collision {

bool circleCircleCollision(const Vec2& c1, float r1, const Vec2& c2, float r2) {
    // Squared comparison avoids a square root: |c2-c1|^2 <= (r1+r2)^2
    const float sum = r1 + r2;
    return lengthSquared(c2 - c1) <= sum * sum;
}

bool aabbCollision(const AABB& a, const AABB& b) {
    return a.min.x <= b.max.x && a.max.x >= b.min.x &&
           a.min.y <= b.max.y && a.max.y >= b.min.y;
}

bool circleAABBCollision(const Vec2& center, float radius, const AABB& box) {
    const Vec2 closest{clampf(center.x, box.min.x, box.max.x),
                       clampf(center.y, box.min.y, box.max.y)};
    return lengthSquared(center - closest) <= radius * radius;
}

float distanceToSegment(const Vec2& p, const Vec2& a, const Vec2& b) {
    // Project p on the line: t = (p-a).(b-a) / |b-a|^2, then clamp t to [0,1].
    const Vec2 ab = b - a;
    const float len2 = lengthSquared(ab);
    const float t = len2 > 1e-9f ? clampf(dot(p - a, ab) / len2, 0.0f, 1.0f) : 0.0f;
    return distance(p, a + ab * t);
}

bool segmentCircleCollision(const Vec2& a, const Vec2& b, const Vec2& center, float radius) {
    return distanceToSegment(center, a, b) <= radius;
}

bool sweptCircleCollision(const Vec2& a0, const Vec2& a1, float ra,
                          const Vec2& b0, const Vec2& b1, float rb) {
    // In B's frame of reference B stands still and A moves along the relative segment.
    return segmentCircleCollision(a0 - b0, a1 - b1, Vec2{0.0f, 0.0f}, ra + rb);
}

bool segmentRingCollision(const Vec2& p0, const Vec2& p1, float radius,
                          const Vec2& ringCenter, float ringRadius) {
    // Along the segment the distance to the centre takes every value in [dMin, dMax].
    // The boundary is touched exactly when that interval overlaps [R - r, R + r].
    const float dMin = distanceToSegment(ringCenter, p0, p1);
    const float dMax = std::max(distance(p0, ringCenter), distance(p1, ringCenter));
    return dMin <= ringRadius + radius && dMax >= ringRadius - radius;
}

bool rasterCircleCollision(const std::vector<Point>& pixels, float halfWidth,
                           const Vec2& center, float radius) {
    const float reach = radius + halfWidth;
    const float reach2 = reach * reach;
    return std::any_of(pixels.begin(), pixels.end(), [&](const Point& p) {
        return lengthSquared(toVec2(p) - center) <= reach2;
    });
}

}  // namespace collision
}  // namespace raster
