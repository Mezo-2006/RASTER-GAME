#pragma once
// Laser.h - weapon 1. Its geometry AND its hit region are Bresenham output.

#include <vector>

#include "core/Config.h"
#include "graphics/RasterAlgorithms.h"
#include "math/Point.h"
#include "math/Vec2.h"

namespace raster {

struct Laser {
    Point start;
    Point end;
    std::vector<Point> pixels;
    float halfWidth = config::kLaserHalfWidth;
    float age = 0.0f;

    bool finished() const { return age >= config::kLaserDuration; }
    float fade() const { return clampf(1.0f - age / config::kLaserDuration, 0.0f, 1.0f); }

    // Hit test against a circular enemy, using the raster pixels.
    bool hits(const Vec2& center, float radius) const;
};

Laser makeLaser(const Vec2& from, const Vec2& to);

}  // namespace raster
