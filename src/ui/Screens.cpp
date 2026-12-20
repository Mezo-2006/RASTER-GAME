// Screens.cpp - main menu, help, pause and end screens.

#include <GL/freeglut.h>

#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "graphics/RasterAlgorithms.h"
#include "graphics/Renderer.h"
#include "graphics/SceneRenderer.h"
#include "ui/Screens.h"

namespace raster {
namespace ui {

namespace {

constexpr float kCentre = config::kWorldWidth * 0.5f;

void dim(float alpha) {
    gfx::fillRect(0.0f, 0.0f, config::kWorldWidth, config::kWorldHeight,
                  palette::kBackground.withAlpha(alpha));
}

// ------------------------------------------------------------------ the title
// The word RASTER is scan-converted: each letter is a list of strokes on an
// 8 x 12 grid, rasterised with OUR bresenhamLine and shown as big pixels.

using Stroke = std::vector<std::pair<int, int>>;

std::vector<Stroke> glyph(char letter) {
    switch (letter) {
        case 'R': return {{{0, 0}, {0, 12}, {6, 12}, {8, 10}, {8, 8}, {6, 6}, {0, 6}}, {{3, 6}, {8, 0}}};
        case 'A': return {{{0, 0}, {0, 8}, {4, 12}, {8, 8}, {8, 0}}, {{0, 5}, {8, 5}}};
        case 'S': return {{{8, 10}, {6, 12}, {2, 12}, {0, 10}, {0, 8}, {2, 6}, {6, 6}, {8, 4},
                           {8, 2}, {6, 0}, {2, 0}, {0, 2}}};
        case 'T': return {{{0, 12}, {8, 12}}, {{4, 12}, {4, 0}}};
        case 'E': return {{{8, 12}, {0, 12}, {0, 0}, {8, 0}}, {{0, 6}, {6, 6}}};
        default: return {};
    }
}

void drawRasterTitle(float baseline, float time) {
    constexpr int kScale = 3;        // grid units -> raster cells
    constexpr float kCell = 3.9f;    // size of one raster cell on screen
    constexpr float kAdvance = 8 * kScale * kCell + 34.0f;
    const std::string word = "RASTER";
    const float width = static_cast<float>(word.size()) * kAdvance - 34.0f;
    float originX = kCentre - width * 0.5f;

    for (size_t i = 0; i < word.size(); ++i) {
        for (const Stroke& stroke : glyph(word[i])) {
            for (size_t s = 1; s < stroke.size(); ++s) {
                const auto pixels = bresenhamLine(stroke[s - 1].first * kScale, stroke[s - 1].second * kScale,
                                                  stroke[s].first * kScale, stroke[s].second * kScale);
                for (const Point& p : pixels) {
                    const float x = originX + static_cast<float>(p.x) * kCell;
                    const float y = baseline + static_cast<float>(p.y) * kCell;
                    // A light sweep travels across the word.
                    const float sweep = std::pow(0.5f + 0.5f * std::sin(x * 0.012f - time * 2.6f), 8.0f);
                    gfx::fillRect(x + 4.0f, y - 4.0f, kCell, kCell, palette::kMissile.withAlpha(0.38f));
                    gfx::fillRect(x, y, kCell + 0.2f, kCell + 0.2f,
                                  mix(palette::kLaser, palette::kWhite, sweep));
                    gfx::setAdditive(true);
                    gfx::fillRect(x - 3.0f, y - 3.0f, kCell + 6.0f, kCell + 6.0f,
                                  palette::kLaser.withAlpha(0.035f + 0.05f * sweep));
                    gfx::setAdditive(false);
                }
            }
        }
        originX += kAdvance;
    }
}

// Animated geometry behind the menu, produced by the three algorithms.
void menuGeometry(float time) {
    gfx::setAdditive(true);
    for (int i = 0; i < 3; ++i) {
        const int radius = 150 + i * 105 + static_cast<int>(14.0f * std::sin(time * 0.8f + static_cast<float>(i)));
        const auto ring = midpointCircle(640, 360, radius);
        std::vector<Point> arc;
        for (const Point& p : ring) {
            const float angle = angleDegrees(toVec2(p) - Vec2{640.0f, 360.0f}) +
                                time * (i % 2 == 0 ? 18.0f : -13.0f);
            if (std::fmod(angle + 3600.0f, 90.0f) < 50.0f) arc.push_back(p);
        }
        gfx::points(arc, palette::kShield.withAlpha(0.28f - 0.06f * static_cast<float>(i)), 2.0f);
    }
    for (int i = 0; i < 4; ++i) {
        const float k = static_cast<float>(i);
        const std::array<Vec2, 4> ribbon = {
            Vec2{-20.0f, 150.0f + 130.0f * k},
            Vec2{360.0f, 360.0f + 260.0f * std::sin(time * 0.5f + k)},
            Vec2{920.0f, 360.0f - 260.0f * std::sin(time * 0.4f + k * 1.7f)},
            Vec2{1300.0f, 570.0f - 130.0f * k}};
        gfx::points(generateBezierCurve(ribbon, 180),
                    (i % 2 == 0 ? palette::kMissile : palette::kLaser).withAlpha(0.22f), 2.2f);
    }
    for (int i = 0; i < 6; ++i) {
        const float k = static_cast<float>(i);
        const Point a{static_cast<int>(std::fmod(k * 251.0f + time * 42.0f, 1500.0f)) - 100, 720};
        gfx::points(bresenhamLine(a.x, a.y, a.x - 90, a.y - 110 - i * 12),
                    palette::kLaser.withAlpha(0.10f), 1.6f);
    }
    gfx::setAdditive(false);
}

void heading(const std::string& value, float y, float height, const Color& color) {
    gfx::glowText(kCentre, y, height, value, color, gfx::Align::Center, 3.2f);
}

void statLine(float y, const std::string& label, const std::string& value) {
    gfx::text(440.0f, y, 13.0f, label, palette::kTextDim);
    gfx::text(840.0f, y, 13.0f, value, palette::kText, gfx::Align::Right);
    gfx::line({440.0f, y - 8.0f}, {840.0f, y - 8.0f}, palette::kShield.withAlpha(0.25f), 1.0f);
}

std::string timeString(float seconds) {
    const int total = static_cast<int>(seconds);
    const int s = total % 60;
    return std::to_string(total / 60) + ":" + (s < 10 ? "0" : "") + std::to_string(s);
}

void endStatistics(const Game& game, const Color& accent) {
    const World& w = game.world();
    gfx::panel(400.0f, 214.0f, 480.0f, 300.0f, accent);
    gfx::text(kCentre, 480.0f, 11.0f, std::string(modeName(w.waves.mode())) + "  -  FINAL SCORE", palette::kTextDim, gfx::Align::Center);
    gfx::glowText(kCentre, 434.0f, 34.0f, std::to_string(w.score.score()), palette::kText,
                  gfx::Align::Center, 3.0f);
    const bool record = w.score.score() > 0 && w.score.score() >= w.score.highScore();
    gfx::text(kCentre, 410.0f, 10.0f,
              record ? "NEW SESSION RECORD" : "SESSION BEST  " + std::to_string(w.score.highScore()),
              record ? palette::kCore : palette::kTextDim, gfx::Align::Center);
    const int total = WaveManager::waveCount(w.waves.mode());
    statLine(376.0f, "WAVES SURVIVED", std::to_string(w.stats.wavesCleared) +
                                           (total > 0 ? " / " + std::to_string(total) : ""));
    statLine(346.0f, "ENEMIES DESTROYED", std::to_string(w.stats.enemiesDestroyed));
    statLine(316.0f, "BEST COMBO", std::to_string(w.score.bestCombo()));
    statLine(286.0f, "DRAWN  LASER / SHIELD / CURVE",
             std::to_string(w.stats.lasersFired) + " / " + std::to_string(w.stats.shieldsRaised) +
                 " / " + std::to_string(w.stats.missilesLaunched));
    statLine(256.0f, "SHOTS BLOCKED BY SHIELDS", std::to_string(w.stats.projectilesBlocked));
    statLine(226.0f, "TIME", timeString(w.stats.playTime));
}

}  // namespace

void drawButtons(const Game& game) {
    const auto buttons = buttonsFor(game.state());
    for (size_t i = 0; i < buttons.size(); ++i) {
        drawButton(game, buttons[i], static_cast<int>(i), buttons[i].label);
    }
}

void drawButton(const Game& game, const Button& button, int index, const std::string& label) {
    const Rect& r = button.rect;
    const bool selected = index == game.selectedButton();
    const Color accent = selected ? palette::kLaser : palette::kShield;
    const float grow = selected ? 6.0f : 0.0f;

    gfx::panel(r.x - grow, r.y, r.w + grow * 2.0f, r.h, accent, selected ? 1.0f : 0.7f);
    if (selected) {
        gfx::radialGlow({r.x + r.w * 0.5f, r.y + r.h * 0.5f}, 150.0f, accent.withAlpha(0.18f));
        const float pulse = 4.0f * std::sin(game.uiTime() * 6.0f);
        gfx::text(r.x - 28.0f - pulse, r.y + 17.0f, 17.0f, ">", accent);
        gfx::text(r.x + r.w + 16.0f + pulse, r.y + 17.0f, 17.0f, "<", accent);
    }
    gfx::glowText(r.x + r.w * 0.5f, r.y + 18.0f, 16.0f, label,
                  selected ? palette::kText : palette::kTextDim, gfx::Align::Center, 2.0f);
}

void drawMainMenu(const Game& game) {
    const float t = game.uiTime();
    menuGeometry(t);
    drawRasterTitle(480.0f, t);
    gfx::glowText(kCentre, 438.0f, 18.0f, "D R A W   T O   S U R V I V E", palette::kMissile,
                  gfx::Align::Center, 2.0f);
    gfx::text(kCentre, 400.0f, 12.0f, "Your drawings are your weapons.", palette::kText,
              gfx::Align::Center);
    drawButtons(game);

    if (game.world().score.highScore() > 0) {
        gfx::text(kCentre, 132.0f, 11.0f,
                  "SESSION BEST  " + std::to_string(game.world().score.highScore()),
                  palette::kCore, gfx::Align::Center);
    }
    gfx::text(kCentre, 62.0f, 10.0f, "BRESENHAM LINE   /   MIDPOINT CIRCLE   /   CUBIC BEZIER",
              palette::kTextDim, gfx::Align::Center);
    gfx::text(kCentre, 34.0f, 9.0f, "MOUSE OR ARROWS + ENTER      M SOUND      F11 FULLSCREEN      ESC EXIT",
              palette::kTextDim, gfx::Align::Center);
}

void drawHowToPlay(const Game& game) {
    dim(0.35f);
    heading("HOW TO PLAY", 668.0f, 28.0f, palette::kText);
    gfx::text(kCentre, 640.0f, 11.0f,
              "Defend the core from the space chickens. Catch drumsticks and gifts. Drop your coins, buy upgrades.",
              palette::kTextDim, gfx::Align::Center);

    struct Card { const char* title; const char* line1; const char* line2; const char* line3; Color color; };
    const Card cards[3] = {
        {"[1] LASER  -  BRESENHAM", "Drag from A to B and release.", "Damages every enemy it crosses.",
         "Cost 20 energy. 3 damage.", palette::kLaser},
        {"[2] SHIELD  -  MIDPOINT", "Press for the centre, drag out.", "Stops enemy fire and divers.",
         "Cost 25-45. 8 hits, 8 seconds.", palette::kShield},
        {"[3] CURVE  -  BEZIER", "Click P0, P1, P2, then P3.", "Missile flies the curve and explodes.",
         "Cost 35. 6 direct, 3 splash.", palette::kMissile}};

    const float t = game.uiTime();
    for (int i = 0; i < 3; ++i) {
        const float x = 46.0f + static_cast<float>(i) * 402.0f;
        const Card& c = cards[i];
        gfx::panel(x, 370.0f, 384.0f, 246.0f, c.color);
        gfx::glowText(x + 192.0f, 588.0f, 13.0f, c.title, c.color, gfx::Align::Center);

        // Looping demonstration drawn by the real algorithm.
        const float k = std::fmod(t * 0.55f, 1.3f);
        const float grow = clampf(k, 0.0f, 1.0f);
        const int cx = static_cast<int>(x) + 192;
        if (i == 0) {
            const Vec2 a{x + 80.0f, 486.0f};
            const Vec2 b{x + 304.0f, 560.0f};
            const Point end = toPoint(lerp(a, b, grow));
            gfx::glowPoints(bresenhamLine(static_cast<int>(a.x), static_cast<int>(a.y), end.x, end.y),
                            c.color, 3.0f);
        } else if (i == 1) {
            gfx::glowPoints(midpointCircle(cx, 523, 6 + static_cast<int>(44.0f * grow)), c.color, 2.4f);
        } else {
            const std::array<Vec2, 4> p = {Vec2{x + 70, 490}, Vec2{x + 120, 600}, Vec2{x + 260, 440},
                                           Vec2{x + 314, 550}};
            gfx::points(generateBezierCurve(p, 70), c.color.withAlpha(0.8f), 3.0f);
            for (const Vec2& q : p) gfx::radialGlow(q, 9.0f, palette::kText);
            gfx::radialGlow(evaluateBezier(p[0], p[1], p[2], p[3], grow), 18.0f, c.color);
        }
        gfx::text(x + 192.0f, 442.0f, 10.5f, c.line1, palette::kText, gfx::Align::Center);
        gfx::text(x + 192.0f, 418.0f, 10.5f, c.line2, palette::kText, gfx::Align::Center);
        gfx::text(x + 192.0f, 388.0f, 10.0f, c.line3, palette::kTextDim, gfx::Align::Center);
    }

    gfx::panel(46.0f, 102.0f, 584.0f, 250.0f, palette::kLaser);
    gfx::glowText(66.0f, 324.0f, 13.0f, "CONTROLS", palette::kLaser);
    const char* controls[8][2] = {
        {"A / D  or  LEFT / RIGHT", "Move ship"},   {"SPACE", "Fire cannon (aims at mouse)"},
        {"1  2  3", "Select weapon"},               {"MOUSE", "Draw weapons"},
        {"RIGHT CLICK", "Cancel drawing"},          {"P  /  R", "Pause  /  Restart"},
        {"X  /  M", "Algorithm X-Ray  /  Sound"},           {"ESC  /  F11", "Menu  /  Fullscreen"}};
    for (int i = 0; i < 8; ++i) {
        const float y = 297.0f - static_cast<float>(i) * 25.0f;
        gfx::text(66.0f, y, 10.0f, controls[i][0], palette::kText);
        gfx::text(318.0f, y, 10.0f, controls[i][1], palette::kTextDim);
    }

    gfx::panel(648.0f, 102.0f, 586.0f, 250.0f, palette::kEnemy);
    gfx::glowText(668.0f, 324.0f, 13.0f, "HOSTILES", palette::kEnemy);
    const EnemyType types[4] = {EnemyType::Scout, EnemyType::Striker, EnemyType::Tank, EnemyType::Diver};
    const char* notes[4] = {"Fast. Swoops at your ship. 1 HP", "Shoots at you. 3 HP",
                            "Slow, armoured, marches on the core. 10 HP", "Rushes the core. 2 HP"};
    for (int i = 0; i < 4; ++i) {
        const float y = 282.0f - static_cast<float>(i) * 50.0f;
        Enemy e = makeEnemy(0, types[i], {700.0f, y}, static_cast<float>(i));
        e.age = t;
        e.radius = std::fmin(e.radius, 17.0f);  // the rows are 50 units apart
        scene::drawEnemy(e);
        gfx::text(750.0f, y + 3.0f, 11.0f, enemyName(types[i]), palette::kText);
        gfx::text(750.0f, y - 15.0f, 9.5f, notes[i], palette::kTextDim);
    }
    drawButtons(game);
}

void drawPause(const Game& game) {
    dim(0.62f);
    gfx::panel(430.0f, 196.0f, 420.0f, 300.0f, palette::kShield);
    heading("PAUSED", 444.0f, 30.0f, palette::kText);
    drawButtons(game);
    gfx::text(kCentre, 208.0f, 9.0f, "P RESUME    R RESTART    ESC MENU", palette::kTextDim,
              gfx::Align::Center);
}

void drawWaveComplete(const Game& game) {
    const float k = clampf(game.stateTime() * 3.0f, 0.0f, 1.0f);
    gfx::panel(390.0f, 360.0f, 500.0f, 140.0f, palette::kCore, k);
    gfx::glowText(kCentre, 458.0f, 24.0f,
                  "WAVE " + std::to_string(game.world().waves.wave()) + " COMPLETE",
                  palette::kCore.withAlpha(k), gfx::Align::Center, 2.8f);
    gfx::text(kCentre, 424.0f, 13.0f,
              "BONUS  +" + std::to_string(game.lastWaveBonus()) + "      HULL REPAIRED",
              palette::kText.withAlpha(k), gfx::Align::Center);
    const int next = game.world().waves.wave() + 1;
    gfx::text(kCentre, 396.0f, 11.0f,
              std::to_string(game.world().coinsToDrop()) + " COINS TO DROP      NEXT:  " +
                  WaveManager::specFor(game.world().waves.mode(), next).name,
              palette::kTextDim.withAlpha(k), gfx::Align::Center);
    gfx::bar(440.0f, 374.0f, 400.0f, 6.0f, game.intermissionLeft() / config::kIntermissionTime,
             palette::kCore);
}

void drawGameOver(const Game& game) {
    dim(0.72f);
    const bool coreLost = game.world().core.destroyed();
    heading("GAME OVER", 604.0f, 52.0f, palette::kEnemy);
    gfx::text(kCentre, 562.0f, 13.0f,
              coreLost ? "The energy core has been destroyed." : "Your last ship has been lost.",
              palette::kText, gfx::Align::Center);
    endStatistics(game, palette::kEnemy);
    drawButtons(game);
}

void drawVictory(const Game& game) {
    dim(0.55f);
    // Celebration rings.
    gfx::setAdditive(true);
    for (int i = 0; i < 4; ++i) {
        const float k = std::fmod(game.uiTime() * 0.3f + static_cast<float>(i) * 0.25f, 1.0f);
        gfx::points(midpointCircle(640, 360, 40 + static_cast<int>(700.0f * k)),
                    palette::kCore.withAlpha(0.35f * (1.0f - k)), 3.0f);
    }
    gfx::setAdditive(false);
    heading("MISSION ACCOMPLISHED", 604.0f, 42.0f, palette::kCore);
    gfx::text(kCentre, 562.0f, 13.0f,
              "The core survived.  Core bonus +" + std::to_string(game.coreBonus()),
              palette::kText, gfx::Align::Center);
    endStatistics(game, palette::kCore);
    drawButtons(game);
}

}  // namespace ui
}  // namespace raster
