// Hud.cpp - the in-game heads-up display.

#include <algorithm>
#include <cmath>
#include <string>

#include "graphics/RasterAlgorithms.h"
#include "graphics/Renderer.h"
#include "graphics/SceneRenderer.h"
#include "ui/Screens.h"

namespace raster {
namespace ui {

namespace {

constexpr float kTop = config::kWorldHeight;

std::string number(float value) { return std::to_string(static_cast<int>(std::ceil(value))); }

float costOf(WeaponType weapon) {
    switch (weapon) {
        case WeaponType::Laser: return config::kLaserCost;
        case WeaponType::Shield: return config::kShieldMinCost;
        case WeaponType::Missile: return config::kMissileCost;
    }
    return 0.0f;
}

// Weapon icons are drawn with the algorithm that the weapon uses.
void weaponIcon(WeaponType weapon, float x, float y, const Color& color) {
    const Point c = toPoint({x, y});
    if (weapon == WeaponType::Laser) {
        gfx::glowPoints(bresenhamLine(c.x - 16, c.y - 12, c.x + 16, c.y + 12), color, 2.5f);
    } else if (weapon == WeaponType::Shield) {
        gfx::glowPoints(midpointCircle(c.x, c.y, 15), color, 2.2f);
    } else {
        const std::array<Vec2, 4> curve = {Vec2{x - 18, y - 12}, Vec2{x - 10, y + 28},
                                           Vec2{x + 8, y - 28}, Vec2{x + 18, y + 12}};
        gfx::points(generateBezierCurve(curve, 40), color, 2.6f);
    }
}

void weaponCards(const Game& game) {
    const World& w = game.world();
    const char* names[3] = {"LASER", "SHIELD", "CURVE"};
    const char* algorithms[3] = {"BRESENHAM", "MIDPOINT", "BEZIER"};
    auto price = [&w](float base) { return std::to_string(static_cast<int>(w.energyCost(base))); };
    const std::string costs[3] = {price(config::kLaserCost) + " EN",
                                  price(config::kShieldMinCost) + "-" + price(config::kShieldMaxCost) + " EN",
                                  price(config::kMissileCost) + " EN"};
    const Color colors[3] = {palette::kLaser, palette::kShield, palette::kMissile};

    for (int i = 0; i < 3; ++i) {
        const WeaponType type = static_cast<WeaponType>(i);
        const Rect r = weaponCard(i);
        const bool selected = game.tool().weapon == type;
        const bool affordable = w.energy.canAfford(w.energyCost(costOf(type)));
        const Color accent = affordable ? colors[i] : palette::kTextDim;
        const float lift = selected ? 6.0f : 0.0f;

        gfx::panel(r.x, r.y + lift, r.w, r.h, accent, selected ? 1.0f : 0.6f);
        if (selected) {
            gfx::radialGlow({r.x + r.w * 0.5f, r.y + lift + r.h * 0.5f}, 90.0f, accent.withAlpha(0.16f));
            gfx::glowPolygon({{r.x, r.y + lift}, {r.x + r.w, r.y + lift},
                              {r.x + r.w, r.y + lift + r.h}, {r.x, r.y + lift + r.h}}, accent, 1.5f);
        }
        gfx::text(r.x + 10.0f, r.y + lift + r.h - 20.0f, 10.0f,
                  "[" + std::to_string(i + 1) + "] " + names[i],
                  selected ? palette::kText : palette::kTextDim);
        weaponIcon(type, r.x + r.w - 28.0f, r.y + lift + 38.0f, accent);
        gfx::text(r.x + 10.0f, r.y + lift + 38.0f, 9.0f, algorithms[i], accent);
        gfx::text(r.x + 10.0f, r.y + lift + 14.0f, 9.0f, costs[i],
                  affordable ? palette::kText : palette::kEnemy);
        // Charge bar towards the cost of this weapon.
        gfx::fillRect(r.x, r.y + lift, r.w * clampf(w.energy.value() / w.energyCost(costOf(type)), 0.0f, 1.0f),
                      3.0f, accent.withAlpha(0.9f));
    }
}

void statusPanel(const Game& game) {
    const World& w = game.world();
    gfx::panel(16.0f, 16.0f, 340.0f, 92.0f, palette::kLaser);

    gfx::text(28.0f, 88.0f, 10.0f, "LIVES", palette::kTextDim);
    for (int i = 0; i < std::max(w.player.lives, w.waves.mode() == GameMode::Hardcore ? 1 : config::kPlayerLives); ++i) {
        if (i < w.player.lives) {
            scene::drawShipIcon(108.0f + static_cast<float>(i) * 30.0f, 93.0f, 0.65f);
        } else {
            gfx::text(103.0f + static_cast<float>(i) * 30.0f, 88.0f, 10.0f, "x", palette::kEnemy);
        }
    }

    const Color hull = w.player.health > 0.35f * w.player.maxHealth ? palette::kCore : palette::kEnemy;
    gfx::text(28.0f, 62.0f, 10.0f, "HULL", palette::kTextDim);
    gfx::bar(108.0f, 61.0f, 196.0f, 11.0f, w.player.health / w.player.maxHealth, hull);
    gfx::text(344.0f, 62.0f, 10.0f, number(w.player.health), palette::kText, gfx::Align::Right);

    const float cost = w.energyCost(costOf(game.tool().weapon));
    const bool affordable = w.energy.canAfford(cost);
    const Color energy = affordable ? palette::kShield : palette::kEnemy;
    gfx::text(28.0f, 34.0f, 10.0f, "ENERGY", palette::kTextDim);
    gfx::bar(108.0f, 33.0f, 196.0f, 11.0f, w.energy.fraction(), energy);
    const float notch = 108.0f + 196.0f * cost / w.energy.maximum();  // cost marker
    gfx::line({notch, 28.0f}, {notch, 49.0f}, palette::kText, 1.5f);
    gfx::text(344.0f, 34.0f, 10.0f, number(std::floor(w.energy.value())), palette::kText,
              gfx::Align::Right);
}

void topBar(const Game& game) {
    const World& w = game.world();

    gfx::panel(16.0f, kTop - 66.0f, 262.0f, 52.0f, palette::kLaser);
    gfx::text(28.0f, kTop - 34.0f, 9.0f, "SCORE", palette::kTextDim);
    gfx::glowText(28.0f, kTop - 59.0f, 17.0f, std::to_string(w.score.score()), palette::kText);
    gfx::text(266.0f, kTop - 34.0f, 9.0f, "BEST", palette::kTextDim, gfx::Align::Right);
    gfx::text(266.0f, kTop - 57.0f, 12.0f, std::to_string(w.score.highScore()), palette::kTextDim,
              gfx::Align::Right);

    gfx::panel(290.0f, kTop - 58.0f, 150.0f, 44.0f, palette::kStriker);
    gfx::text(302.0f, kTop - 34.0f, 9.0f, "COINS", palette::kTextDim);
    gfx::glowText(428.0f, kTop - 49.0f, 15.0f, std::to_string(w.waveCoins), palette::kStriker,
                  gfx::Align::Right);

    const int total = WaveManager::waveCount(w.waves.mode());
    gfx::panel(490.0f, kTop - 58.0f, 300.0f, 44.0f, palette::kShield);
    gfx::glowText(640.0f, kTop - 33.0f, 13.0f,
                  std::string(modeName(w.waves.mode())) + "   WAVE " + std::to_string(w.waves.wave()) +
                      (total > 0 ? " / " + std::to_string(total) : ""),
                  palette::kText, gfx::Align::Center);
    gfx::text(640.0f, kTop - 51.0f, 9.0f,
              "HOSTILES REMAINING  " + std::to_string(w.remainingEnemies()), palette::kEnemy,
              gfx::Align::Center);

    const float health = w.core.health / config::kCoreMaxHealth;
    const Color coreColor = health > 0.35f ? palette::kCore : palette::kEnemy;
    gfx::panel(1002.0f, kTop - 66.0f, 262.0f, 52.0f, coreColor);
    gfx::text(1014.0f, kTop - 34.0f, 9.0f, "CORE INTEGRITY", palette::kTextDim);
    gfx::text(1252.0f, kTop - 34.0f, 10.0f, number(w.core.health) + "%", coreColor, gfx::Align::Right);
    gfx::bar(1014.0f, kTop - 58.0f, 238.0f, 11.0f, health, coreColor);

    if (w.score.combo() > 1) {
        const std::string combo = "COMBO " + std::to_string(w.score.combo()) + "   x" +
                                  std::to_string(w.score.multiplier());
        gfx::glowText(28.0f, kTop - 90.0f, 13.0f, combo, palette::kMissile);
        gfx::fillRect(28.0f, kTop - 99.0f, 150.0f * w.score.comboTimeFraction(), 3.0f,
                      palette::kMissile);
    }

    float y = kTop - 84.0f;  // timed effects below the core panel
    auto timer = [&y](const char* label, float fraction, const Color& color) {
        gfx::text(1132.0f, y, 9.0f, label, color, gfx::Align::Right);
        gfx::bar(1142.0f, y, 110.0f, 8.0f, fraction, color);
        y -= 17.0f;
    };
    if (w.overdrive > 0.0f) timer("OVERDRIVE", w.overdrive / config::kOverdriveTime, palette::kMissile);
    if (w.upgrades.has(UpgradeId::BulletTime)) timer("BULLET TIME", game.focus(), palette::kShield);

    for (const Enemy& e : w.enemies) {  // boss health bar
        if (e.type != EnemyType::Boss || !e.alive) continue;
        gfx::text(640.0f, kTop - 74.0f, 9.0f, e.health < e.maxHealth * 0.5f
                      ? "OVERMIND  -  ENRAGED" : "OVERMIND", palette::kEnemy, gfx::Align::Center);
        gfx::bar(400.0f, kTop - 87.0f, 480.0f, 8.0f, e.health / e.maxHealth, palette::kEnemy);
    }
}

}  // namespace

void drawHud(const Game& game) {
    const World& w = game.world();
    topBar(game);
    statusPanel(game);
    weaponCards(game);

    if (w.messageTime > 0.0f) {
        const float alpha = clampf(w.messageTime * 3.0f, 0.0f, 1.0f);
        const float width = gfx::textWidth(w.message, 15.0f) + 56.0f;
        gfx::panel(640.0f - width * 0.5f, 262.0f, width, 38.0f, w.messageColor, alpha);
        gfx::glowText(640.0f, 274.0f, 15.0f, w.message, w.messageColor.withAlpha(alpha),
                      gfx::Align::Center, 1.8f);
    }

    const char* hint = "DRAG TO CUT A LASER LINE";
    if (game.tool().weapon == WeaponType::Shield) hint = "PRESS FOR CENTRE, DRAG FOR RADIUS";
    if (game.tool().weapon == WeaponType::Missile) hint = "CLICK 4 CONTROL POINTS  P0 - P3";
    gfx::text(1262.0f, 118.0f, 9.0f, std::string(hint) + "   |   RMB CANCEL", palette::kTextDim,
              gfx::Align::Right);
    gfx::text(18.0f, 118.0f, 9.0f,
              game.xray() ? "X : X-RAY ON    P : PAUSE    M : SOUND" : "X : X-RAY    P : PAUSE    M : SOUND",
              game.xray() ? palette::kCore : palette::kTextDim);
}

}  // namespace ui
}  // namespace raster
