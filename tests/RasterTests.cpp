// RasterTests.cpp - Bresenham, midpoint circle, Bezier and viewport tests.
// No OpenGL window is needed.

#include <algorithm>
#include <array>
#include <cstdlib>
#include <set>

#include "TestFramework.h"
#include "graphics/RasterAlgorithms.h"
#include "math/Viewport.h"

using namespace raster;

namespace {

// Consecutive pixels must be neighbours (8-connectivity) and never repeat.
bool isConnected(const std::vector<Point>& pts) {
    for (size_t i = 1; i < pts.size(); ++i) {
        const int dx = std::abs(pts[i].x - pts[i - 1].x);
        const int dy = std::abs(pts[i].y - pts[i - 1].y);
        if (dx > 1 || dy > 1 || (dx == 0 && dy == 0)) return false;
    }
    return true;
}

// Properties every correct Bresenham line must have.
bool isValidLine(int x0, int y0, int x1, int y1) {
    const std::vector<Point> pts = bresenhamLine(x0, y0, x1, y1);
    const int major = std::max(std::abs(x1 - x0), std::abs(y1 - y0));
    if (pts.size() != static_cast<size_t>(major) + 1) return false;
    if (pts.front() != Point{x0, y0} || pts.back() != Point{x1, y1}) return false;
    if (!isConnected(pts)) return false;

    // Every pixel lies within half a pixel of the ideal line (measured on the minor axis):
    // |dx*(y-y0) - dy*(x-x0)| <= major/2
    const long long dx = x1 - x0;
    const long long dy = y1 - y0;
    for (const Point& p : pts) {
        const long long cross = dx * (p.y - y0) - dy * (p.x - x0);
        if (2 * std::llabs(cross) > major) return false;
    }
    return true;
}

bool contains(const std::vector<Point>& pts, Point p) {
    return std::binary_search(pts.begin(), pts.end(), p);
}

}  // namespace

// ------------------------------------------------------------------ Bresenham

TEST_CASE(bresenham_horizontal) {
    const auto pts = bresenhamLine(2, 5, 8, 5);
    CHECK(pts.size() == 7);
    for (const Point& p : pts) CHECK(p.y == 5);
    CHECK(isValidLine(2, 5, 8, 5));
}

TEST_CASE(bresenham_vertical) {
    const auto pts = bresenhamLine(4, -3, 4, 6);
    CHECK(pts.size() == 10);
    for (const Point& p : pts) CHECK(p.x == 4);
    CHECK(isValidLine(4, -3, 4, 6));
}

TEST_CASE(bresenham_diagonal) {
    const auto pts = bresenhamLine(0, 0, 5, 5);
    CHECK(pts.size() == 6);
    for (int i = 0; i < static_cast<int>(pts.size()); ++i) CHECK(pts[i] == Point(i, i));
}

TEST_CASE(bresenham_known_pixels_positive_slope) {
    const std::vector<Point> expected = {{0, 0}, {1, 0}, {2, 1}, {3, 1}, {4, 2}, {5, 2}};
    const auto pts = bresenhamLine(0, 0, 5, 2);
    CHECK(pts == expected);  // hand-traced: err0 = 3
    CHECK(isValidLine(0, 0, 5, 2));
}

TEST_CASE(bresenham_negative_slope) {
    CHECK(isValidLine(0, 10, 20, 2));
    CHECK(isValidLine(-5, 7, 3, -30));
}

TEST_CASE(bresenham_reversed_endpoints) {
    const auto a = bresenhamLine(10, 20, 90, 55);
    const auto b = bresenhamLine(90, 55, 10, 20);
    CHECK(a.size() == b.size());
    CHECK(a.front() == b.back());
    CHECK(a.back() == b.front());
    CHECK(isValidLine(90, 55, 10, 20));
}

