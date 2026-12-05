#pragma once
// Renderer.h - thin helpers over the OpenGL compatibility pipeline (glBegin/glEnd).
// All coordinates are world units.

#include <string>
#include <vector>

#include "math/Color.h"
#include "math/Point.h"
#include "math/Vec2.h"
#include "math/Viewport.h"

namespace raster {
namespace gfx {

// Letterboxed viewport + gluOrtho2D. Call from the GLUT reshape callback.
void applyProjection(const Viewport& viewport, int windowWidth, int windowHeight);
// Window pixels per world unit; used to scale point sizes and line widths.
float pixelScale();

void beginFrame(const Color& clearColor);
void setColor(const Color& color);
void setAdditive(bool additive);  // additive blending for light-like effects
void lineWidth(float worldWidth);
void pointSize(float worldSize);

void line(const Vec2& a, const Vec2& b, const Color& color, float width = 1.0f);
void glowLine(const Vec2& a, const Vec2& b, const Color& color, float width = 2.0f);

void fillRect(float x, float y, float w, float h, const Color& color);
void gradientRect(float x, float y, float w, float h, const Color& bottom, const Color& top);
void strokeRect(float x, float y, float w, float h, const Color& color, float width = 1.0f);

// Convex polygon (or any polygon that is star-shaped about its first vertex).
void fillPolygon(const std::vector<Vec2>& vertices, const Color& color);
void strokePolygon(const std::vector<Vec2>& vertices, const Color& color, float width = 1.5f);
void glowPolygon(const std::vector<Vec2>& vertices, const Color& color, float width = 1.5f);

// Soft radial light: bright centre fading to transparent.
void radialGlow(const Vec2& center, float radius, const Color& color);
// Regular polygon helpers for DECORATION only (never for the shield mechanic).
std::vector<Vec2> regularPolygon(const Vec2& center, float radius, int sides, float rotationDeg);

// GL_POINTS rendering of algorithm output.
void points(const std::vector<Point>& pts, const Color& color, float size);
void points(const std::vector<Vec2>& pts, const Color& color, float size);
// Three additive passes: wide faint halo, medium glow, bright core.
void glowPoints(const std::vector<Point>& pts, const Color& color, float coreSize);

// Holographic panel: translucent fill, thin border and corner brackets.
void panel(float x, float y, float w, float h, const Color& accent, float alpha = 1.0f);

// Value bar with a dim track and a bright leading edge.
void bar(float x, float y, float w, float h, float fraction, const Color& color);

// ---- Text (FreeGLUT stroke font) -------------------------------------------
enum class Align { Left, Center, Right };
float textWidth(const std::string& text, float height);
// `y` is the baseline, `height` the height of a capital letter.
void text(float x, float y, float height, const std::string& value, const Color& color,
          Align align = Align::Left, float weight = 1.5f);
void glowText(float x, float y, float height, const std::string& value, const Color& color,
              Align align = Align::Left, float weight = 2.0f);

// Saves the current back buffer as a 24-bit BMP. Returns false on I/O failure.
bool saveScreenshot(const std::string& path, int width, int height);

}  // namespace gfx
}  // namespace raster
