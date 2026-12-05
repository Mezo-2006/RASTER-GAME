// CollisionTests.cpp - the collision mathematics.

#include "TestFramework.h"
#include "graphics/RasterAlgorithms.h"
#include "systems/CollisionSystem.h"
#include "weapons/Laser.h"
#include "weapons/Shield.h"

using namespace raster;
using namespace raster::collision;

TEST_CASE(circle_circle) {
    CHECK(circleCircleCollision({0, 0}, 5, {8, 0}, 5));
    CHECK(circleCircleCollision({0, 0}, 5, {10, 0}, 5));  // touching counts
    CHECK(!circleCircleCollision({0, 0}, 5, {10.1f, 0}, 5));
    CHECK(circleCircleCollision({3, 3}, 1, {3, 3}, 1));
}

TEST_CASE(aabb_aabb) {
    const AABB a{{0, 0}, {10, 10}};
    CHECK(aabbCollision(a, {{5, 5}, {15, 15}}));
    CHECK(aabbCollision(a, {{10, 0}, {20, 10}}));  // shared edge
    CHECK(!aabbCollision(a, {{11, 0}, {20, 10}}));
    CHECK(!aabbCollision(a, {{0, 11}, {10, 20}}));
}

TEST_CASE(circle_aabb) {
    const AABB box{{0, 0}, {10, 10}};
    CHECK(circleAABBCollision({5, 5}, 1, box));    // inside
    CHECK(circleAABBCollision({13, 5}, 3, box));   // touching a side
    CHECK(!circleAABBCollision({13, 13}, 3, box)); // corner is 4.24 away
    CHECK(circleAABBCollision({13, 13}, 4.3f, box));
}

TEST_CASE(segment_circle) {
    CHECK(segmentCircleCollision({-100, 0}, {100, 0}, {0, 3}, 5));
    CHECK(!segmentCircleCollision({-100, 0}, {100, 0}, {0, 6}, 5));
    CHECK(!segmentCircleCollision({0, 0}, {10, 0}, {20, 0}, 5));  // beyond the end
    CHECK(segmentCircleCollision({4, 4}, {4, 4}, {4, 6}, 3));     // zero-length segment
    CHECK_NEAR(distanceToSegment({5, 7}, {0, 0}, {10, 0}), 7.0f, 1e-4f);
}

TEST_CASE(swept_circles_catch_tunnelling) {
    // Both end positions are far from the target, yet the path goes through it.
    CHECK(!circleCircleCollision({0, 0}, 2, {500, 0}, 10));
    CHECK(!circleCircleCollision({1000, 0}, 2, {500, 0}, 10));
    CHECK(sweptCircleCollision({0, 0}, {1000, 0}, 2, {500, 0}, {500, 0}, 10));
    // Two objects crossing each other in opposite directions.
    CHECK(sweptCircleCollision({0, 0}, {100, 0}, 2, {100, 0}, {0, 0}, 2));
    // Moving in parallel never touches.
    CHECK(!sweptCircleCollision({0, 0}, {100, 0}, 2, {0, 20}, {100, 20}, 2));
}

TEST_CASE(shield_blocks_inward_and_outward_crossings) {
    const Shield s = makeShield({0, 0}, 100);
    CHECK(s.blocks({0, 150}, {0, 90}, 5));    // entering
    CHECK(s.blocks({0, 50}, {0, 130}, 5));    // leaving
    CHECK(!s.blocks({0, 200}, {0, 130}, 5));  // still outside
    CHECK(!s.blocks({0, 20}, {0, -20}, 5));   // well inside
}

TEST_CASE(shield_cannot_be_tunnelled) {
    const Shield s = makeShield({0, 0}, 60);
    // One enormous frame jumps from one side of the shield to the other.
    CHECK(s.blocks({-900, 0}, {900, 0}, 1));
    CHECK(s.blocks({0, 900}, {0, 0}, 1));
    // Passing outside the circle does not count.
    CHECK(!s.blocks({-900, 70}, {900, 70}, 1));
}

TEST_CASE(laser_hit_region_follows_raster_pixels) {
    const Laser laser = makeLaser({100, 100}, {400, 300});
    CHECK(laser.pixels == bresenhamLine(100, 100, 400, 300));
    CHECK(laser.hits({250, 200}, 10));
    CHECK(laser.hits({100, 100}, 1));   // start point
    CHECK(laser.hits({400, 300}, 1));   // end point
    CHECK(!laser.hits({250, 240}, 10)); // 33 units off the line
    CHECK(!laser.hits({500, 366}, 10)); // on the infinite line but past the end
}

TEST_CASE(laser_zero_length_is_safe) {
    const Laser laser = makeLaser({50, 50}, {50, 50});
    CHECK(laser.pixels.size() == 1);
    CHECK(laser.hits({52, 50}, 3));
    CHECK(!laser.hits({90, 50}, 3));
}

int main() { return testfw::runAll("CollisionTests"); }
