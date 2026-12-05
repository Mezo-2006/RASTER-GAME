#include "math/Viewport.h"

#include <algorithm>
#include <cmath>

namespace raster {

Viewport computeViewport(int windowWidth, int windowHeight, float worldWidth, float worldHeight) {
    const int w = std::max(windowWidth, 1);
    const int h = std::max(windowHeight, 1);

    // One uniform scale for both axes keeps circles circular.
    const float scale = std::min(static_cast<float>(w) / worldWidth,
                                 static_cast<float>(h) / worldHeight);

    Viewport vp;
    vp.width = std::max(1, static_cast<int>(std::lround(worldWidth * scale)));
    vp.height = std::max(1, static_cast<int>(std::lround(worldHeight * scale)));
    vp.x = (w - vp.width) / 2;   // pillarbox bars
    vp.y = (h - vp.height) / 2;  // letterbox bars
    return vp;
}

bool screenToWorld(const Viewport& vp, int windowHeight, int mouseX, int mouseY,
                   float worldWidth, float worldHeight, Vec2& world) {
    // Step 1: flip the Y axis (GLUT counts down from the top, OpenGL up from the bottom).
    // Pixel centres are used (+0.5) so the mapping is symmetric.
    const float glX = static_cast<float>(mouseX) + 0.5f;
    const float glY = static_cast<float>(windowHeight - mouseY) - 0.5f;

    // Step 2: make the position relative to the viewport and normalise to [0, 1].
    const float u = (glX - static_cast<float>(vp.x)) / static_cast<float>(vp.width);
    const float v = (glY - static_cast<float>(vp.y)) / static_cast<float>(vp.height);

    // Step 3: scale to world units.
    world = {clampf(u, 0.0f, 1.0f) * worldWidth, clampf(v, 0.0f, 1.0f) * worldHeight};
    return u >= 0.0f && u <= 1.0f && v >= 0.0f && v <= 1.0f;
}

}  // namespace raster
