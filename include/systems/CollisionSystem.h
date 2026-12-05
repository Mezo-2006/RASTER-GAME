#pragma once
// CollisionSystem.h - pure collision mathematics (no game state).

#include <vector>

#include "math/Point.h"
#include "math/Vec2.h"

namespace raster {
namespace collision {

struct AABB {
    Vec2 min;
    Vec2 max;
};

// Circles overlap when the centre distance is at most the sum of the radii.
bool circleCircleCollision(const Vec2& c1, float r1, const Vec2& c2, float r2);

// Boxes overlap when their intervals overlap on BOTH axes.
bool aabbCollision(const AABB& a, const AABB& b);

// Compare the radius with the distance to the closest point of the box.
bool circleAABBCollision(const Vec2& center, float radius, const AABB& box);

// Shortest distance from point p to the segment ab.
float distanceToSegment(const Vec2& p, const Vec2& a, const Vec2& b);

bool segmentCircleCollision(const Vec2& a, const Vec2& b, const Vec2& center, float radius);

// Two circles moving linearly during one frame (a0->a1 and b0->b1).
// Catches fast objects that would "tunnel" through each other.
bool sweptCircleCollision(const Vec2& a0, const Vec2& a1, float ra,
                          const Vec2& b0, const Vec2& b1, float rb);

// A small circle moving p0->p1 against a RING (circle boundary) of radius R.
// True if it touches or crosses the boundary from either side during the move.
bool segmentRingCollision(const Vec2& p0, const Vec2& p1, float radius,
                          const Vec2& ringCenter, float ringRadius);

// True if any raster pixel of the laser lies within (radius + halfWidth) of the centre.
bool rasterCircleCollision(const std::vector<Point>& pixels, float halfWidth,
                           const Vec2& center, float radius);

}  // namespace collision
}  // namespace raster
