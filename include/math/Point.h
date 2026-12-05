#pragma once
// Point.h - an integer raster coordinate produced by the scan-conversion algorithms.

#include <cmath>

#include "math/Vec2.h"

namespace raster {

struct Point {
    int x = 0;
    int y = 0;

    constexpr Point() = default;
    constexpr Point(int px, int py) : x(px), y(py) {}

    constexpr bool operator==(const Point& o) const { return x == o.x && y == o.y; }
    constexpr bool operator!=(const Point& o) const { return !(*this == o); }
    constexpr bool operator<(const Point& o) const { return x != o.x ? x < o.x : y < o.y; }
};

inline Point toPoint(const Vec2& v) {
    return {static_cast<int>(std::lround(v.x)), static_cast<int>(std::lround(v.y))};
}

inline Vec2 toVec2(const Point& p) {
    return {static_cast<float>(p.x), static_cast<float>(p.y)};
}

}  // namespace raster
