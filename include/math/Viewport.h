#pragma once
// Viewport.h - letterboxed viewport computation and screen-to-world conversion.
//
// Coordinate systems used by RASTER:
//   Screen (GLUT mouse) : origin top-left,    +y DOWN, units = window pixels
//   Viewport (OpenGL)   : origin bottom-left, +y UP,   units = window pixels
//   World (gameplay)    : origin bottom-left, +y UP,   1280 x 720 logical units

#include "math/Vec2.h"

namespace raster {

struct Viewport {
    int x = 0;       // left edge in window pixels
    int y = 0;       // bottom edge in window pixels (OpenGL convention)
    int width = 1;
    int height = 1;
};

// Largest rectangle with the world's aspect ratio that fits the window, centred.
Viewport computeViewport(int windowWidth, int windowHeight, float worldWidth, float worldHeight);

// Converts a GLUT mouse position to world coordinates.
// Returns false when the position lies in the letterbox bars; `world` is then
// still written, clamped to the arena, so an in-progress drag can use it.
bool screenToWorld(const Viewport& vp, int windowHeight, int mouseX, int mouseY,
                   float worldWidth, float worldHeight, Vec2& world);

}  // namespace raster
