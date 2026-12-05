#include "graphics/Renderer.h"

#include <GL/freeglut.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <fstream>

#include "core/Config.h"

#ifndef GL_MULTISAMPLE
#define GL_MULTISAMPLE 0x809D
#endif

namespace raster {
namespace gfx {

namespace {
// The little state the renderer remembers (function-local, not a mutable global).
struct RenderState {
    float pixelScale = 1.0f;  // window pixels per world unit
    bool additive = false;
};
RenderState& renderState() {
    static RenderState state;
    return state;
}

void vertex(const Vec2& v) { glVertex2f(v.x, v.y); }
}  // namespace

void applyProjection(const Viewport& vp) {
    glViewport(vp.x, vp.y, vp.width, vp.height);
    renderState().pixelScale = static_cast<float>(vp.width) / config::kWorldWidth;

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0.0, config::kWorldWidth, 0.0, config::kWorldHeight);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

float pixelScale() { return renderState().pixelScale; }

void beginFrame(const Color& c) {
    // Clear the whole window black first (letterbox bars), then the arena only.
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    GLint vp[4];
    glGetIntegerv(GL_VIEWPORT, vp);
    glEnable(GL_SCISSOR_TEST);  // stays on so nothing bleeds into the bars
    glScissor(vp[0], vp[1], vp[2], vp[3]);
    glClearColor(c.r, c.g, c.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glEnable(GL_LINE_SMOOTH);
    glEnable(GL_POINT_SMOOTH);
    glEnable(GL_MULTISAMPLE);
    glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
    setAdditive(false);
    glLoadIdentity();
}

void setColor(const Color& c) { glColor4f(c.r, c.g, c.b, c.a); }

void setAdditive(bool additive) {
    renderState().additive = additive;
    glBlendFunc(GL_SRC_ALPHA, additive ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
}

void lineWidth(float w) { glLineWidth(std::max(1.0f, w * renderState().pixelScale)); }
void pointSize(float s) { glPointSize(std::max(1.0f, s * renderState().pixelScale)); }

void line(const Vec2& a, const Vec2& b, const Color& color, float width) {
    lineWidth(width);
    setColor(color);
    glBegin(GL_LINES);
    vertex(a);
    vertex(b);
    glEnd();
}

void glowLine(const Vec2& a, const Vec2& b, const Color& color, float width) {
    const bool previous = renderState().additive;
    setAdditive(true);
    line(a, b, color.withAlpha(color.a * 0.12f), width * 5.0f);
    line(a, b, color.withAlpha(color.a * 0.30f), width * 2.4f);
    line(a, b, color, width);
    setAdditive(previous);
}

void fillRect(float x, float y, float w, float h, const Color& color) {
    setColor(color);
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
}

void gradientRect(float x, float y, float w, float h, const Color& bottom, const Color& top) {
    glBegin(GL_QUADS);
    setColor(bottom);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    setColor(top);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
}

void strokeRect(float x, float y, float w, float h, const Color& color, float width) {
    lineWidth(width);
    setColor(color);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
}

void fillPolygon(const std::vector<Vec2>& vertices, const Color& color) {
    setColor(color);
    glBegin(GL_TRIANGLE_FAN);
    for (const Vec2& v : vertices) vertex(v);
    glEnd();
}

void strokePolygon(const std::vector<Vec2>& vertices, const Color& color, float width) {
    lineWidth(width);
    setColor(color);
    glBegin(GL_LINE_LOOP);
    for (const Vec2& v : vertices) vertex(v);
    glEnd();
}

void glowPolygon(const std::vector<Vec2>& vertices, const Color& color, float width) {
    const bool previous = renderState().additive;
    setAdditive(true);
    strokePolygon(vertices, color.withAlpha(color.a * 0.10f), width * 5.5f);
    strokePolygon(vertices, color.withAlpha(color.a * 0.25f), width * 2.6f);
    setAdditive(previous);
    strokePolygon(vertices, color, width);
}

std::vector<Vec2> regularPolygon(const Vec2& center, float radius, int sides, float rotationDeg) {
    std::vector<Vec2> v;
    v.reserve(static_cast<size_t>(sides));
    for (int i = 0; i < sides; ++i) {
        const float angle = rotationDeg + 360.0f * static_cast<float>(i) / static_cast<float>(sides);
        v.push_back(center + fromAngleDegrees(angle) * radius);
    }
    return v;
}

void radialGlow(const Vec2& center, float radius, const Color& color) {
    const bool previous = renderState().additive;
    setAdditive(true);
    glBegin(GL_TRIANGLE_FAN);
    setColor(color);
    vertex(center);
    setColor(color.withAlpha(0.0f));
    constexpr int kSegments = 28;
    for (int i = 0; i <= kSegments; ++i) {
        vertex(center + fromAngleDegrees(360.0f * static_cast<float>(i) / kSegments) * radius);
    }
    glEnd();
    setAdditive(previous);
}

void points(const std::vector<Point>& pts, const Color& color, float size) {
    pointSize(size);
    setColor(color);
    glBegin(GL_POINTS);
    for (const Point& p : pts) glVertex2i(p.x, p.y);
    glEnd();
}

void points(const std::vector<Vec2>& pts, const Color& color, float size) {
    pointSize(size);
    setColor(color);
    glBegin(GL_POINTS);
    for (const Vec2& p : pts) vertex(p);
    glEnd();
}

void glowPoints(const std::vector<Point>& pts, const Color& color, float coreSize) {
    const bool previous = renderState().additive;
    setAdditive(true);
    points(pts, color.withAlpha(color.a * 0.05f), coreSize * 5.0f);
    points(pts, color.withAlpha(color.a * 0.18f), coreSize * 2.4f);
    points(pts, color, coreSize);
    setAdditive(previous);
}

void panel(float x, float y, float w, float h, const Color& accent, float alpha) {
    gradientRect(x, y, w, h, palette::kPanel.withAlpha(0.82f * alpha),
                 mix(palette::kPanel, accent, 0.12f).withAlpha(0.62f * alpha));
    strokeRect(x, y, w, h, accent.withAlpha(0.35f * alpha), 1.0f);

    // Corner brackets.
    const float c = std::min(14.0f, std::min(w, h) * 0.3f);
    const Color bright = accent.withAlpha(alpha);
    lineWidth(2.5f);
    setColor(bright);
    glBegin(GL_LINES);
    glVertex2f(x, y);         glVertex2f(x + c, y);
    glVertex2f(x, y);         glVertex2f(x, y + c);
    glVertex2f(x + w, y);     glVertex2f(x + w - c, y);
    glVertex2f(x + w, y);     glVertex2f(x + w, y + c);
    glVertex2f(x, y + h);     glVertex2f(x + c, y + h);
    glVertex2f(x, y + h);     glVertex2f(x, y + h - c);
    glVertex2f(x + w, y + h); glVertex2f(x + w - c, y + h);
    glVertex2f(x + w, y + h); glVertex2f(x + w, y + h - c);
    glEnd();
}

void bar(float x, float y, float w, float h, float fraction, const Color& color) {
    fraction = clampf(fraction, 0.0f, 1.0f);
    fillRect(x, y, w, h, color.withAlpha(0.12f));
    if (fraction > 0.0f) {
        gradientRect(x, y, w * fraction, h, mix(color, palette::kBackground, 0.45f), color);
        setAdditive(true);
        fillRect(x + w * fraction - 2.0f, y - 2.0f, 3.0f, h + 4.0f, color.withAlpha(0.9f));
        setAdditive(false);
    }
    strokeRect(x, y, w, h, color.withAlpha(0.45f), 1.0f);
}

namespace {
// GLUT_STROKE_ROMAN capital letters are about 119.05 font units tall.
constexpr float kStrokeCapHeight = 119.05f;

float strokeScale(float height) { return height / kStrokeCapHeight; }
}  // namespace

float textWidth(const std::string& value, float height) {
    int units = 0;
    for (char c : value) units += glutStrokeWidth(GLUT_STROKE_ROMAN, static_cast<unsigned char>(c));
    return static_cast<float>(units) * strokeScale(height);
}

void text(float x, float y, float height, const std::string& value, const Color& color,
          Align align, float weight) {
    if (align == Align::Center) x -= textWidth(value, height) * 0.5f;
    if (align == Align::Right) x -= textWidth(value, height);

    setColor(color);
    lineWidth(weight);
    glPushMatrix();
    glTranslatef(x, y, 0.0f);
    glScalef(strokeScale(height), strokeScale(height), 1.0f);
    for (char c : value) glutStrokeCharacter(GLUT_STROKE_ROMAN, static_cast<unsigned char>(c));
    glPopMatrix();
}

void glowText(float x, float y, float height, const std::string& value, const Color& color,
              Align align, float weight) {
    const bool previous = renderState().additive;
    setAdditive(true);
    text(x, y, height, value, color.withAlpha(color.a * 0.10f), align, weight * 4.0f);
    text(x, y, height, value, color.withAlpha(color.a * 0.22f), align, weight * 2.2f);
    setAdditive(previous);
    text(x, y, height, value, color, align, weight);
}

bool saveScreenshot(const std::string& path, int width, int height) {
    if (width <= 0 || height <= 0) return false;
    const int rowBytes = ((width * 3 + 3) / 4) * 4;  // BMP rows are 4-byte aligned
    std::vector<unsigned char> pixels(static_cast<size_t>(rowBytes) * static_cast<size_t>(height));

    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, width, height, 0x80E0 /* GL_BGR */, GL_UNSIGNED_BYTE, pixels.data());

    std::ofstream out(path, std::ios::binary);
    if (!out) return false;

    auto put32 = [&out](std::uint32_t v) {
        for (int i = 0; i < 4; ++i) out.put(static_cast<char>((v >> (8 * i)) & 0xFF));
    };
    auto put16 = [&out](std::uint16_t v) {
        out.put(static_cast<char>(v & 0xFF));
        out.put(static_cast<char>((v >> 8) & 0xFF));
    };

    const auto dataSize = static_cast<std::uint32_t>(pixels.size());
    out.put('B');
    out.put('M');
    put32(54 + dataSize);
    put32(0);
    put32(54);  // pixel data offset
    put32(40);  // BITMAPINFOHEADER
    put32(static_cast<std::uint32_t>(width));
    put32(static_cast<std::uint32_t>(height));  // positive = bottom-up, like OpenGL
    put16(1);
    put16(24);
    put32(0);
    put32(dataSize);
    put32(2835);
    put32(2835);
    put32(0);
    put32(0);
    out.write(reinterpret_cast<const char*>(pixels.data()), static_cast<std::streamsize>(pixels.size()));
    return static_cast<bool>(out);
}

}  // namespace gfx
}  // namespace raster
