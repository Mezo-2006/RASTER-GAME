#include "graphics/EffectsRenderer.h"

#include <GL/freeglut.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "graphics/RasterAlgorithms.h"
#include "graphics/Renderer.h"
#include "systems/BossController.h"

namespace raster {
namespace effects {

namespace {

// Orders circle pixels by angle so they can also be used as a polygon outline.
// The geometry still comes entirely from midpointCircle().
std::vector<Point> sortedByAngle(std::vector<Point> pixels, const Point& c) {
    std::sort(pixels.begin(), pixels.end(), [&c](const Point& a, const Point& b) {
        return std::atan2(static_cast<float>(a.y - c.y), static_cast<float>(a.x - c.x)) <
               std::atan2(static_cast<float>(b.y - c.y), static_cast<float>(b.x - c.x));
    });
    return pixels;
}

// Translucent dome: transparent at the centre, tinted at the rim.
void shieldDome(const Shield& s, const Color& color, float alpha) {
    const std::vector<Point> rim = sortedByAngle(s.pixels, s.center);
    if (rim.empty()) return;
    gfx::setAdditive(true);
    glBegin(GL_TRIANGLE_FAN);
    gfx::setColor(color.withAlpha(0.0f));
    glVertex2i(s.center.x, s.center.y);
    gfx::setColor(color.withAlpha(alpha));
    for (size_t i = 0; i < rim.size(); i += 3) glVertex2i(rim[i].x, rim[i].y);
    glVertex2i(rim.front().x, rim.front().y);
    glEnd();
    gfx::setAdditive(false);
}

void controlPointMarker(const Vec2& p, int index, float time) {
    const float s = 7.0f + std::sin(time * 6.0f + static_cast<float>(index)) * 1.2f;
    gfx::radialGlow(p, 20.0f, palette::kMissile.withAlpha(0.5f));
    glPushMatrix();
    glTranslatef(p.x, p.y, 0.0f);
    glRotatef(time * 70.0f, 0.0f, 0.0f, 1.0f);
    gfx::strokePolygon({{s, 0}, {0, s}, {-s, 0}, {0, -s}}, palette::kText, 1.5f);
    glPopMatrix();
    gfx::text(p.x + 11.0f, p.y + 8.0f, 11.0f, "P" + std::to_string(index), palette::kText);
}

void dashedLine(const Vec2& a, const Vec2& b, const Color& color) {
    const float len = distance(a, b);
    const int dashes = static_cast<int>(len / 12.0f);
    for (int i = 0; i < dashes; ++i) {
        gfx::line(lerp(a, b, static_cast<float>(i) * 12.0f / len),
                  lerp(a, b, (static_cast<float>(i) * 12.0f + 6.0f) / len), color, 1.0f);
    }
}

void laserPreview(const World& w, const DrawingTool& tool, const Vec2& mouse) {
    const Point a = toPoint(tool.anchor);
    const Point b = toPoint(mouse);
    const float cost = w.energyCost(config::kLaserCost);
    const bool affordable = w.energy.canAfford(cost);
    const Color color = affordable ? palette::kLaser : palette::kEnemy;
    const std::vector<Point> pixels = bresenhamLine(a.x, a.y, b.x, b.y);

    std::vector<Point> dashed;
    for (size_t i = 0; i < pixels.size(); ++i) {
        if (i % 9 < 5) dashed.push_back(pixels[i]);
    }
    gfx::points(dashed, color.withAlpha(0.75f), 2.0f);
    gfx::radialGlow(tool.anchor, 16.0f, color.withAlpha(0.8f));
    gfx::radialGlow(mouse, 16.0f, color.withAlpha(0.8f));
    gfx::text(mouse.x + 16.0f, mouse.y - 4.0f, 10.0f,
              affordable ? std::to_string(pixels.size()) + " PX   -" +
                               std::to_string(static_cast<int>(cost)) + " EN"
                         : "LOW ENERGY", color);
}

void shieldPreview(const World& w, const DrawingTool& tool, const Vec2& mouse) {
    const int radius = clampShieldRadius(distance(tool.anchor, mouse));
    const float cost = w.energyCost(shieldCost(radius));
    const bool affordable = w.energy.canAfford(cost) &&
                            static_cast<int>(w.shields.size()) < config::kMaxActiveShields;
    const Color color = affordable ? palette::kShield : palette::kEnemy;
    const Point c = toPoint(tool.anchor);

    gfx::glowPoints(midpointCircle(c.x, c.y, radius), color.withAlpha(0.7f), 1.6f);
    dashedLine(tool.anchor, mouse, color.withAlpha(0.8f));
    gfx::radialGlow(tool.anchor, 14.0f, color.withAlpha(0.8f));
    gfx::text(tool.anchor.x, tool.anchor.y + static_cast<float>(radius) + 10.0f, 11.0f,
              "R " + std::to_string(radius) + "   -" + std::to_string(static_cast<int>(cost)) + " EN",
              color, gfx::Align::Center);
}

void missilePreview(const World& w, const DrawingTool& tool, const Vec2& mouse, float time) {
    const std::array<Vec2, 4> control = previewControlPoints(tool.controlPoints, mouse);
    const bool affordable = w.energy.canAfford(w.energyCost(config::kMissileCost));
    const Color color = affordable ? palette::kMissile : palette::kEnemy;

    for (size_t i = 0; i < tool.controlPoints.size(); ++i) {
        dashedLine(control[i], control[i + 1], palette::kText.withAlpha(0.35f));
    }
    gfx::points(generateBezierCurve(control, config::kMissilePreviewSamples),
                color.withAlpha(0.85f), 3.0f);
    for (size_t i = 0; i < tool.controlPoints.size(); ++i) {
        controlPointMarker(tool.controlPoints[i], static_cast<int>(i), time);
    }
    const std::string hint = "SET P" + std::to_string(tool.controlPoints.size()) +
                             (affordable ? "" : "  (LOW ENERGY)");
    gfx::text(mouse.x + 16.0f, mouse.y - 16.0f, 10.0f, hint, color);
}

void reticle(const Vec2& m, const Color& color, float time) {
    glPushMatrix();
    glTranslatef(m.x, m.y, 0.0f);
    glRotatef(time * 45.0f, 0.0f, 0.0f, 1.0f);
    for (int i = 0; i < 4; ++i) {
        glPushMatrix();
        glRotatef(90.0f * static_cast<float>(i), 0.0f, 0.0f, 1.0f);
        gfx::line({8.0f, 0.0f}, {15.0f, 0.0f}, color, 1.8f);
        glPopMatrix();
    }
    glPopMatrix();
    gfx::radialGlow(m, 5.0f, color);
}

// Small speckle on an egg shell.
std::vector<Vec2> regularSpot(float r) {
    return gfx::regularPolygon({0.25f * r, -0.35f * r}, 0.28f * r, 6, 0.0f);
}

}  // namespace

void drawShields(const World& w) {
    for (const Shield& s : w.shields) {
        const float health = s.healthFraction();
        // Violet when fresh, shifting to red as durability drops; white on impact.
        Color color = mix(palette::kEnemy, palette::kShield, health);
        color = mix(color, palette::kWhite, s.hitFlash * 0.75f);
        const float pulse = 0.85f + 0.15f * std::sin(w.time * 7.0f);
        const bool expiring = s.timeFraction() < 0.18f && std::fmod(w.time, 0.16f) < 0.06f;
        const float alpha = expiring ? 0.35f : pulse;

        shieldDome(s, color, 0.10f + 0.18f * s.hitFlash);
        gfx::glowPoints(s.pixels, color.withAlpha(alpha), 2.6f);

        // Inner ripple: another midpoint circle travelling outwards.
        const float ripple = std::fmod(s.age * 0.9f, 1.0f);
        const int inner = static_cast<int>(static_cast<float>(s.radius) * (0.55f + 0.45f * ripple));
        gfx::points(midpointCircle(s.center.x, s.center.y, inner),
                    color.withAlpha(0.22f * (1.0f - ripple)), 1.4f);

        // Durability pips above the shield.
        const float x0 = static_cast<float>(s.center.x) - static_cast<float>(s.maxDurability) * 4.0f;
        const float y = static_cast<float>(s.center.y + s.radius) + 7.0f;
        for (int i = 0; i < s.maxDurability; ++i) {
            gfx::fillRect(x0 + static_cast<float>(i) * 8.0f, y, 6.0f, 3.0f,
                          color.withAlpha(i < s.durability ? 0.9f : 0.18f));
        }
    }
}

void drawLasers(const World& w) {
    for (const Laser& l : w.lasers) {
        const float fade = l.fade();
        // Every beam layer is the SAME Bresenham point list, drawn as GL_POINTS.
        gfx::glowPoints(l.pixels, palette::kLaser.withAlpha(fade), l.halfWidth * 0.6f + 4.0f * fade);
        gfx::points(l.pixels, palette::kWhite.withAlpha(fade), 2.0f * fade + 0.5f);
        gfx::radialGlow(toVec2(l.start), 34.0f * fade, palette::kLaser.withAlpha(fade));
        gfx::radialGlow(toVec2(l.end), 34.0f * fade, palette::kLaser.withAlpha(fade));
    }
}

void drawMissiles(const World& w) {
    for (const BezierMissile& m : w.missiles) {
        gfx::setAdditive(true);
        gfx::points(m.curve, palette::kMissile.withAlpha(0.5f), 2.4f);
        gfx::setAdditive(false);
        gfx::radialGlow(m.control[3], 18.0f, palette::kMissile.withAlpha(0.45f));

        gfx::radialGlow(m.position, 26.0f, palette::kMissile.withAlpha(0.7f));
        glPushMatrix();
        glTranslatef(m.position.x, m.position.y, 0.0f);
        glRotatef(angleDegrees(m.tangent()), 0.0f, 0.0f, 1.0f);  // nose follows B'(t)
        gfx::fillPolygon({{16, 0}, {4, 6}, {-10, 5}, {-10, -5}, {4, -6}}, palette::kText);
        gfx::fillPolygon({{-4, 5}, {-14, 11}, {-10, 3}}, palette::kMissile);
        gfx::fillPolygon({{-4, -5}, {-14, -11}, {-10, -3}}, palette::kMissile);
        glPushMatrix();
        glTranslatef(-10.0f, 0.0f, 0.0f);
        glScalef(1.0f + 0.3f * std::sin(w.time * 50.0f), 1.0f, 1.0f);
        gfx::setAdditive(true);
        gfx::fillPolygon({{0, 4}, {-18, 0}, {0, -4}}, palette::kMissile.withAlpha(0.85f));
        gfx::setAdditive(false);
        glPopMatrix();
        glPopMatrix();
    }
}

void drawProjectiles(const World& w) {
    for (const Projectile& p : w.projectiles) {
        const Vec2 direction = normalized(p.velocity);
        if (p.fromPlayer) {
            gfx::glowLine(p.position - direction * 18.0f, p.position, palette::kLaser, 2.4f);
            gfx::radialGlow(p.position, 8.0f, palette::kText.withAlpha(0.9f));
        } else {
            // Egg: wobbles and spins, with a soft red glow so it stays dangerous.
            const float r = std::max(p.radius, 4.0f);
            const float seed = p.position.x * 0.07f + p.position.y * 0.05f;
            const float spin = w.time * 140.0f + seed * 57.0f;
            const float wobble = 18.0f * std::sin(w.time * 9.0f + seed);
            gfx::glowLine(p.position - direction * 22.0f, p.position,
                          palette::kEnemyShot.withAlpha(0.45f), 2.0f);
            gfx::radialGlow(p.position, r * 3.2f, palette::kEnemy.withAlpha(0.75f));
            std::vector<Vec2> egg;
            egg.reserve(16);
            for (int i = 0; i < 16; ++i) {
                const float t = 6.2831853f * static_cast<float>(i) / 16.0f;
                egg.push_back({0.82f * r * std::cos(t) * (1.0f - 0.2f * std::sin(t)),
                               1.2f * r * std::sin(t)});
            }
            glPushMatrix();
            glTranslatef(p.position.x, p.position.y, 0.0f);
            glRotatef(wobble + 0.25f * spin, 0.0f, 0.0f, 1.0f);
            gfx::fillPolygon(egg, palette::kText.withAlpha(0.92f));
            gfx::strokePolygon(egg, palette::kEnemyShot, 1.6f);
            gfx::fillPolygon(regularSpot(r), palette::kEnemy.withAlpha(0.55f));
            gfx::radialGlow({-0.3f * r, 0.45f * r}, r * 0.5f, palette::kWhite.withAlpha(0.8f));
            glPopMatrix();
        }
    }
}

namespace {

Color pickupColor(PickupType t) {
    switch (t) {
        case PickupType::Repair: return palette::kCore;
        case PickupType::Energy: return palette::kShield;
        case PickupType::Overdrive: return palette::kMissile;
        case PickupType::CorePatch: return palette::kCore;
        case PickupType::Coins: return palette::kLaser;
        default: return palette::kStriker;
    }
}

// Type mark drawn on the gift badge (about 12 units wide).
void pickupSymbol(PickupType t, const Color& c) {
    switch (t) {
        case PickupType::Repair:
            gfx::fillRect(-1.6f, -5.0f, 3.2f, 10.0f, c);
            gfx::fillRect(-5.0f, -1.6f, 10.0f, 3.2f, c);
            break;
        case PickupType::Energy:
            gfx::fillPolygon({{1.5f, 6.5f}, {-4.5f, -0.5f}, {-0.5f, -0.5f}, {-2.0f, -6.5f},
                              {4.5f, 1.0f}, {0.5f, 1.0f}}, c);
            break;
        case PickupType::Overdrive:
            for (const float y : {-1.0f, -5.0f}) {
                gfx::line({-4.5f, y}, {0.0f, y + 4.0f}, c, 2.0f);
                gfx::line({0.0f, y + 4.0f}, {4.5f, y}, c, 2.0f);
            }
            break;
        case PickupType::CorePatch:
            gfx::fillPolygon(gfx::regularPolygon({0, 0}, 5.2f, 6, 0.0f), c.withAlpha(0.45f));
            gfx::strokePolygon(gfx::regularPolygon({0, 0}, 5.2f, 6, 0.0f), c, 1.6f);
            break;
        case PickupType::Coins:
            gfx::strokePolygon(gfx::regularPolygon({0, 0}, 4.8f, 12, 0.0f), c, 2.0f);
            break;
        default: break;
    }
}

void drawDrumstick(const Pickup& p) {
    const Color meat = palette::kStriker;
    gfx::radialGlow({0, 0}, 26.0f, meat.withAlpha(0.22f));
    glPushMatrix();
    glRotatef(35.0f + p.age * 70.0f, 0.0f, 0.0f, 1.0f);
    // bone with two knobs
    gfx::line({4.0f, 0.0f}, {13.0f, 0.0f}, palette::kText, 3.0f);
    gfx::fillPolygon(gfx::regularPolygon({14.5f, 2.6f}, 2.7f, 8, 0.0f), palette::kText);
    gfx::fillPolygon(gfx::regularPolygon({14.5f, -2.6f}, 2.7f, 8, 0.0f), palette::kText);
    // meaty end
    std::vector<Vec2> shape;
    for (int i = 0; i < 16; ++i) {
        const float t = 6.2831853f * static_cast<float>(i) / 16.0f;
        const float x = -4.0f + 10.0f * std::cos(t) * (1.0f + 0.12f * std::cos(t));
        shape.push_back({x, 8.5f * std::sin(t) * (1.0f - 0.38f * std::cos(t))});
    }
    gfx::fillPolygon(shape, meat.withAlpha(0.7f));
    gfx::glowPolygon(shape, meat, 1.6f);
    gfx::line({-9.0f, 3.0f}, {-2.0f, 5.0f}, palette::kText.withAlpha(0.6f), 1.2f);
    glPopMatrix();
}

void drawGift(const Pickup& p) {
    const Color c = pickupColor(p.type);
    const float swing = 12.0f * std::sin(p.age * 3.2f);
    const float pulse = 0.75f + 0.25f * std::sin(p.age * 5.0f);
    gfx::radialGlow({0, 0}, 34.0f, c.withAlpha(0.28f * pulse));
    glPushMatrix();
    glRotatef(swing, 0.0f, 0.0f, 1.0f);
    const std::vector<Vec2> box{{-11, -10}, {11, -10}, {11, 8}, {-11, 8}};
    gfx::fillPolygon(box, c.withAlpha(0.35f));
    gfx::glowPolygon(box, c, 1.6f);
    gfx::fillRect(-12.5f, 3.0f, 25.0f, 5.5f, c.withAlpha(0.6f));  // lid
    gfx::fillRect(-2.0f, -10.0f, 4.0f, 18.5f, palette::kText.withAlpha(0.85f));  // ribbon
    // bow
    for (const float s : {-1.0f, 1.0f}) {
        const std::vector<Vec2> loop{{0, 8.5f}, {s * 8.0f, 15.0f}, {s * 10.0f, 9.5f}, {s * 3.0f, 8.0f}};
        gfx::fillPolygon(loop, palette::kText.withAlpha(0.45f));
        gfx::strokePolygon(loop, palette::kText, 1.4f);
    }
    gfx::fillPolygon(gfx::regularPolygon({0, 8.5f}, 2.0f, 6, 0.0f), palette::kText);
    // badge with the type mark
    glPushMatrix();
    glTranslatef(0.0f, -3.0f, 0.0f);
    gfx::fillPolygon(gfx::regularPolygon({0, 0}, 8.0f, 14, 0.0f), palette::kBackground.withAlpha(0.88f));
    gfx::strokePolygon(gfx::regularPolygon({0, 0}, 8.0f, 14, 0.0f), c, 1.2f);
    pickupSymbol(p.type, c);
    glPopMatrix();
    glPopMatrix();
}

}  // namespace

void drawPickups(const World& w) {
    for (const Pickup& p : w.pickups) {
        if (!p.alive) continue;
        glPushMatrix();
        glTranslatef(p.position.x, p.position.y, 0.0f);
        if (p.type == PickupType::Drumstick) {
            drawDrumstick(p);
        } else {
            drawGift(p);
        }
        glPopMatrix();
    }
}

void drawBossTelegraph(const World& w) {
    const float timer = w.bossBrain.attackTimer;
    if (timer > boss::kTelegraphTime) return;
    for (const Enemy& e : w.enemies) {
        if (e.type != EnemyType::Boss || !e.alive || e.state == EnemyState::Entering) continue;
        const float k = clampf(1.0f - timer / boss::kTelegraphTime, 0.0f, 1.0f);
        const Vec2 muzzle = e.position + Vec2{0.0f, -55.0f};
        gfx::radialGlow(muzzle, 12.0f + 46.0f * k, palette::kEnemy.withAlpha(0.35f + 0.5f * k));
        if (w.bossBrain.pattern % 4 == 2) {  // core barrage: show the danger lines
            for (const float offset : {-55.0f, 0.0f, 55.0f}) {
                dashedLine(muzzle + Vec2{offset, 0.0f}, w.core.position,
                           palette::kEnemy.withAlpha(0.2f + 0.4f * k));
            }
        }
    }
}

void drawParticles(const World& w) {
    gfx::setAdditive(true);
    for (const Particle& p : w.particles.particles()) {
        const float k = clampf(1.0f - p.life / p.maxLife, 0.0f, 1.0f);
        if (p.streak) {
            gfx::line(p.position, p.position - p.velocity * 0.035f, p.color.withAlpha(k), 1.8f);
        } else {
            gfx::pointSize(p.size * (0.4f + 0.6f * k));
            gfx::setColor(p.color.withAlpha(k));
            glBegin(GL_POINTS);
            glVertex2f(p.position.x, p.position.y);
            glEnd();
        }
    }
    for (const Shockwave& s : w.particles.shockwaves()) {
        const float k = clampf(1.0f - s.life / s.maxLife, 0.0f, 1.0f);
        const Point c = toPoint(s.center);
        const std::vector<Point> ring = midpointCircle(c.x, c.y, static_cast<int>(s.radius));
        gfx::points(ring, s.color.withAlpha(0.18f * k), 9.0f);
        gfx::points(ring, s.color.withAlpha(k), 2.2f);
    }
    gfx::setAdditive(false);

    for (const Popup& p : w.particles.popups()) {
        const float k = clampf(1.0f - p.life / p.maxLife, 0.0f, 1.0f);
        gfx::glowText(p.position.x, p.position.y, p.height, p.text, p.color.withAlpha(k),
                      gfx::Align::Center, 1.6f);
    }
}

void drawPreview(const World& w, const DrawingTool& tool, const Vec2& mouse, float time) {
    Color color = palette::kLaser;
    if (tool.weapon == WeaponType::Shield) color = palette::kShield;
    if (tool.weapon == WeaponType::Missile) color = palette::kMissile;

    if (tool.weapon == WeaponType::Laser && tool.dragging) laserPreview(w, tool, mouse);
    if (tool.weapon == WeaponType::Shield && tool.dragging) shieldPreview(w, tool, mouse);
    if (tool.weapon == WeaponType::Missile && !tool.controlPoints.empty()) {
        missilePreview(w, tool, mouse, time);
    }
    reticle(mouse, color, time);
}

}  // namespace effects
}  // namespace raster