TEST_CASE(bresenham_all_eight_octants) {
    const int ends[8][2] = {{50, 20}, {20, 50}, {-20, 50}, {-50, 20},
                            {-50, -20}, {-20, -50}, {20, -50}, {50, -20}};
    for (const auto& e : ends) CHECK(isValidLine(0, 0, e[0], e[1]));
}

TEST_CASE(bresenham_exhaustive_neighbourhood) {
    int invalid = 0;
    for (int x = -24; x <= 24; ++x) {
        for (int y = -24; y <= 24; ++y) {
            if (!isValidLine(3, -2, x, y)) ++invalid;
        }
    }
    CHECK(invalid == 0);
}

TEST_CASE(bresenham_identical_endpoints) {
    const auto pts = bresenhamLine(7, 7, 7, 7);
    CHECK(pts.size() == 1);
    CHECK(pts[0] == Point(7, 7));
}

TEST_CASE(bresenham_trace_matches_line) {
    const auto line = bresenhamLine(1, 2, 40, 17);
    const auto trace = bresenhamTrace(1, 2, 40, 17);
    CHECK(line.size() == trace.size());
    for (size_t i = 0; i < line.size(); ++i) CHECK(line[i] == trace[i].pixel);
    CHECK(trace.front().error == 39 - 15);  // err0 = dx + dy with dy negative
}

// ------------------------------------------------------------- Midpoint circle

TEST_CASE(circle_radius_zero) {
    const auto pts = midpointCircle(3, 4, 0);
    CHECK(pts.size() == 1);
    CHECK(pts[0] == Point(3, 4));
}

TEST_CASE(circle_radius_one) {
    const auto pts = midpointCircle(0, 0, 1);
    CHECK(pts.size() == 4);
    CHECK(contains(pts, {1, 0}));
    CHECK(contains(pts, {-1, 0}));
    CHECK(contains(pts, {0, 1}));
    CHECK(contains(pts, {0, -1}));
}

TEST_CASE(circle_multiple_radii_lie_on_circumference) {
    for (int r : {2, 3, 5, 10, 37, 100, 170}) {
        const auto pts = midpointCircle(0, 0, r);
        CHECK(!pts.empty());
        for (const Point& p : pts) {
            const float d = std::sqrt(static_cast<float>(p.x * p.x + p.y * p.y));
            CHECK_NEAR(d, static_cast<float>(r), 0.75f);
        }
        CHECK(contains(pts, {r, 0}));
        CHECK(contains(pts, {0, -r}));
    }
}

TEST_CASE(circle_eight_way_symmetry) {
    const auto pts = midpointCircle(0, 0, 53);
    for (const Point& p : pts) {
        CHECK(contains(pts, {-p.x, p.y}));
        CHECK(contains(pts, {p.x, -p.y}));
        CHECK(contains(pts, {-p.x, -p.y}));
        CHECK(contains(pts, {p.y, p.x}));
        CHECK(contains(pts, {-p.y, -p.x}));
    }
}

TEST_CASE(circle_has_no_gaps_and_no_duplicates) {
    const auto pts = midpointCircle(0, 0, 61);
    CHECK(std::set<Point>(pts.begin(), pts.end()).size() == pts.size());
    for (const Point& p : pts) {
        int neighbours = 0;
        for (int dx = -1; dx <= 1; ++dx) {
            for (int dy = -1; dy <= 1; ++dy) {
                if ((dx != 0 || dy != 0) && contains(pts, {p.x + dx, p.y + dy})) ++neighbours;
            }
        }
        CHECK(neighbours >= 2);
    }
}

TEST_CASE(circle_center_translation) {
    const auto origin = midpointCircle(0, 0, 25);
    const auto moved = midpointCircle(300, -40, 25);
    CHECK(origin.size() == moved.size());
    for (const Point& p : origin) CHECK(contains(moved, {p.x + 300, p.y - 40}));
}

TEST_CASE(circle_rejects_negative_radius) {
    CHECK(midpointCircle(0, 0, -1).empty());
    CHECK(midpointTrace(-10).empty());
}

