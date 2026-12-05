// RasterAlgorithms.cpp
// See docs/ALGORITHMS.md for the full derivations used in the oral defence.

#include "graphics/RasterAlgorithms.h"

#include <algorithm>
#include <cstdlib>

namespace raster {

namespace {

// BRESENHAM'S LINE ALGORITHM (integer-only, all eight octants)
//
// A line from (x0,y0) to (x1,y1) satisfies the implicit equation
//     F(x,y) = dx*(y - y0) - Dy*(x - x0) = 0
// We keep one integer `err` that measures how far the current pixel is from the
// ideal line. With dx = |x1-x0| (>= 0) and dy = -|y1-y0| (<= 0):
//     err starts at dx + dy
//     e2 = 2*err
//     if e2 >= dy : step in x, err += dy
//     if e2 <= dx : step in y, err += dx
// Both conditions can be true in one iteration, which gives a diagonal step.
// Octants are handled by the step signs sx and sy, so no cases are duplicated.
//
// `visit(pixel, err)` is called for every pixel so that the point list and the
// X-Ray trace come from the very same loop.
template <typename Visit>
void walkLine(int x0, int y0, int x1, int y1, Visit visit) {
    const int dx = std::abs(x1 - x0);
    const int dy = -std::abs(y1 - y0);
    const int sx = x0 < x1 ? 1 : -1;
    const int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    int x = x0;
    int y = y0;

    while (true) {
        visit(Point{x, y}, err);
        if (x == x1 && y == y1) break;  // also terminates zero-length lines

        const int e2 = 2 * err;  // doubling avoids any fraction (no floats)
        if (e2 >= dy) {          // horizontal step is due
            err += dy;
            x += sx;
        }
        if (e2 <= dx) {  // vertical step is due
            err += dx;
            y += sy;
        }
    }
}

}  // namespace

std::vector<Point> bresenhamLine(int x0, int y0, int x1, int y1) {
    std::vector<Point> points;
    points.reserve(static_cast<size_t>(std::max(std::abs(x1 - x0), std::abs(y1 - y0))) + 1);
    walkLine(x0, y0, x1, y1, [&points](const Point& p, int) { points.push_back(p); });
    return points;
}

std::vector<BresenhamStep> bresenhamTrace(int x0, int y0, int x1, int y1) {
    std::vector<BresenhamStep> steps;
    walkLine(x0, y0, x1, y1, [&steps](const Point& p, int err) { steps.push_back({p, err}); });
    return steps;
}

// MIDPOINT CIRCLE ALGORITHM
//
// Circle function: f(x,y) = x^2 + y^2 - r^2   (negative inside, positive outside)
// Starting at (0, r) we walk the octant where the slope is between 0 and -1.
// The next pixel is either E (x+1, y) or SE (x+1, y-1). We evaluate f at the
// midpoint between them: d = f(x+1, y-1/2).
//     Initial value : f(1, r-1/2) = 5/4 - r, rounded to the integer 1 - r
//     d < 0  -> midpoint inside  -> choose E  : d += 2x + 3
//     d >= 0 -> midpoint outside -> choose SE : d += 2(x - y) + 5, y -= 1
// (x and y in the updates are the values of the pixel just plotted.)
std::vector<MidpointStep> midpointTrace(int radius) {
    std::vector<MidpointStep> steps;
    if (radius < 0 || radius > kMaxRasterRadius) return steps;

    int x = 0;
    int y = radius;
    int d = 1 - radius;

    while (x <= y) {
        steps.push_back({x, y, d});
        if (d < 0) {
            d += 2 * x + 3;
        } else {
            d += 2 * (x - y) + 5;
            --y;
        }
        ++x;
    }
    return steps;
}

std::vector<Point> midpointCircle(int centerX, int centerY, int radius) {
    std::vector<Point> points;
    const std::vector<MidpointStep> octant = midpointTrace(radius);
    points.reserve(octant.size() * 8);

    // Eight-way symmetry: (x,y) gives all sign and swap combinations.
    for (const MidpointStep& s : octant) {
        points.emplace_back(centerX + s.x, centerY + s.y);
        points.emplace_back(centerX - s.x, centerY + s.y);
        points.emplace_back(centerX + s.x, centerY - s.y);
        points.emplace_back(centerX - s.x, centerY - s.y);
        points.emplace_back(centerX + s.y, centerY + s.x);
        points.emplace_back(centerX - s.y, centerY + s.x);
        points.emplace_back(centerX + s.y, centerY - s.x);
        points.emplace_back(centerX - s.y, centerY - s.x);
    }

    // On the axes (x == 0) and diagonals (x == y) the mirrors coincide.
    std::sort(points.begin(), points.end());
    points.erase(std::unique(points.begin(), points.end()), points.end());
    return points;
}

int circleOctant(int dx, int dy) {
    const bool steep = std::abs(dy) > std::abs(dx);
    if (dx >= 0 && dy >= 0) return steep ? 1 : 0;
    if (dx < 0 && dy >= 0) return steep ? 2 : 3;
    if (dx < 0 && dy < 0) return steep ? 5 : 4;
    return steep ? 6 : 7;
}

// CUBIC BEZIER CURVE (Bernstein form)
Vec2 evaluateBezier(const Vec2& p0, const Vec2& p1, const Vec2& p2, const Vec2& p3, float t) {
    t = clampf(t, 0.0f, 1.0f);
    const float u = 1.0f - t;

    const float b0 = u * u * u;         // (1-t)^3
    const float b1 = 3.0f * u * u * t;  // 3(1-t)^2 t
    const float b2 = 3.0f * u * t * t;  // 3(1-t) t^2
    const float b3 = t * t * t;         // t^3
    // The four weights are non-negative and always sum to 1, so the curve stays
    // inside the convex hull of its control points.

    return {b0 * p0.x + b1 * p1.x + b2 * p2.x + b3 * p3.x,
            b0 * p0.y + b1 * p1.y + b2 * p2.y + b3 * p3.y};
}

Vec2 bezierDerivative(const Vec2& p0, const Vec2& p1, const Vec2& p2, const Vec2& p3, float t) {
    t = clampf(t, 0.0f, 1.0f);
    const float u = 1.0f - t;
    return (p1 - p0) * (3.0f * u * u) + (p2 - p1) * (6.0f * u * t) + (p3 - p2) * (3.0f * t * t);
}

Vec2 bezierTangent(const std::array<Vec2, 4>& c, float t) {
    const Vec2 d = bezierDerivative(c[0], c[1], c[2], c[3], t);
    if (lengthSquared(d) > 1e-6f) return normalized(d);

    // Derivative is zero (for example P0 == P1 at t = 0): use a finite difference.
    const float h = 0.01f;
    const Vec2 a = evaluateBezier(c[0], c[1], c[2], c[3], t - h);
    const Vec2 b = evaluateBezier(c[0], c[1], c[2], c[3], t + h);
    return normalized(b - a);  // falls back to "up" if the curve is a single point
}

std::vector<Vec2> generateBezierCurve(const std::array<Vec2, 4>& c, int samples) {
    std::vector<Vec2> points;
    if (samples <= 0) return points;
    if (samples == 1) {
        points.push_back(c[0]);
        return points;
    }
    points.reserve(static_cast<size_t>(samples));
    for (int i = 0; i < samples; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(samples - 1);
        points.push_back(evaluateBezier(c[0], c[1], c[2], c[3], t));
    }
    return points;
}

ArcLengthTable::ArcLengthTable(const std::array<Vec2, 4>& controlPoints, int samples) {
    const std::vector<Vec2> pts = generateBezierCurve(controlPoints, std::max(samples, 2));
    cumulative_.resize(pts.size(), 0.0f);
    for (size_t i = 1; i < pts.size(); ++i) {
        cumulative_[i] = cumulative_[i - 1] + distance(pts[i - 1], pts[i]);
    }
}

float ArcLengthTable::parameterAtDistance(float s) const {
    if (cumulative_.size() < 2 || s <= 0.0f) return 0.0f;
    if (s >= totalLength()) return 1.0f;

    // Binary search for the first sample at or beyond distance s (always index >= 1).
    const auto upper = std::lower_bound(cumulative_.begin(), cumulative_.end(), s);
    const size_t i = static_cast<size_t>(upper - cumulative_.begin());

    // Linear interpolation inside that chord.
    const float chord = cumulative_[i] - cumulative_[i - 1];
    const float fraction = chord > 1e-6f ? (s - cumulative_[i - 1]) / chord : 0.0f;
    return (static_cast<float>(i - 1) + fraction) / static_cast<float>(cumulative_.size() - 1);
}

}  // namespace raster
