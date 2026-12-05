#include "weapons/BezierMissile.h"

#include <algorithm>

#include "core/Config.h"

namespace raster {

BezierMissile makeMissile(const std::array<Vec2, 4>& controlPoints) {
    BezierMissile m;
    m.control = controlPoints;
    m.curve = generateBezierCurve(controlPoints, config::kMissilePreviewSamples);
    m.arcLength = ArcLengthTable(controlPoints, config::kMissileArcSamples);
    m.position = m.previousPosition = controlPoints[0];
    return m;
}

void BezierMissile::advance(float step) {
    previousPosition = position;
    travelled = std::min(travelled + step, arcLength.totalLength());
    t = arcLength.parameterAtDistance(travelled);
    if (arrived()) t = 1.0f;
    position = evaluateBezier(control[0], control[1], control[2], control[3], t);
}

std::array<Vec2, 4> previewControlPoints(const std::vector<Vec2>& placed, const Vec2& cursor) {
    std::array<Vec2, 4> control{cursor, cursor, cursor, cursor};
    for (size_t i = 0; i < placed.size() && i < 4; ++i) control[i] = placed[i];
    return control;
}

}  // namespace raster
