// BonusScreens.cpp - mode select, the coin-drop bonus round and the shop.

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "graphics/RasterAlgorithms.h"
#include "graphics/Renderer.h"
#include "ui/Screens.h"

namespace raster {
namespace ui {

namespace {

constexpr float kCentre = config::kWorldWidth * 0.5f;
constexpr float kTau = 6.2831853f;

// ----------------------------------------------------------------- helpers

// Largest height <= `height` (but >= `minimum`) at which `value` fits `maxWidth`.
float fitHeight(const std::string& value, float height, float maxWidth, float minimum = 9.0f) {
    const float w = gfx::textWidth(value, height);
    if (w <= maxWidth || w <= 0.0f) return height;
    return std::max(minimum, height * maxWidth / w);
}

void fitText(float x, float y, float height, float maxWidth, const std::string& value,
             const Color& color, gfx::Align align = gfx::Align::Left) {
    gfx::text(x, y, fitHeight(value, height, maxWidth), value, color, align);
}

void fitGlowText(float x, float y, float height, float maxWidth, const std::string& value,
                 const Color& color, gfx::Align align = gfx::Align::Center) {
    gfx::glowText(x, y, fitHeight(value, height, maxWidth), value, color, align);
}

std::string upper(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

Color withBrightness(const Color& c, float k) {
    return mix(c, palette::kWhite, clampf(k, 0.0f, 1.0f));
}

// Algorithm-built primitives, drawn as glowing points.
void rasterLine(const Vec2& a, const Vec2& b, const Color& color, float size = 2.6f) {
    gfx::glowPoints(bresenhamLine(static_cast<int>(std::lround(a.x)), static_cast<int>(std::lround(a.y)),
                                  static_cast<int>(std::lround(b.x)), static_cast<int>(std::lround(b.y))),
                    color, size);
}

void rasterCircle(const Vec2& c, float radius, const Color& color, float size = 2.6f) {
    gfx::glowPoints(midpointCircle(static_cast<int>(std::lround(c.x)), static_cast<int>(std::lround(c.y)),
                                   static_cast<int>(std::lround(radius))),
                    color, size);
}

// A rotating partial ring (dashes) built from the midpoint circle.
void rasterArcs(const Vec2& c, float radius, float spin, int dashes, const Color& color, float size) {
    std::vector<Point> arc;
    const auto ring = midpointCircle(static_cast<int>(std::lround(c.x)), static_cast<int>(std::lround(c.y)),
                                     static_cast<int>(std::lround(radius)));
    const float span = 360.0f / static_cast<float>(dashes);
    for (const Point& p : ring) {
        const float a = angleDegrees(toVec2(p) - c) + spin;
        if (std::fmod(a + 3600.0f, span) < span * 0.55f) arc.push_back(p);
    }
    gfx::glowPoints(arc, color, size);
}

void rasterCurve(const std::array<Vec2, 4>& p, const Color& color, float size = 2.8f) {
    gfx::points(generateBezierCurve(p, 60), color, size);
}

Vec2 offset(const Vec2& c, float dx, float dy) { return {c.x + dx, c.y + dy}; }

// ------------------------------------------------------------- mode icons

void modeIcon(int index, const Vec2& c, float t, const Color& color) {
    gfx::radialGlow(c, 62.0f, color.withAlpha(0.20f));
    switch (index) {
        case 0: {  // CAMPAIGN: a ring being cut by a laser, a path of waves
            rasterCircle(c, 38.0f, color);
            rasterArcs(c, 28.0f, t * 60.0f, 6, color.withAlpha(0.8f), 2.2f);
            const float k = std::fmod(t * 0.7f, 1.0f);
            rasterLine(offset(c, -44.0f, -30.0f), offset(c, -44.0f + 88.0f * k, -30.0f + 60.0f * k),
                       palette::kText, 2.4f);
            gfx::radialGlow(offset(c, -44.0f + 88.0f * k, -30.0f + 60.0f * k), 12.0f, palette::kText);
            break;
        }
        case 1: {  // ENDLESS: a lemniscate made of two Bezier curves
            const std::array<Vec2, 4> a = {offset(c, 0, 0), offset(c, 30, 46), offset(c, 66, 30),
                                           offset(c, 66, 0)};
            const std::array<Vec2, 4> b = {offset(c, 66, 0), offset(c, 66, -30), offset(c, 30, -46),
                                           offset(c, 0, 0)};
            const std::array<Vec2, 4> d = {offset(c, 0, 0), offset(c, -30, 46), offset(c, -66, 30),
                                           offset(c, -66, 0)};
            const std::array<Vec2, 4> e = {offset(c, -66, 0), offset(c, -66, -30), offset(c, -30, -46),
                                           offset(c, 0, 0)};
            for (const auto* seg : {&a, &b, &d, &e}) rasterCurve(*seg, color);
            const float k = std::fmod(t * 0.45f, 1.0f);
            const float s = k * 4.0f;
            const int which = static_cast<int>(s) % 4;
            const std::array<Vec2, 4>* order[4] = {&a, &b, &e, &d};
            const auto& q = *order[which];
            const Vec2 head = evaluateBezier(q[0], q[1], q[2], q[3], s - std::floor(s));
            gfx::radialGlow(head, 16.0f, palette::kText);
            break;
        }
        case 2: {  // BOSS RUSH: four concentric rings, spiky crown
            for (int i = 0; i < 4; ++i) {
                const float pulse = 3.0f * std::sin(t * 4.0f - static_cast<float>(i));
                rasterCircle(c, 12.0f + 11.0f * static_cast<float>(i) + (i == 3 ? pulse : 0.0f),
                             withBrightness(color, i == 0 ? 0.5f : 0.0f).withAlpha(1.0f - 0.18f * static_cast<float>(i)),
                             2.4f);
            }
            for (int i = 0; i < 8; ++i) {
                const float ang = kTau * static_cast<float>(i) / 8.0f + t * 0.8f;
                const Vec2 dir{std::cos(ang), std::sin(ang)};
                rasterLine(offset(c, dir.x * 46.0f, dir.y * 46.0f), offset(c, dir.x * 58.0f, dir.y * 58.0f),
                           color, 2.4f);
            }
            break;
        }
        default: {  // HARDCORE: cracked ring and a lightning bolt
            rasterArcs(c, 40.0f, t * 90.0f, 3, color, 2.6f);
            rasterCircle(c, 26.0f, color.withAlpha(0.6f), 2.2f);
            const std::array<Vec2, 5> bolt = {offset(c, 8, 38), offset(c, -14, 4), offset(c, 6, 4),
                                              offset(c, -10, -38), offset(c, 22, -2)};
            for (size_t i = 1; i < bolt.size(); ++i) {
                rasterLine(bolt[i - 1], bolt[i], withBrightness(color, 0.55f), 2.6f);
            }
            break;
        }
    }
}

// ----------------------------------------------------------- upgrade icons

void upgradeIcon(UpgradeKind kind, const Vec2& c, float t, const Color& color) {
    const Color hot = withBrightness(color, 0.5f);
    switch (kind) {
        case UpgradeKind::Cannon: {
            rasterCircle(offset(c, 0, -20), 12.0f, color);
            rasterLine(offset(c, -4, -10), offset(c, -4, 28), color);
            rasterLine(offset(c, 4, -10), offset(c, 4, 28), color);
            const float k = std::fmod(t * 1.4f, 1.0f);
            gfx::radialGlow(offset(c, 0, 28 + 16 * k), 8.0f, hot.withAlpha(1.0f - k));
            rasterLine(offset(c, -26, -34), offset(c, 26, -34), color.withAlpha(0.6f), 2.0f);
            break;
        }
        case UpgradeKind::Laser: {
            rasterLine(offset(c, -34, -26), offset(c, 34, 26), color);
            rasterLine(offset(c, -34, -20), offset(c, 34, 32), color.withAlpha(0.45f), 2.0f);
            rasterCircle(offset(c, -34, -26), 6.0f, hot, 2.2f);
            const float k = std::fmod(t * 0.9f, 1.0f);
            gfx::radialGlow({c.x - 34 + 68 * k, c.y - 26 + 52 * k}, 12.0f, palette::kText);
            rasterCircle(offset(c, 34, 26), 8.0f + 3.0f * std::sin(t * 6.0f), hot, 2.2f);
            break;
        }
        case UpgradeKind::Shield: {
            rasterCircle(c, 32.0f, color);
            rasterArcs(c, 24.0f, t * 70.0f, 4, hot, 2.4f);
            rasterCircle(c, 14.0f + 2.0f * std::sin(t * 4.0f), color.withAlpha(0.6f), 2.0f);
            break;
        }
        case UpgradeKind::Missile: {
            const std::array<Vec2, 4> p = {offset(c, -38, -26), offset(c, -10, 50), offset(c, 10, -50),
                                           offset(c, 38, 26)};
            rasterCurve(p, color);
            const float k = std::fmod(t * 0.7f, 1.0f);
            gfx::radialGlow(evaluateBezier(p[0], p[1], p[2], p[3], k), 16.0f, palette::kText);
            for (const Vec2& q : {p[0], p[3]}) rasterCircle(q, 4.0f, hot, 2.0f);
            break;
        }
        case UpgradeKind::Ship: {
            const Vec2 nose = offset(c, 0, 34);
            const Vec2 left = offset(c, -26, -26);
            const Vec2 right = offset(c, 26, -26);
            const Vec2 tail = offset(c, 0, -14);
            rasterLine(nose, left, color);
            rasterLine(nose, right, color);
            rasterLine(left, tail, color);
            rasterLine(right, tail, color);
            const float flame = 8.0f + 6.0f * std::sin(t * 18.0f);
            rasterLine(offset(c, 0, -16), offset(c, 0, -16 - flame), hot, 2.4f);
            break;
        }
        case UpgradeKind::Energy: {
            const std::array<Vec2, 5> bolt = {offset(c, 10, 38), offset(c, -14, 2), offset(c, 6, 2),
                                              offset(c, -10, -38), offset(c, 18, -8)};
            for (size_t i = 1; i < bolt.size(); ++i) rasterLine(bolt[i - 1], bolt[i], color);
            rasterCircle(c, 34.0f + 2.0f * std::sin(t * 5.0f), color.withAlpha(0.45f), 2.0f);
            break;
        }
        case UpgradeKind::Core: {
            gfx::radialGlow(c, 36.0f, color.withAlpha(0.5f));
            rasterCircle(c, 10.0f, hot);
            rasterCircle(c, 22.0f + 2.0f * std::sin(t * 4.0f), color, 2.4f);
            rasterArcs(c, 33.0f, -t * 60.0f, 6, color.withAlpha(0.8f), 2.2f);
            break;
        }
        case UpgradeKind::Coin: {
            rasterCircle(c, 30.0f, color);
            rasterCircle(c, 22.0f, color.withAlpha(0.55f), 2.0f);
            gfx::glowText(c.x, c.y - 9.0f, 22.0f, "C", hot, gfx::Align::Center, 2.4f);
            const float k = std::fmod(t * 0.8f, 1.0f);
            gfx::radialGlow({c.x - 30 + 60 * k, c.y + 30 - 60 * k}, 8.0f, palette::kText.withAlpha(0.7f));
            break;
        }
    }
}

Color rarityColor(Rarity r) {
    switch (r) {
        case Rarity::Common: return palette::kTextDim;
        case Rarity::Rare: return palette::kLaser;
        case Rarity::Epic: return palette::kShield;
        case Rarity::Legendary: return palette::kMissile;
    }
    return palette::kTextDim;
}

std::string ratioString(int banked, int start) {
    if (start <= 0) return "x0.0";
    char buffer[24];
    std::snprintf(buffer, sizeof(buffer), "x%.1f",
                  static_cast<double>(banked) / static_cast<double>(start));
    return buffer;
}

std::string multiplierLabel(int halves) {
    return std::string("x") + std::to_string(halves / 2) + (halves % 2 ? ".5" : "");
}

}  // namespace

// ===================================================================== modes

void drawModeSelect(const Game& game) {
    const float t = game.uiTime();
    gfx::glowText(kCentre, 628.0f, 30.0f, "CHOOSE A MODE", palette::kText, gfx::Align::Center, 3.2f);
    gfx::text(kCentre, 598.0f, 11.0f, "PICK HOW YOU WANT TO DEFEND THE CORE", palette::kTextDim,
              gfx::Align::Center);

    struct Info {
        const char* title;
        const char* lines[4];
        Color color;
    };
    const std::array<Info, 4> infos = {{
        {"CAMPAIGN", {"6 waves, then", "the OVERMIND", "", ""}, palette::kLaser},
        {"ENDLESS", {"No last wave", "Tougher every lap", "Boss every 6th wave", ""}, palette::kCore},
        {"BOSS RUSH", {"4 bosses in a row", "Start with 120 coins", "", ""}, palette::kMissile},
        {"HARDCORE", {"1 ship, faster", "enemies", "Double coins", ""}, palette::kEnemy},
    }};

    const auto buttons = buttonsFor(GameState::ModeSelect);
    for (int i = 0; i < 4 && i < static_cast<int>(buttons.size()); ++i) {
        const Rect& r = buttons[static_cast<size_t>(i)].rect;
        const Info& info = infos[static_cast<size_t>(i)];
        const bool selected = i == game.selectedButton();
        const Color accent = selected ? info.color : mix(info.color, palette::kShield, 0.5f);
        const float cx = r.x + r.w * 0.5f;

        gfx::panel(r.x, r.y, r.w, r.h, accent, selected ? 1.0f : 0.72f);
        if (selected) {
            gfx::radialGlow({cx, r.y + r.h * 0.5f}, 210.0f, info.color.withAlpha(0.16f));
            gfx::setAdditive(true);
            gfx::strokeRect(r.x - 3.0f, r.y - 3.0f, r.w + 6.0f, r.h + 6.0f,
                            info.color.withAlpha(0.45f + 0.25f * std::sin(t * 6.0f)), 2.0f);
            gfx::setAdditive(false);
        }
        gfx::text(r.x + 14.0f, r.y + r.h - 28.0f, 10.0f, "[" + std::to_string(i + 1) + "]",
                  palette::kTextDim);
        fitGlowText(cx, r.y + r.h - 60.0f, 22.0f, r.w - 28.0f, info.title,
                    selected ? palette::kText : withBrightness(accent, 0.3f));
        modeIcon(i, {cx, r.y + 202.0f}, t, selected ? info.color : accent);
        gfx::line({r.x + 24.0f, r.y + 118.0f}, {r.x + r.w - 24.0f, r.y + 118.0f},
                  accent.withAlpha(0.5f), 1.0f);
        float y = r.y + 92.0f;
        for (const char* line : info.lines) {
            if (line[0] == '\0') continue;
            fitText(cx, y, 11.0f, r.w - 28.0f, line, selected ? palette::kText : palette::kTextDim,
                    gfx::Align::Center);
            y -= 24.0f;
        }
    }
    if (buttons.size() > 4) {
        drawButton(game, buttons[4], 4, buttons[4].label);
    }
    gfx::text(kCentre, 40.0f, 9.0f, "1-4 PICK    ARROWS + ENTER SELECT    ESC BACK", palette::kTextDim,
              gfx::Align::Center);
}

// ================================================================= coin drop

namespace {

Color gateColor(const Gate& gate) {
    switch (gate.op) {
        case GateOp::Multiply: return palette::kLaser;
        case GateOp::Add: return palette::kCore;
        case GateOp::Remove: return palette::kEnemy;
        case GateOp::Halve: return palette::kDiver;
    }
    return palette::kLaser;
}

std::string gateLabel(const Gate& gate) {
    switch (gate.op) {
        case GateOp::Multiply: return "x" + std::to_string(gate.amount);
        case GateOp::Add: return "+" + std::to_string(gate.remaining);
        case GateOp::Remove: return "-" + std::to_string(gate.remaining);
        case GateOp::Halve: return "HALF";
    }
    return "";
}

Color binColor(int halves) {
    if (halves < 2) return palette::kEnemy;
    if (halves == 2) return palette::kTextDim;
    if (halves <= 4) return palette::kCore;
    if (halves <= 6) return palette::kLaser;
    return palette::kMissile;
}

void drawCup(const CoinBoard& board, float t) {
    const float x = board.cupX();
    const float y = CoinBoard::kCupY;
    const Color color = palette::kLaser;
    // Aim guide.
    gfx::setAdditive(true);
    for (int i = 0; i < 14; ++i) {
        const float yy = y - 12.0f - static_cast<float>(i) * 22.0f - std::fmod(t * 40.0f, 22.0f);
        if (yy < CoinBoard::kBinTop + 20.0f) break;
        gfx::fillRect(x - 1.0f, yy, 2.0f, 8.0f, color.withAlpha(0.10f));
    }
    gfx::setAdditive(false);
    // Open cup: wide mouth on top, narrow spout pointing down.
    const std::vector<Vec2> body = {{x - 36.0f, y + 44.0f}, {x + 36.0f, y + 44.0f}, {x + 12.0f, y + 6.0f},
                                    {x - 12.0f, y + 6.0f}};
    gfx::fillPolygon(body, palette::kPanel.withAlpha(0.95f));
    gfx::glowPolygon(body, color, 2.0f);
    gfx::line({x - 12.0f, y + 6.0f}, {x - 12.0f, y - 6.0f}, color, 2.0f);
    gfx::line({x + 12.0f, y + 6.0f}, {x + 12.0f, y - 6.0f}, color, 2.0f);
    const int inCup = board.coinsInCup();
    if (inCup > 0) {
        gfx::fillRect(x - 28.0f, y + 26.0f, 56.0f, 8.0f, palette::kLaser.withAlpha(0.35f));
    }
    gfx::glowText(x, y + 54.0f, 15.0f, std::to_string(inCup), palette::kText, gfx::Align::Center, 2.0f);
}

void drawResult(const Game& game) {
    const CoinBoard& board = game.board();
    const float k = clampf(game.stateTime() * 2.0f, 0.0f, 1.0f);
    const float cx = kCentre;
    const bool win = board.banked() >= board.startCoins();
    const Color accent = win ? palette::kCore : palette::kEnemy;
    gfx::fillRect(kCentre - 220.0f, 270.0f, 440.0f, 190.0f, palette::kBackground.withAlpha(0.75f * k));
    gfx::panel(cx - 210.0f, 280.0f, 420.0f, 170.0f, accent, k);
    gfx::glowText(cx, 392.0f, 36.0f, "+" + std::to_string(board.banked()) + " COINS",
                  accent.withAlpha(k), gfx::Align::Center, 3.2f);
    gfx::text(cx, 358.0f, 14.0f,
              ratioString(board.banked(), board.startCoins()) + " OF " + std::to_string(board.startCoins()),
              palette::kText.withAlpha(k), gfx::Align::Center);
    const float blink = 0.55f + 0.45f * std::sin(game.uiTime() * 6.0f);
    fitText(cx, 308.0f, 12.0f, 390.0f, "CLICK OR PRESS SPACE FOR THE SHOP",
            palette::kLaser.withAlpha(k * blink), gfx::Align::Center);
}

}  // namespace

void drawCoinDrop(const Game& game) {
    const CoinBoard& board = game.board();
    const float t = game.uiTime();
    constexpr float kLeft = CoinBoard::kLeft;
    constexpr float kRight = CoinBoard::kRight;
    constexpr float kWidth = kRight - kLeft;

    // Board backdrop.
    gfx::panel(kLeft - 8.0f, CoinBoard::kBinBottom - 16.0f, kWidth + 16.0f,
               config::kWorldHeight - 24.0f - (CoinBoard::kBinBottom - 16.0f), palette::kShield, 0.55f);
    gfx::line({kLeft, CoinBoard::kBinBottom}, {kLeft, 690.0f}, palette::kShield.withAlpha(0.5f), 2.0f);
    gfx::line({kRight, CoinBoard::kBinBottom}, {kRight, 690.0f}, palette::kShield.withAlpha(0.5f), 2.0f);

    // Pegs.
    {
        gfx::setAdditive(true);
        gfx::points(board.pegs(), palette::kShield.withAlpha(0.45f), CoinBoard::kPegRadius * 2.6f);
        gfx::setAdditive(false);
        gfx::points(board.pegs(), withBrightness(palette::kShield, 0.45f), CoinBoard::kPegRadius * 1.5f);
    }

    // Bins.
    const float binWidth = kWidth / static_cast<float>(CoinBoard::kBins);
    const auto& bins = board.bins();
    for (size_t i = 0; i < bins.size(); ++i) {
        const Bin& bin = bins[i];
        const float x = kLeft + static_cast<float>(i) * binWidth;
        const Color c = binColor(bin.halves);
        const float f = clampf(bin.flash, 0.0f, 1.0f);
        const float h = CoinBoard::kBinTop - CoinBoard::kBinBottom;
        gfx::gradientRect(x + 2.0f, CoinBoard::kBinBottom, binWidth - 4.0f, h,
                          c.withAlpha(0.28f + 0.5f * f), c.withAlpha(0.06f + 0.25f * f));
        gfx::strokeRect(x + 2.0f, CoinBoard::kBinBottom, binWidth - 4.0f, h, withBrightness(c, f * 0.7f), 2.0f);
        if (f > 0.02f) gfx::radialGlow({x + binWidth * 0.5f, CoinBoard::kBinTop}, 60.0f, c.withAlpha(0.5f * f));
        gfx::glowText(x + binWidth * 0.5f, CoinBoard::kBinBottom + h * 0.5f - 5.0f, 17.0f,
                      multiplierLabel(bin.halves), withBrightness(c, 0.35f + 0.5f * f),
                      gfx::Align::Center, 2.0f);
        gfx::text(x + binWidth * 0.5f, CoinBoard::kBinBottom - 14.0f, 10.0f, std::to_string(bin.coins),
                  palette::kTextDim, gfx::Align::Center);
    }

    // Gate rows.
    for (const GateRow& row : board.rows()) {
        for (int i = 0; i < 3; ++i) {
            const Gate& gate = row.gates[static_cast<size_t>(i)];
            const float x = board.gateLeft(row, i);
            const float y = row.y - 15.0f;
            const bool spent = gate.spent();
            const float f = clampf(gate.flash, 0.0f, 1.0f);
            const Color c = gateColor(gate);
            const float alpha = spent ? 0.18f : 1.0f;
            gfx::fillRect(x, y, CoinBoard::kGateWidth, 30.0f,
                          mix(palette::kPanel, c, 0.22f + 0.5f * f).withAlpha(spent ? 0.35f : 0.92f));
            gfx::strokeRect(x, y, CoinBoard::kGateWidth, 30.0f, withBrightness(c, f * 0.6f).withAlpha(alpha), 2.0f);
            if (!spent) {
                gfx::setAdditive(true);
                gfx::fillRect(x, y, CoinBoard::kGateWidth, 30.0f, c.withAlpha(0.08f + 0.35f * f));
                gfx::setAdditive(false);
                gfx::glowText(x + CoinBoard::kGateWidth * 0.5f, y + 8.0f, 16.0f, gateLabel(gate),
                              withBrightness(c, 0.4f + 0.5f * f), gfx::Align::Center, 2.0f);
            }
        }
    }

    // Coins: batched, bigger for stacked values.
    {
        std::vector<Vec2> small;
        std::vector<Vec2> medium;
        std::vector<Vec2> large;
        for (const Coin& coin : board.coins()) {
            (coin.value <= 1 ? small : coin.value < 6 ? medium : large).push_back(coin.position);
        }
        const Color coinColor = mix(palette::kLaser, palette::kWhite, 0.55f);
        gfx::setAdditive(true);
        gfx::points(small, palette::kLaser.withAlpha(0.35f), 17.0f);
        gfx::points(medium, palette::kCore.withAlpha(0.35f), 22.0f);
        gfx::points(large, palette::kMissile.withAlpha(0.4f), 28.0f);
        gfx::setAdditive(false);
        gfx::points(small, coinColor, 11.0f);
        gfx::points(medium, mix(palette::kCore, palette::kWhite, 0.4f), 15.0f);
        gfx::points(large, mix(palette::kMissile, palette::kWhite, 0.5f), 19.0f);
        gfx::points(small, palette::kWhite, 4.0f);
        gfx::points(medium, palette::kWhite, 6.0f);
        gfx::points(large, palette::kWhite, 8.0f);
    }

    if (!board.finished()) drawCup(board, t);

    // ---- left panel
    gfx::panel(24.0f, 200.0f, 292.0f, 440.0f, palette::kLaser);
    gfx::glowText(170.0f, 596.0f, 26.0f, "COIN DROP", palette::kText, gfx::Align::Center, 3.0f);
    gfx::text(170.0f, 566.0f, 13.0f, "WAVE " + std::to_string(game.world().waves.wave()),
              palette::kLaser, gfx::Align::Center);
    gfx::line({44.0f, 546.0f}, {296.0f, 546.0f}, palette::kShield.withAlpha(0.4f), 1.0f);
    gfx::text(44.0f, 518.0f, 10.0f, "STARTED WITH", palette::kTextDim);
    gfx::glowText(44.0f, 480.0f, 30.0f, std::to_string(board.startCoins()), palette::kText,
                  gfx::Align::Left, 2.4f);
    gfx::text(44.0f, 440.0f, 10.0f, "IN THE CUP", palette::kTextDim);
    gfx::glowText(44.0f, 402.0f, 30.0f, std::to_string(board.coinsInCup()), palette::kLaser,
                  gfx::Align::Left, 2.4f);
    gfx::line({44.0f, 372.0f}, {296.0f, 372.0f}, palette::kShield.withAlpha(0.4f), 1.0f);
    const char* tips[4] = {"MOVE THE MOUSE TO AIM", "HOLD CLICK OR SPACE", "TO POUR",
                           "GREEN GATES ADD, RED GATES STEAL"};
    const Color tipColors[4] = {palette::kText, palette::kText, palette::kText, palette::kTextDim};
    for (int i = 0; i < 4; ++i) {
        fitText(44.0f, 342.0f - 28.0f * static_cast<float>(i), 11.0f, 252.0f, tips[i], tipColors[i]);
    }
    fitText(44.0f, 226.0f, 10.0f, 252.0f, "RED GATES: -N, HALF", palette::kEnemy);

    // ---- right panel
    gfx::panel(964.0f, 200.0f, 292.0f, 440.0f, palette::kCore);
    gfx::text(1110.0f, 596.0f, 11.0f, "BANKED", palette::kTextDim, gfx::Align::Center);
    const int banked = board.banked();
    fitGlowText(1110.0f, 540.0f, 52.0f, 250.0f, std::to_string(banked), palette::kText);
    const bool up = banked >= board.startCoins();
    gfx::glowText(1110.0f, 482.0f, 30.0f, ratioString(banked, board.startCoins()),
                  up ? palette::kCore : palette::kEnemy, gfx::Align::Center, 2.6f);
    gfx::text(1110.0f, 456.0f, 10.0f, "OF " + std::to_string(board.startCoins()) + " STARTED", palette::kTextDim,
              gfx::Align::Center);
    gfx::line({984.0f, 424.0f}, {1236.0f, 424.0f}, palette::kShield.withAlpha(0.4f), 1.0f);
    gfx::text(1110.0f, 396.0f, 10.0f, "BANK", palette::kTextDim, gfx::Align::Center);
    fitGlowText(1110.0f, 356.0f, 30.0f, 250.0f, std::to_string(game.world().bank), palette::kLaser);
    gfx::text(1110.0f, 330.0f, 10.0f, "COINS TO SPEND", palette::kTextDim, gfx::Align::Center);

    if (board.finished()) drawResult(game);
}

// ======================================================================= shop

namespace {

void drawPips(float cx, float y, int level, int maxLevel, const Color& color) {
    const float size = 12.0f;
    const float gap = 6.0f;
    const float total = static_cast<float>(maxLevel) * size + static_cast<float>(maxLevel - 1) * gap;
    float x = cx - total * 0.5f;
    for (int i = 0; i < maxLevel; ++i) {
        if (i < level) {
            gfx::fillRect(x, y, size, size, color);
        } else {
            gfx::strokeRect(x, y, size, size, color.withAlpha(0.5f), 1.5f);
        }
        x += size + gap;
    }
}

void drawOffer(const Game& game, int index, const Rect& r) {
    const auto& offers = game.shop().offers();
    if (index >= static_cast<int>(offers.size())) {
        gfx::panel(r.x, r.y, r.w, r.h, palette::kTextDim, 0.25f);
        gfx::text(r.x + r.w * 0.5f, r.y + r.h * 0.5f, 12.0f, "EMPTY", palette::kTextDim.withAlpha(0.6f),
                  gfx::Align::Center);
        return;
    }
    const Offer& offer = offers[static_cast<size_t>(index)];
    const UpgradeInfo& info = infoFor(offer.id);
    const Upgrades& owned = game.world().upgrades;
    const float t = game.uiTime();
    const bool selected = index == game.selectedButton();
    const bool legendary = info.rarity == Rarity::Legendary;
    const Color rc = rarityColor(info.rarity);
    const float cx = r.x + r.w * 0.5f;
    const int price = priceOf(info.rarity);
    const bool affordable = game.world().bank >= price;
    const float dim = offer.sold ? 0.35f : 1.0f;

    // Legendary backdrop: rotating rays behind the icon.
    const Vec2 iconCentre{cx, r.y + r.h - 34.0f - 56.0f};
    gfx::panel(r.x, r.y, r.w, r.h, rc, (selected ? 1.0f : 0.78f) * (offer.sold ? 0.5f : 1.0f));
    if (!offer.sold) {
        const float glowAlpha = info.rarity == Rarity::Common ? 0.07f : 0.14f;
        gfx::radialGlow(iconCentre, 120.0f, rc.withAlpha(glowAlpha + (selected ? 0.08f : 0.0f)));
    }
    if (legendary && !offer.sold) {
        gfx::setAdditive(true);
        for (int i = 0; i < 12; ++i) {
            const float a = kTau * static_cast<float>(i) / 12.0f + t * 0.6f;
            const Vec2 d{std::cos(a), std::sin(a)};
            const Vec2 p0 = offset(iconCentre, d.x * 22.0f, d.y * 22.0f);
            // Clip rays to the card by limiting their length.
            float len = 96.0f;
            const float maxX = d.x > 0 ? (r.x + r.w - 6.0f - iconCentre.x) / d.x
                                       : (d.x < 0 ? (r.x + 6.0f - iconCentre.x) / d.x : 1e9f);
            const float maxY = d.y > 0 ? (r.y + r.h - 40.0f - iconCentre.y) / d.y
                                       : (d.y < 0 ? (r.y + 190.0f - iconCentre.y) / d.y : 1e9f);
            len = std::min({len, maxX, maxY});
            if (len < 30.0f) continue;
            gfx::line(p0, offset(iconCentre, d.x * len, d.y * len), rc.withAlpha(i % 2 ? 0.10f : 0.2f),
                      i % 2 ? 2.0f : 4.0f);
        }
        gfx::setAdditive(false);
    }

    // Rarity banner.
    gfx::fillRect(r.x + 2.0f, r.y + r.h - 34.0f, r.w - 4.0f, 32.0f,
                  rc.withAlpha((legendary ? 0.38f : 0.26f) * dim));
    gfx::text(r.x + 14.0f, r.y + r.h - 24.0f, 13.0f, upper(rarityName(info.rarity)),
              withBrightness(rc, 0.35f).withAlpha(dim));
    gfx::text(r.x + r.w - 14.0f, r.y + r.h - 24.0f, 12.0f, "[" + std::to_string(index + 1) + "]",
              palette::kText.withAlpha(dim), gfx::Align::Right);

    // Icon.
    if (!offer.sold) {
        const float bob = selected ? 3.0f * std::sin(t * 4.0f) : 0.0f;
        upgradeIcon(info.kind, offset(iconCentre, 0.0f, bob), t, rc);
    } else {
        upgradeIcon(info.kind, iconCentre, 0.0f, rc.withAlpha(0.25f));
    }

    // Texts.
    const Color nameColor = offer.sold ? palette::kTextDim : palette::kText;
    fitGlowText(cx, r.y + 190.0f, 17.0f, 230.0f, info.name, nameColor);
    fitText(cx, r.y + 162.0f, 11.0f, 230.0f, info.line1, palette::kText.withAlpha(offer.sold ? 0.4f : 0.9f),
            gfx::Align::Center);
    fitText(cx, r.y + 140.0f, 11.0f, 230.0f, info.line2, palette::kTextDim, gfx::Align::Center);

    const int level = owned.level(info.id);
    if (info.maxLevel > 0) {
        drawPips(cx, r.y + 100.0f, level, info.maxLevel, rc.withAlpha(dim));
        gfx::text(cx, r.y + 84.0f, 9.0f,
                  "LEVEL " + std::to_string(level) + " / " + std::to_string(info.maxLevel),
                  palette::kTextDim, gfx::Align::Center);
    } else {
        gfx::text(cx, r.y + 98.0f, 10.0f, level > 0 ? "OWNED x" + std::to_string(level) : "NEW",
                  palette::kTextDim, gfx::Align::Center);
    }

    gfx::line({r.x + 20.0f, r.y + 68.0f}, {r.x + r.w - 20.0f, r.y + 68.0f}, rc.withAlpha(0.4f), 1.0f);
    const Color priceColor = affordable ? palette::kCore : palette::kEnemy;
    gfx::glowText(cx, r.y + 32.0f, 20.0f, std::to_string(price) + " COINS",
                  offer.sold ? palette::kTextDim : priceColor, gfx::Align::Center, 2.0f);

    // Borders.
    if (!offer.sold) {
        if (legendary) {
            const float pulse = 0.55f + 0.45f * std::sin(t * 5.0f);
            gfx::setAdditive(true);
            gfx::strokeRect(r.x + 1.0f, r.y + 1.0f, r.w - 2.0f, r.h - 2.0f, rc.withAlpha(0.5f + 0.4f * pulse), 3.0f);
            gfx::strokeRect(r.x - 3.0f, r.y - 3.0f, r.w + 6.0f, r.h + 6.0f, rc.withAlpha(0.25f * pulse), 2.0f);
            gfx::setAdditive(false);
            // Light spots running around the perimeter.
            const float perimeter = 2.0f * (r.w + r.h);
            for (int i = 0; i < 4; ++i) {
                float d = std::fmod(t * 160.0f + static_cast<float>(i) * perimeter * 0.25f, perimeter);
                Vec2 p;
                if (d < r.w) p = {r.x + d, r.y};
                else if ((d -= r.w) < r.h) p = {r.x + r.w, r.y + d};
                else if ((d -= r.h) < r.w) p = {r.x + r.w - d, r.y + r.h};
                else p = {r.x, r.y + r.h - (d - r.w)};
                gfx::radialGlow(p, 18.0f, palette::kWhite.withAlpha(0.7f));
            }
            // Sparkles.
            for (int i = 0; i < 9; ++i) {
                const float k = static_cast<float>(i);
                const float life = std::fmod(t * 0.7f + k * 0.37f, 1.0f);
                const float sx = r.x + 16.0f + std::fmod(k * 61.0f + 17.0f, r.w - 32.0f);
                const float sy = r.y + 78.0f + std::fmod(k * 83.0f + 11.0f, r.h - 130.0f);
                const float a = std::sin(life * 3.1416f);
                const float s = 3.0f + 4.0f * a;
                gfx::setAdditive(true);
                gfx::line({sx - s, sy}, {sx + s, sy}, palette::kWhite.withAlpha(0.8f * a), 1.5f);
                gfx::line({sx, sy - s}, {sx, sy + s}, palette::kWhite.withAlpha(0.8f * a), 1.5f);
                gfx::setAdditive(false);
            }
        } else if (info.rarity == Rarity::Epic) {
            gfx::setAdditive(true);
            gfx::strokeRect(r.x + 1.0f, r.y + 1.0f, r.w - 2.0f, r.h - 2.0f,
                            rc.withAlpha(0.45f + 0.2f * std::sin(t * 3.0f)), 2.0f);
            gfx::setAdditive(false);
        } else if (info.rarity == Rarity::Rare) {
            gfx::strokeRect(r.x + 1.0f, r.y + 1.0f, r.w - 2.0f, r.h - 2.0f, rc.withAlpha(0.45f), 1.5f);
        }
    }
    if (selected && !offer.sold) {
        gfx::radialGlow({cx, r.y + r.h * 0.5f}, 210.0f, rc.withAlpha(0.14f));
        gfx::setAdditive(true);
        gfx::strokeRect(r.x - 4.0f, r.y - 4.0f, r.w + 8.0f, r.h + 8.0f,
                        palette::kWhite.withAlpha(0.45f + 0.25f * std::sin(t * 7.0f)), 2.0f);
        gfx::setAdditive(false);
    } else if (selected) {
        gfx::strokeRect(r.x - 3.0f, r.y - 3.0f, r.w + 6.0f, r.h + 6.0f, palette::kTextDim, 2.0f);
    }

    if (offer.sold) {
        gfx::fillRect(r.x + 2.0f, r.y + 2.0f, r.w - 4.0f, r.h - 4.0f, palette::kBackground.withAlpha(0.55f));
        gfx::fillRect(r.x + 2.0f, r.y + r.h * 0.5f - 30.0f, r.w - 4.0f, 60.0f, palette::kBackground.withAlpha(0.8f));
        gfx::glowText(cx, r.y + r.h * 0.5f - 12.0f, 30.0f, "SOLD", palette::kTextDim, gfx::Align::Center, 3.0f);
    }
}

void drawOwned(const Game& game) {
    const Upgrades& owned = game.world().upgrades;
    std::vector<std::string> entries;
    for (int i = 0; i < kUpgradeCount; ++i) {
        const UpgradeId id = static_cast<UpgradeId>(i);
        const int level = owned.level(id);
        if (level <= 0) continue;
        entries.push_back(std::string(infoFor(id).name) + (level > 1 ? " x" + std::to_string(level) : ""));
    }
    constexpr float kMaxWidth = 1120.0f;
    constexpr float kHeight = 10.0f;
    gfx::text(kCentre, 112.0f, 10.0f, "OWNED UPGRADES", palette::kLaser, gfx::Align::Center);
    if (entries.empty()) {
        gfx::text(kCentre, 92.0f, kHeight, "NONE YET", palette::kTextDim, gfx::Align::Center);
        return;
    }
    // Greedy wrap into at most two lines; shrink slightly when it still overflows.
    const std::string gap = "   ";
    std::array<std::string, 2> lines;
    size_t line = 0;
    for (const std::string& e : entries) {
        const std::string joined = lines[line].empty() ? e : lines[line] + gap + e;
        if (gfx::textWidth(joined, kHeight) > kMaxWidth && !lines[line].empty() && line == 0) {
            line = 1;
            lines[line] = e;
        } else {
            lines[line] = joined;
        }
    }
    float h = kHeight;
    for (const std::string& l : lines) h = std::min(h, fitHeight(l, kHeight, kMaxWidth));
    gfx::text(kCentre, 92.0f, h, lines[0], palette::kText, gfx::Align::Center);
    if (!lines[1].empty()) gfx::text(kCentre, 74.0f, h, lines[1], palette::kText, gfx::Align::Center);
}

}  // namespace

void drawShop(const Game& game) {
    const float t = game.uiTime();
    gfx::glowText(kCentre, 648.0f, 32.0f, "THE ARMORY", palette::kText, gfx::Align::Center, 3.2f);
    const std::string bank = std::to_string(game.world().bank);
    const float coinH = 24.0f;
    const float wBank = gfx::textWidth(bank, coinH);
    const float wLabel = gfx::textWidth(" COINS", 14.0f);
    const float x0 = kCentre - (wBank + wLabel) * 0.5f;
    gfx::glowText(x0, 598.0f, coinH, bank, palette::kLaser, gfx::Align::Left, 2.4f);
    gfx::text(x0 + wBank, 598.0f, 14.0f, " COINS", palette::kTextDim);
    {
        const float pulse = 3.0f * std::sin(t * 3.0f);
        rasterCircle({x0 - 22.0f, 606.0f}, 9.0f + pulse * 0.2f, palette::kLaser, 2.0f);
    }

    const auto buttons = buttonsFor(GameState::Shop);
    for (int i = 0; i < 4 && i < static_cast<int>(buttons.size()); ++i) {
        drawOffer(game, i, buttons[static_cast<size_t>(i)].rect);
    }
    if (buttons.size() > 4) {
        drawButton(game, buttons[4], 4, "REROLL  " + std::to_string(game.shop().rerollPrice()) + " C");
    }
    if (buttons.size() > 5) drawButton(game, buttons[5], 5, buttons[5].label);

    drawOwned(game);
    gfx::text(kCentre, 34.0f, 10.0f, "1-4 BUY    E REROLL    ENTER SELECT", palette::kTextDim,
              gfx::Align::Center);
}

}  // namespace ui
}  // namespace raster
