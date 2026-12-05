#pragma once
// BezierMissile.h - weapon 3. A missile that flies along a cubic Bezier curve.

#include <array>
#include <vector>

#include "graphics/RasterAlgorithms.h"
#include "math/Vec2.h"

namespace raster {

struct BezierMissile {
    std::array<Vec2, 4> control{};
    std::vector<Vec2> curve;  // sampled for GL_POINTS rendering
    ArcLengthTable arcLength;
    float travelled = 0.0f;  // arc length covered so far
    float t = 0.0f;          // Bezier parameter at that arc length
    Vec2 position;
    Vec2 previousPosition;
    bool alive = true;

    // Moves `distance` world units along the curve (constant speed).
    void advance(float distance);
    bool arrived() const { return travelled >= arcLength.totalLength(); }
    Vec2 tangent() const { return bezierTangent(control, t); }
};

BezierMissile makeMissile(const std::array<Vec2, 4>& controlPoints);

// While the player is still placing points, the missing ones follow the cursor.
std::array<Vec2, 4> previewControlPoints(const std::vector<Vec2>& placed, const Vec2& cursor);

}  // namespace raster