TEST_CASE(circle_maximum_radius) {
    CHECK(!midpointCircle(0, 0, kMaxRasterRadius).empty());
    CHECK(midpointCircle(0, 0, kMaxRasterRadius + 1).empty());
}

TEST_CASE(circle_initial_decision_parameter) {
    const auto steps = midpointTrace(40);
    CHECK(steps.front().x == 0);
    CHECK(steps.front().y == 40);
    CHECK(steps.front().decision == 1 - 40);
}

TEST_CASE(circle_octant_classification) {
    CHECK(circleOctant(10, 2) == 0);
    CHECK(circleOctant(2, 10) == 1);
    CHECK(circleOctant(-2, 10) == 2);
    CHECK(circleOctant(-10, 2) == 3);
    CHECK(circleOctant(-10, -2) == 4);
    CHECK(circleOctant(-2, -10) == 5);
    CHECK(circleOctant(2, -10) == 6);
    CHECK(circleOctant(10, -2) == 7);
}

// ---------------------------------------------------------------------- Bezier

namespace {
const std::array<Vec2, 4> kCurve = {Vec2{0, 0}, Vec2{0, 100}, Vec2{100, 100}, Vec2{100, 0}};
}

TEST_CASE(bezier_endpoints) {
    const Vec2 a = evaluateBezier(kCurve[0], kCurve[1], kCurve[2], kCurve[3], 0.0f);
    const Vec2 b = evaluateBezier(kCurve[0], kCurve[1], kCurve[2], kCurve[3], 1.0f);
    CHECK_NEAR(a.x, 0.0f, 1e-4f);
    CHECK_NEAR(a.y, 0.0f, 1e-4f);
    CHECK_NEAR(b.x, 100.0f, 1e-4f);
    CHECK_NEAR(b.y, 0.0f, 1e-4f);
}

TEST_CASE(bezier_midpoint_value) {
    // B(1/2) = (P0 + 3P1 + 3P2 + P3) / 8 = (50, 75)
    const Vec2 m = evaluateBezier(kCurve[0], kCurve[1], kCurve[2], kCurve[3], 0.5f);
    CHECK_NEAR(m.x, 50.0f, 1e-4f);
    CHECK_NEAR(m.y, 75.0f, 1e-4f);
}

TEST_CASE(bezier_straight_line_configuration) {
    const std::array<Vec2, 4> line = {Vec2{0, 0}, Vec2{10, 10}, Vec2{20, 20}, Vec2{30, 30}};
    for (const Vec2& p : generateBezierCurve(line, 50)) CHECK_NEAR(p.x, p.y, 1e-4f);
}

TEST_CASE(bezier_sample_count) {
    CHECK(generateBezierCurve(kCurve, 64).size() == 64);
    CHECK(generateBezierCurve(kCurve, 2).size() == 2);
    CHECK(generateBezierCurve(kCurve, 1).size() == 1);
    CHECK(generateBezierCurve(kCurve, 0).empty());
    CHECK(generateBezierCurve(kCurve, -5).empty());
}

TEST_CASE(bezier_trajectory_is_smooth) {
    const auto pts = generateBezierCurve(kCurve, 200);
    for (size_t i = 1; i < pts.size(); ++i) CHECK(distance(pts[i - 1], pts[i]) < 4.0f);
}

TEST_CASE(bezier_degenerate_control_points) {
    const std::array<Vec2, 4> dot4 = {Vec2{5, 5}, Vec2{5, 5}, Vec2{5, 5}, Vec2{5, 5}};
    for (const Vec2& p : generateBezierCurve(dot4, 10)) CHECK_NEAR(distance(p, {5, 5}), 0.0f, 1e-4f);
    CHECK_NEAR(length(bezierTangent(dot4, 0.5f)), 1.0f, 1e-4f);  // still a unit vector
    const ArcLengthTable table(dot4, 32);
    CHECK_NEAR(table.totalLength(), 0.0f, 1e-4f);
    CHECK_NEAR(table.parameterAtDistance(10.0f), 1.0f, 1e-4f);

    // P0 == P1: derivative is zero at t = 0 but a tangent must still exist.
    const std::array<Vec2, 4> cusp = {Vec2{0, 0}, Vec2{0, 0}, Vec2{50, 0}, Vec2{100, 0}};
    CHECK_NEAR(bezierTangent(cusp, 0.0f).x, 1.0f, 1e-3f);
}

