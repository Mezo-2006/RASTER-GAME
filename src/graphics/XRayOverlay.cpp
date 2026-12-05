// XRayOverlay.cpp
// Everything shown here is read from bresenhamTrace / midpointTrace /
// evaluateBezier applied to the geometry that is actually in play.

#include "graphics/XRayOverlay.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "graphics/RasterAlgorithms.h"
#include "graphics/Renderer.h"

namespace raster {
namespace xray {

namespace {

constexpr float kPanelX = 16.0f;
constexpr float kPanelY = 140.0f;
constexpr float kPanelW = 310.0f;
constexpr float kPanelH = 430.0f;
constexpr int kWindow = 12;  // pixels shown in the magnifier
constexpr float kCellSize = 15.0f;

std::string str(int v) { return std::to_string(v); }
std::string str(float v) {  // two decimals
    const int scaled = static_cast<int>(std::lround(v * 100.0f));
    const int fraction = std::abs(scaled % 100);
    return std::string(scaled < 0 && scaled > -100 ? "-" : "") + std::to_string(scaled / 100) + "." +
           (fraction < 10 ? "0" : "") + std::to_string(fraction);
}
std::string str(const Point& p) { return "(" + str(p.x) + ", " + str(p.y) + ")"; }
std::string str(const Vec2& v) { return str(toPoint(v)); }

class Readout {  // writes label/value rows from the top of the panel downwards
public:
    explicit Readout(const char* title, const Color& accent) {
        gfx::panel(kPanelX, kPanelY, kPanelW, kPanelH, accent, 0.95f);
        gfx::glowText(kPanelX + 12.0f, kPanelY + kPanelH - 24.0f, 11.0f, title, accent);
    }
    void row(const std::string& label, const std::string& value, const Color& color = palette::kText) {
        gfx::text(kPanelX + 12.0f, y_, 9.0f, label, palette::kTextDim, gfx::Align::Left, 1.2f);
        gfx::text(kPanelX + kPanelW - 12.0f, y_, 9.0f, value, color, gfx::Align::Right, 1.2f);
        y_ -= 18.0f;
    }

private:
    float y_ = kPanelY + kPanelH - 48.0f;
};

// Magnifies a short run of pixels onto a grid so the stepping is visible.
void magnifier(const std::vector<Point>& run, int current, const Color& color) {
    if (run.empty()) return;
    int minX = run[0].x, minY = run[0].y;
    for (const Point& p : run) {
        minX = std::min(minX, p.x);
        minY = std::min(minY, p.y);
    }
    const float ox = kPanelX + (kPanelW - kWindow * kCellSize) * 0.5f;
    const float oy = kPanelY + 22.0f;
    for (int i = 0; i <= kWindow; ++i) {
        const float k = static_cast<float>(i) * kCellSize;
        gfx::line({ox + k, oy}, {ox + k, oy + kWindow * kCellSize}, palette::kTextDim.withAlpha(0.22f), 1.0f);
        gfx::line({ox, oy + k}, {ox + kWindow * kCellSize, oy + k}, palette::kTextDim.withAlpha(0.22f), 1.0f);
    }
    for (size_t i = 0; i < run.size(); ++i) {
        const int cx = run[i].x - minX;
        const int cy = run[i].y - minY;
        if (cx >= kWindow || cy >= kWindow) continue;
        const bool isCurrent = static_cast<int>(i) == current;
        gfx::fillRect(ox + static_cast<float>(cx) * kCellSize + 1.0f,
                      oy + static_cast<float>(cy) * kCellSize + 1.0f, kCellSize - 2.0f, kCellSize - 2.0f,
                      isCurrent ? palette::kWhite : color.withAlpha(0.65f));
    }
    gfx::text(kPanelX + kPanelW * 0.5f, kPanelY + 8.0f, 7.5f, "PIXEL MAGNIFIER (ACTUAL OUTPUT)",
              palette::kTextDim, gfx::Align::Center, 1.0f);
}

void marker(const Vec2& p, const std::string& label, const Color& color) {
    gfx::line(p + Vec2{-7, 0}, p + Vec2{7, 0}, color, 1.5f);
    gfx::line(p + Vec2{0, -7}, p + Vec2{0, 7}, color, 1.5f);
    gfx::text(p.x + 9.0f, p.y + 7.0f, 9.0f, label, color);
}

// Index that steps through n items so the audience can follow the loop.
int animated(float time, size_t n) {
    return n == 0 ? 0 : static_cast<int>(time * 5.0f) % static_cast<int>(n);
}

// ----------------------------------------------------------------- Bresenham
void bresenhamView(const Game& game) {
    const DrawingTool& tool = game.tool();
    const World& w = game.world();
    Point a, b;
    const char* source = "LIVE DRAG";
    if (tool.dragging) {
        a = toPoint(tool.anchor);
        b = toPoint(game.mouse());
    } else if (w.lastLaser) {
        a = w.lastLaser->start;
        b = w.lastLaser->end;
        source = "LAST LASER";
    } else {
        Readout out("X-RAY : BRESENHAM LINE", palette::kLaser);
        out.row("DRAG A LASER TO INSPECT IT", "");
        return;
    }
    const std::vector<BresenhamStep> trace = bresenhamTrace(a.x, a.y, b.x, b.y);
    std::vector<Point> pixels;
    for (const BresenhamStep& s : trace) pixels.push_back(s.pixel);

    // Overlay: raster points, endpoints and the dx / dy triangle.
    std::vector<Point> sparse;
    for (size_t i = 0; i < pixels.size(); i += 8) sparse.push_back(pixels[i]);
    gfx::points(pixels, palette::kLaser.withAlpha(0.5f), 1.2f);
    gfx::points(sparse, palette::kWhite, 3.5f);
    const Vec2 corner{static_cast<float>(b.x), static_cast<float>(a.y)};
    gfx::line(toVec2(a), corner, palette::kTextDim.withAlpha(0.6f), 1.0f);
    gfx::line(corner, toVec2(b), palette::kTextDim.withAlpha(0.6f), 1.0f);
    marker(toVec2(a), "START " + str(a), palette::kLaser);
    marker(toVec2(b), "END " + str(b), palette::kLaser);

    const int i = animated(game.uiTime(), trace.size());
    const BresenhamStep& step = trace[static_cast<size_t>(i)];
    gfx::radialGlow(toVec2(step.pixel), 14.0f, palette::kWhite);

    const int dx = std::abs(b.x - a.x);
    const int dy = -std::abs(b.y - a.y);
    Readout out("X-RAY : BRESENHAM LINE", palette::kLaser);
    out.row("SOURCE", source);
    out.row("START (x0, y0)", str(a));
    out.row("END (x1, y1)", str(b));
    out.row("dx = |x1-x0|", str(dx));
    out.row("dy = -|y1-y0|", str(dy));
    out.row("err0 = dx + dy", str(dx + dy));
    out.row("GENERATED POINTS", str(static_cast<int>(trace.size())), palette::kLaser);
    out.row("STEP i", str(i));
    out.row("PIXEL", str(step.pixel));
    out.row("err", str(step.error));
    const int e2 = 2 * step.error;
    out.row("e2 = 2 err", str(e2));
    out.row("STEP X ? (e2 >= dy)", e2 >= dy ? "YES" : "NO");
    out.row("STEP Y ? (e2 <= dx)", e2 <= dx ? "YES" : "NO");

    // Show the window of pixels that contains step i.
    const int first = (i / kWindow) * kWindow;
    const int last = std::min(first + kWindow, static_cast<int>(pixels.size()));
    magnifier({pixels.begin() + first, pixels.begin() + last}, i - first, palette::kLaser);
}

// ----------------------------------------------------------- Midpoint circle
void circleOverlay(const Point& c, int radius) {
    const Color octantColors[2] = {palette::kWhite, palette::kShield};
    for (const Point& p : midpointCircle(c.x, c.y, radius)) {
        const int octant = circleOctant(p.x - c.x, p.y - c.y);
        gfx::points(std::vector<Point>{p}, octantColors[octant % 2], 2.4f);
    }
    const Vec2 center = toVec2(c);
    for (int i = 0; i < 8; ++i) {
        const float angle = 45.0f * static_cast<float>(i);
        gfx::line(center, center + fromAngleDegrees(angle) * static_cast<float>(radius),
                  palette::kShield.withAlpha(0.28f), 1.0f);
        const Vec2 label = center + fromAngleDegrees(angle + 22.5f) * (static_cast<float>(radius) - 15.0f);
        gfx::text(label.x, label.y - 4.0f, 8.0f, str(i), palette::kTextDim, gfx::Align::Center);
    }
    marker(center, "C " + str(c) + "  r=" + str(radius), palette::kText);
}

void midpointView(const Game& game) {
    const DrawingTool& tool = game.tool();
    const World& w = game.world();
    Point c;
    int radius = 0;
    const char* source = "LIVE DRAG";
    if (tool.dragging) {
        c = toPoint(tool.anchor);
        radius = clampShieldRadius(distance(tool.anchor, game.mouse()));
        circleOverlay(c, radius);
    } else if (!w.shields.empty()) {
        for (const Shield& s : w.shields) circleOverlay(s.center, s.radius);
        c = w.shields.back().center;
        radius = w.shields.back().radius;
        source = "NEWEST SHIELD";
    } else {
        Readout out("X-RAY : MIDPOINT CIRCLE", palette::kShield);
        out.row("DRAW A SHIELD TO INSPECT IT", "");
        return;
    }

    const std::vector<MidpointStep> trace = midpointTrace(radius);
    const int i = animated(game.uiTime(), trace.size());
    const MidpointStep& s = trace[static_cast<size_t>(i)];

    // The current octant pixel and its seven mirror images.
    const int xs[2] = {s.x, s.y};
    const int ys[2] = {s.y, s.x};
    for (int k = 0; k < 2; ++k) {
        for (const int sx : {-1, 1}) {
            for (const int sy : {-1, 1}) {
                gfx::radialGlow(toVec2({c.x + sx * xs[k], c.y + sy * ys[k]}), 9.0f, palette::kWhite);
            }
        }
    }

    Readout out("X-RAY : MIDPOINT CIRCLE", palette::kShield);
    out.row("SOURCE", source);
    out.row("CENTRE", str(c));
    out.row("RADIUS r", str(radius));
    out.row("d0 = 1 - r", str(1 - radius));
    out.row("OCTANT STEPS", str(static_cast<int>(trace.size())));
    out.row("UNIQUE POINTS (8-WAY)",
            str(static_cast<int>(midpointCircle(c.x, c.y, radius).size())), palette::kShield);
    out.row("STEP i", str(i));
    out.row("(x, y)", str(Point{s.x, s.y}));
    out.row("DECISION d", str(s.decision));
    out.row("CHOICE", s.decision < 0 ? "E  (x+1, y)" : "SE (x+1, y-1)");
    out.row("d += ", s.decision < 0 ? str(2 * s.x + 3) : str(2 * (s.x - s.y) + 5));

    const int first = (i / kWindow) * kWindow;
    std::vector<Point> run;
    for (int k = first; k < std::min(first + kWindow, static_cast<int>(trace.size())); ++k) {
        run.push_back({trace[static_cast<size_t>(k)].x, trace[static_cast<size_t>(k)].y});
    }
    magnifier(run, i - first, palette::kShield);
}

// -------------------------------------------------------------------- Bezier
void bezierView(const Game& game) {
    const DrawingTool& tool = game.tool();
    const World& w = game.world();
    std::array<Vec2, 4> p{};
    float t = std::fmod(game.uiTime() * 0.35f, 1.0f);
    const char* source = "LIVE PREVIEW";
    if (!tool.controlPoints.empty()) {
        p = previewControlPoints(tool.controlPoints, game.mouse());
    } else if (!w.missiles.empty()) {
        p = w.missiles.back().control;
        t = w.missiles.back().t;  // the real parameter of the flying missile
        source = "MISSILE IN FLIGHT";
    } else if (w.lastCurve) {
        p = *w.lastCurve;
        source = "LAST CURVE";
    } else {
        Readout out("X-RAY : CUBIC BEZIER", palette::kMissile);
        out.row("PLACE P0 TO INSPECT A CURVE", "");
        return;
    }

    // Control polygon, sampled curve and the de Casteljau construction at t.
    for (int i = 0; i < 3; ++i) gfx::line(p[i], p[i + 1], palette::kText.withAlpha(0.45f), 1.0f);
    gfx::points(generateBezierCurve(p, 48), palette::kMissile, 3.5f);
    for (int i = 0; i < 4; ++i) marker(p[static_cast<size_t>(i)], "P" + str(i), palette::kText);

    const Vec2 q0 = lerp(p[0], p[1], t), q1 = lerp(p[1], p[2], t), q2 = lerp(p[2], p[3], t);
    const Vec2 r0 = lerp(q0, q1, t), r1 = lerp(q1, q2, t);
    gfx::line(q0, q1, palette::kShield, 1.2f);
    gfx::line(q1, q2, palette::kShield, 1.2f);
    gfx::line(r0, r1, palette::kLaser, 1.5f);

    const Vec2 at = evaluateBezier(p[0], p[1], p[2], p[3], t);
    const Vec2 tangent = bezierTangent(p, t);
    gfx::glowLine(at, at + tangent * 60.0f, palette::kCore, 2.0f);
    gfx::radialGlow(at, 15.0f, palette::kWhite);

    Readout out("X-RAY : CUBIC BEZIER", palette::kMissile);
    out.row("SOURCE", source);
    for (int i = 0; i < 4; ++i) out.row("P" + str(i), str(p[static_cast<size_t>(i)]));
    out.row("PARAMETER t", str(t), palette::kMissile);
    const float u = 1.0f - t;
    out.row("(1-t)^3", str(u * u * u));
    out.row("3(1-t)^2 t", str(3.0f * u * u * t));
    out.row("3(1-t) t^2", str(3.0f * u * t * t));
    out.row("t^3", str(t * t * t));
    out.row("B(t) = POSITION", str(at), palette::kMissile);
    out.row("TANGENT (unit)", "(" + str(tangent.x) + ", " + str(tangent.y) + ")", palette::kCore);
    out.row("HEADING (deg)", str(angleDegrees(tangent)));
    out.row("ARC LENGTH", str(ArcLengthTable(p, config::kMissileArcSamples).totalLength()));
    out.row("GREEN = B'(t)   CYAN = de Casteljau", "");
}

}  // namespace

void draw(const Game& game) {
    switch (game.tool().weapon) {  // switch views with keys 1, 2, 3
        case WeaponType::Laser: bresenhamView(game); break;
        case WeaponType::Shield: midpointView(game); break;
        case WeaponType::Missile: bezierView(game); break;
    }
    gfx::text(kPanelX, kPanelY + kPanelH + 8.0f, 9.0f, "ALGORITHM X-RAY  -  1 / 2 / 3 SWITCHES VIEW",
              palette::kCore);
}

}  // namespace xray
}  // namespace raster
