#pragma once
// RasterAlgorithms.h - the three mandatory graphics algorithms.
//
// This module is PURE MATHEMATICS: it contains no OpenGL calls. It only produces
// points. The renderer draws them, the collision system tests them, and X-Ray
// mode reads their decision variables - all from the same code.

#include <array>
#include <vector>

#include "math/Point.h"
#include "math/Vec2.h"

namespace raster {

// ---------------------------------------------------------------- Bresenham line

// One iteration of Bresenham's loop, recorded for the X-Ray overlay.
struct BresenhamStep {
    Point pixel;
    int error;  // decision (error) term at the moment this pixel was plotted
};

// Every integer pixel from (x0,y0) to (x1,y1), both ends included. All octants.
std::vector<Point> bresenhamLine(int x0, int y0, int x1, int y1);

// Same walk as bresenhamLine, also returning the error term of every pixel.
std::vector<BresenhamStep> bresenhamTrace(int x0, int y0, int x1, int y1);

// -------------------------------------------------------------- Midpoint circle

// Largest radius the generator accepts; larger or negative radii return nothing.
constexpr int kMaxRasterRadius = 4096;

// One iteration of the midpoint loop in the second octant (x from 0 up to y).
struct MidpointStep {
    int x;
    int y;
    int decision;  // decision parameter evaluated for this pixel
};

// All unique circumference pixels, generated with eight-way symmetry.
std::vector<Point> midpointCircle(int centerX, int centerY, int radius);

// The single-octant walk that midpointCircle mirrors eight times.
std::vector<MidpointStep> midpointTrace(int radius);

// Octant index 0..7 (counter-clockwise from +X) of an offset from the centre.
int circleOctant(int dx, int dy);

// ------------------------------------------------------------- Cubic Bezier

// B(t) = (1-t)^3 P0 + 3(1-t)^2 t P1 + 3(1-t) t^2 P2 + t^3 P3
Vec2 evaluateBezier(const Vec2& p0, const Vec2& p1, const Vec2& p2, const Vec2& p3, float t);

// B'(t) = 3(1-t)^2 (P1-P0) + 6(1-t) t (P2-P1) + 3 t^2 (P3-P2)
Vec2 bezierDerivative(const Vec2& p0, const Vec2& p1, const Vec2& p2, const Vec2& p3, float t);

// Unit tangent that stays valid when the derivative vanishes (coincident points).
Vec2 bezierTangent(const std::array<Vec2, 4>& controlPoints, float t);

// `samples` points at evenly spaced t in [0,1]; both end points are included.
std::vector<Vec2> generateBezierCurve(const std::array<Vec2, 4>& controlPoints, int samples);

// Cumulative chord lengths of a sampled curve. Used to convert "distance travelled"
// back into the parameter t so a missile moves at a constant speed.
class ArcLengthTable {
public:
    ArcLengthTable() = default;
    ArcLengthTable(const std::array<Vec2, 4>& controlPoints, int samples);

    float totalLength() const { return cumulative_.empty() ? 0.0f : cumulative_.back(); }
    float parameterAtDistance(float s) const;

private:
    std::vector<float> cumulative_;  // cumulative_[i] = length from t=0 to sample i
};

}  // namespace raster