TEST_CASE(bezier_tangent_direction) {
    CHECK_NEAR(bezierTangent(kCurve, 0.0f).y, 1.0f, 1e-4f);
    CHECK_NEAR(bezierTangent(kCurve, 0.5f).x, 1.0f, 1e-4f);
    CHECK_NEAR(bezierTangent(kCurve, 1.0f).y, -1.0f, 1e-4f);
}

TEST_CASE(bezier_arc_length_gives_constant_speed) {
    const std::array<Vec2, 4> uneven = {Vec2{0, 0}, Vec2{0, 400}, Vec2{10, 400}, Vec2{600, 0}};
    const ArcLengthTable table(uneven, 256);
    const float step = table.totalLength() / 20.0f;
    Vec2 previous = uneven[0];
    for (int i = 1; i <= 20; ++i) {
        const float t = table.parameterAtDistance(step * static_cast<float>(i));
        const Vec2 now = evaluateBezier(uneven[0], uneven[1], uneven[2], uneven[3], t);
        // Chord can be slightly shorter than the arc where the curve bends.
        CHECK_NEAR(distance(previous, now), step, step * 0.12f);
        previous = now;
    }
}

// ------------------------------------------------------- Viewport / mouse mapping

TEST_CASE(viewport_exact_window) {
    const Viewport vp = computeViewport(1280, 720, 1280, 720);
    CHECK(vp.x == 0 && vp.y == 0 && vp.width == 1280 && vp.height == 720);
}

TEST_CASE(viewport_letterbox_and_pillarbox) {
    const Viewport tall = computeViewport(1280, 1000, 1280, 720);
    CHECK(tall.width == 1280 && tall.height == 720 && tall.x == 0 && tall.y == 140);
    const Viewport wide = computeViewport(2000, 720, 1280, 720);
    CHECK(wide.width == 1280 && wide.height == 720 && wide.x == 360 && wide.y == 0);
    const Viewport minimised = computeViewport(0, 0, 1280, 720);
    CHECK(minimised.width >= 1 && minimised.height >= 1);
}

TEST_CASE(mouse_mapping_flips_y_and_scales) {
    const Viewport vp = computeViewport(640, 360, 1280, 720);  // half size
    Vec2 world;
    CHECK(screenToWorld(vp, 360, 0, 0, 1280, 720, world));  // top-left pixel
    CHECK_NEAR(world.x, 1.0f, 1e-3f);
    CHECK_NEAR(world.y, 719.0f, 1e-3f);
    CHECK(screenToWorld(vp, 360, 320, 180, 1280, 720, world));  // centre
    CHECK_NEAR(world.x, 641.0f, 1e-3f);
    CHECK_NEAR(world.y, 359.0f, 1e-3f);
}

TEST_CASE(mouse_mapping_rejects_letterbox_clicks) {
    const Viewport vp = computeViewport(1280, 1000, 1280, 720);
    Vec2 world;
    CHECK(!screenToWorld(vp, 1000, 600, 50, 1280, 720, world));   // in the top bar
    CHECK_NEAR(world.y, 720.0f, 1e-3f);                           // clamped
    CHECK(!screenToWorld(vp, 1000, 600, 990, 1280, 720, world));  // in the bottom bar
    CHECK(screenToWorld(vp, 1000, 600, 500, 1280, 720, world));   // inside
}

int main() { return testfw::runAll("RasterTests"); }
