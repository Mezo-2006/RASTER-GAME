#include "graphics/SceneRenderer.h"

#include <GL/freeglut.h>

#include <cmath>
#include <random>
#include <vector>

#include "core/Config.h"
#include "graphics/Renderer.h"
#include "math/Color.h"

namespace raster {
namespace scene {

namespace {

struct Star {
    Vec2 position;
    float depth;  // 0 = far, 1 = near
    float phase;
};

// Built once with a fixed seed so the sky is identical every run.
const std::vector<Star>& starfield() {
    static const std::vector<Star> stars = [] {
        std::mt19937 rng(1337);
        std::uniform_real_distribution<float> unit(0.0f, 1.0f);
        std::vector<Star> result(230);
        for (Star& s : result) {
            s.position = {unit(rng) * config::kWorldWidth, unit(rng) * config::kWorldHeight};
            s.depth = std::pow(unit(rng), 2.0f);
            s.phase = unit(rng) * 2.0f * kPi;
        }
        return result;
    }();
    return stars;
}

// A filled hull with a translucent interior and a glowing outline.
void neonShape(const std::vector<Vec2>& shape, const Color& color, float fillAlpha = 0.28f) {
    gfx::fillPolygon(shape, color.withAlpha(fillAlpha));
    gfx::glowPolygon(shape, color, 1.6f);
}

// Dashed ring made of arcs; used for decorative core rings.
void segmentedRing(float radius, int segments, float coverage, const Color& color, float width) {
    const float sector = 360.0f / static_cast<float>(segments);
    gfx::lineWidth(width);
    gfx::setColor(color);
    for (int s = 0; s < segments; ++s) {
        glBegin(GL_LINE_STRIP);
        for (int i = 0; i <= 10; ++i) {
            const float a = sector * (static_cast<float>(s) + coverage * static_cast<float>(i) / 10.0f);
            const Vec2 p = fromAngleDegrees(a) * radius;
            glVertex2f(p.x, p.y);
        }
        glEnd();
    }
}

// OVERMIND: a hierarchy of rotating blade ring, armoured hull, side pods and eye.
void drawBossModel(const Enemy& e, const Color& color) {
    const float hp = e.health / e.maxHealth;
    const float rage = hp < 0.5f ? 2.2f : 1.0f;
    gfx::radialGlow({0, 0}, 150.0f, color.withAlpha(0.18f));

    glPushMatrix();  // blade ring
    glRotatef(e.age * 22.0f * rage, 0.0f, 0.0f, 1.0f);
    for (int i = 0; i < 8; ++i) {
        glPushMatrix();
        glRotatef(45.0f * static_cast<float>(i), 0.0f, 0.0f, 1.0f);
        neonShape({{62, -9}, {92, 0}, {62, 9}, {70, 0}}, color, 0.35f);
        glPopMatrix();
    }
    gfx::glowPolygon(gfx::regularPolygon({0, 0}, 66.0f, 24, 0.0f), color.withAlpha(0.5f), 1.0f);
    glPopMatrix();

    for (const float side : {-1.0f, 1.0f}) {  // mirrored weapon pods
        glPushMatrix();
        glScalef(side, 1.0f, 1.0f);
        glTranslatef(58.0f, -6.0f + 4.0f * std::sin(e.age * 2.4f), 0.0f);
        neonShape({{-10, 22}, {26, 14}, {32, -12}, {10, -34}, {-6, -16}}, color, 0.3f);
        gfx::radialGlow({10, -30}, 12.0f, palette::kText.withAlpha(0.8f));
        glPopMatrix();
    }

    neonShape(gfx::regularPolygon({0, 0}, 50.0f, 8, 22.5f), color, 0.35f);
    glPushMatrix();
    glRotatef(-e.age * 35.0f * rage, 0.0f, 0.0f, 1.0f);
    neonShape(gfx::regularPolygon({0, 0}, 34.0f, 6, 0.0f), color, 0.4f);
    glPopMatrix();

    glPushMatrix();  // pulsing eye
    const float pulse = 1.0f + 0.12f * std::sin(e.age * 5.0f * rage);
    glScalef(pulse, pulse, 1.0f);
    gfx::radialGlow({0, 0}, 30.0f, palette::kMissile.withAlpha(0.9f));
    neonShape({{0, 15}, {7, 0}, {0, -15}, {-7, 0}}, palette::kText, 0.9f);
    glPopMatrix();
}

}  // namespace

void drawBackground(float time) {
    // Vertical gradient and two soft nebulae.
    gfx::gradientRect(0, 0, config::kWorldWidth, config::kWorldHeight,
                      hexColor(0x0A0F26), palette::kBackground);
    gfx::radialGlow({220.0f, 520.0f}, 420.0f, palette::kShield.withAlpha(0.09f));
    gfx::radialGlow({1080.0f, 300.0f}, 380.0f, palette::kMissile.withAlpha(0.055f));
    gfx::radialGlow({640.0f, 40.0f}, 460.0f, palette::kCore.withAlpha(0.07f));

    // Parallax starfield: nearer stars are larger and fall faster.
    gfx::setAdditive(true);
    for (const Star& s : starfield()) {
        const float speed = 6.0f + 46.0f * s.depth;
        float y = std::fmod(s.position.y - time * speed, config::kWorldHeight);
        if (y < 0.0f) y += config::kWorldHeight;
        const float twinkle = 0.65f + 0.35f * std::sin(time * 2.2f + s.phase);
        gfx::pointSize(1.0f + 2.2f * s.depth);
        gfx::setColor(palette::kText.withAlpha((0.22f + 0.6f * s.depth) * twinkle));
        glBegin(GL_POINTS);
        glVertex2f(s.position.x, y);
        glEnd();
    }
    gfx::setAdditive(false);

    // Perspective-inspired floor grid converging on a vanishing point.
    constexpr float kHorizon = 300.0f;
    const Vec2 vanishing{config::kWorldWidth * 0.5f, 430.0f};
    gfx::lineWidth(1.0f);
    glBegin(GL_LINES);
    for (int i = -14; i <= 14; ++i) {
        const float bottomX = vanishing.x + static_cast<float>(i) * 118.0f;
        const float t = kHorizon / vanishing.y;  // fraction of the way to the vanishing point
        gfx::setColor(palette::kShield.withAlpha(0.20f));
        glVertex2f(bottomX, 0.0f);
        gfx::setColor(palette::kShield.withAlpha(0.0f));
        glVertex2f(lerpf(bottomX, vanishing.x, t), kHorizon);
    }
    const float scroll = std::fmod(time * 0.35f, 1.0f);
    for (int i = 0; i < 11; ++i) {
        // y = horizon / depth gives the spacing of equally spaced lines seen in perspective.
        const float depth = 1.0f + (static_cast<float>(i) + 1.0f - scroll) * 0.55f;
        const float y = kHorizon * (1.25f / depth) - 38.0f;
        if (y < 0.0f || y > kHorizon) continue;
        gfx::setColor(palette::kShield.withAlpha(0.20f * (1.0f - y / kHorizon)));
        glVertex2f(0.0f, y);
        glVertex2f(config::kWorldWidth, y);
    }
    glEnd();
}

void drawArenaBorder(float time) {
    const float pulse = 0.55f + 0.2f * std::sin(time * 1.6f);
    const Color c = palette::kLaser.withAlpha(pulse);
    constexpr float m = 5.0f;
    const float r = config::kWorldWidth - m;
    const float t = config::kWorldHeight - m;
    constexpr float k = 20.0f;  // chamfered corners
    gfx::glowPolygon({{m + k, m}, {r - k, m}, {r, m + k}, {r, t - k},
                      {r - k, t}, {m + k, t}, {m, t - k}, {m, m + k}},
                     c.withAlpha(pulse * 0.55f), 1.2f);
}

void drawShipIcon(float x, float y, float scale) {
    glPushMatrix();
    glTranslatef(x, y, 0.0f);
    glScalef(scale, scale, 1.0f);
    neonShape({{0, 16}, {13, -10}, {0, -4}, {-13, -10}}, palette::kLaser, 0.45f);
    glPopMatrix();
}

// Player hierarchy (each level isolated by glPushMatrix / glPopMatrix):
//   Player (translate)
//   |- Hull group (bank rotation)
//      |- Engine -> Exhaust animation (translate, scale)
//      |- Left wing  (translate, mirror scale, flap rotation)
//      |- Right wing (translate, flap rotation)
//      |- Main body
//      |- Rotating turret (translate, rotate)
//   |- Health indicator (does not bank)
void drawPlayer(const Player& p) {
    if (!p.alive()) return;
    const bool blink = p.invulnerable > 0.4f && std::fmod(p.time, 0.18f) < 0.07f;
    const float alpha = blink ? 0.35f : 1.0f;
    const Color hull = palette::kLaser.withAlpha(alpha);
    const Color trim = palette::kText.withAlpha(alpha);

    glPushMatrix();  // ---- Player
    glTranslatef(p.position.x, p.position.y, 0.0f);
    gfx::radialGlow({0.0f, -4.0f}, 58.0f, palette::kLaser.withAlpha(0.13f * alpha));

    glPushMatrix();  // ---- Hull group
    glRotatef(p.bank, 0.0f, 0.0f, 1.0f);

    glPushMatrix();  // ---- Engine
    glTranslatef(0.0f, -22.0f, 0.0f);
    neonShape({{-8, 2}, {8, 2}, {6, -5}, {-6, -5}}, palette::kShield.withAlpha(alpha), 0.6f);
    glPushMatrix();  // -------- Exhaust animation
    glTranslatef(0.0f, -5.0f, 0.0f);
    const float flicker = 1.0f + 0.25f * std::sin(p.time * 43.0f) + 0.15f * std::sin(p.time * 71.0f);
    glScalef(1.0f, flicker, 1.0f);
    gfx::setAdditive(true);
    glBegin(GL_TRIANGLES);
    gfx::setColor(palette::kLaser.withAlpha(0.85f * alpha));
    glVertex2f(-6.0f, 0.0f);
    glVertex2f(6.0f, 0.0f);
    gfx::setColor(palette::kShield.withAlpha(0.0f));
    glVertex2f(0.0f, -24.0f);
    gfx::setColor(palette::kText.withAlpha(0.9f * alpha));
    glVertex2f(-2.5f, 0.0f);
    glVertex2f(2.5f, 0.0f);
    gfx::setColor(palette::kLaser.withAlpha(0.0f));
    glVertex2f(0.0f, -13.0f);
    glEnd();
    gfx::setAdditive(false);
    glPopMatrix();  // exhaust
    glPopMatrix();  // engine

    // ---- Wings: one model, mirrored with glScalef for the left side.
    const float flap = 6.0f * std::sin(p.time * 3.2f);
    for (const float side : {-1.0f, 1.0f}) {
        glPushMatrix();
        glTranslatef(side * 10.0f, -4.0f, 0.0f);
        glScalef(side, 1.0f, 1.0f);
        glRotatef(flap, 0.0f, 0.0f, 1.0f);
        neonShape({{0, 7}, {30, -10}, {34, -22}, {20, -16}, {0, -13}}, hull, 0.25f);
        gfx::line({6, -4}, {26, -13}, palette::kShield.withAlpha(alpha), 2.0f);
        gfx::radialGlow({32.0f, -20.0f}, 7.0f, palette::kMissile.withAlpha(0.8f * alpha));
        glPopMatrix();
    }

    // ---- Main body
    gfx::fillPolygon({{0, 34}, {9, 12}, {13, -12}, {7, -22}, {-7, -22}, {-13, -12}, {-9, 12}},
                     hexColor(0x0B1B3A, 0.95f * alpha));
    gfx::glowPolygon({{0, 34}, {9, 12}, {13, -12}, {7, -22}, {-7, -22}, {-13, -12}, {-9, 12}},
                     hull, 1.8f);
    gfx::line({-9, -16}, {0, -8}, trim.withAlpha(0.5f * alpha), 1.0f);
    gfx::line({9, -16}, {0, -8}, trim.withAlpha(0.5f * alpha), 1.0f);

    // ---- Rotating turret
    glPushMatrix();
    glTranslatef(0.0f, 6.0f, 0.0f);
    glRotatef(p.turretAngle - 90.0f - p.bank, 0.0f, 0.0f, 1.0f);  // cancel the bank
    glTranslatef(0.0f, -p.recoil, 0.0f);
    neonShape({{-3.5f, 6}, {3.5f, 6}, {2.5f, 32}, {-2.5f, 32}}, trim, 0.55f);
    gfx::fillPolygon(gfx::regularPolygon({0, 0}, 9.0f, 8, 22.5f), hexColor(0x10244C, alpha));
    gfx::glowPolygon(gfx::regularPolygon({0, 0}, 9.0f, 8, 22.5f), trim, 1.4f);
    gfx::radialGlow({0.0f, 32.0f}, 8.0f, palette::kLaser.withAlpha(0.7f * alpha));
    glPopMatrix();  // turret

    glPopMatrix();  // hull group

    // ---- Health indicator: five segments under the ship.
    const int lit = static_cast<int>(std::ceil(p.health / config::kPlayerMaxHealth * 5.0f));
    const Color healthColor = p.health > 35.0f ? palette::kCore : palette::kEnemy;
    for (int i = 0; i < 5; ++i) {
        const float x = -27.0f + static_cast<float>(i) * 11.0f;
        gfx::fillRect(x, -50.0f, 9.0f, 4.0f, healthColor.withAlpha(i < lit ? 0.9f : 0.15f));
    }
    if (p.invulnerable > 0.4f) {
        glScalef(1.0f + 0.04f * std::sin(p.time * 12.0f), 1.0f, 1.0f);
        gfx::glowPolygon(gfx::regularPolygon({0, -2}, 47.0f, 18, p.time * 60.0f),
                         palette::kLaser.withAlpha(0.35f), 1.0f);
    }
    glPopMatrix();  // player
}

void drawEnergyCore(const EnergyCore& core) {
    const float health = core.health / config::kCoreMaxHealth;
    const Color healthy = mix(palette::kEnemy, palette::kCore, clampf(health * 1.6f, 0.0f, 1.0f));
    const Color color = mix(healthy, palette::kWhite, core.damageFlash * 0.7f);
    const float pulse = 1.0f + 0.07f * std::sin(core.time * 3.4f);

    glPushMatrix();
    glTranslatef(core.position.x, core.position.y, 0.0f);

    if (core.destroyed()) {  // broken husk
        gfx::strokePolygon(gfx::regularPolygon({0, 0}, 24.0f, 6, 17.0f),
                           palette::kEnemy.withAlpha(0.35f), 2.0f);
        glPopMatrix();
        return;
    }

    gfx::radialGlow({0, 0}, 105.0f * pulse, color.withAlpha(0.20f + 0.3f * core.damageFlash));

    glPushMatrix();  // pulsating heart
    glScalef(pulse, pulse, 1.0f);
    neonShape(gfx::regularPolygon({0, 0}, 21.0f, 6, core.time * 25.0f), color, 0.35f);
    neonShape(gfx::regularPolygon({0, 0}, 11.0f, 6, -core.time * 55.0f), palette::kText, 0.75f);
    gfx::radialGlow({0, 0}, 24.0f, color.withAlpha(0.65f));
    glPopMatrix();

    // Rotating outer rings, each with its own speed and direction.
    glPushMatrix();
    glRotatef(core.time * 40.0f, 0.0f, 0.0f, 1.0f);
    segmentedRing(config::kCoreRadius, 3, 0.72f, color, 2.5f);
    glPopMatrix();

    glPushMatrix();
    glRotatef(-core.time * 26.0f, 0.0f, 0.0f, 1.0f);
    segmentedRing(config::kCoreRadius + 11.0f, 8, 0.45f, color.withAlpha(0.7f), 1.5f);
    for (int i = 0; i < 4; ++i) {  // orbiting nodes
        glPushMatrix();
        glRotatef(90.0f * static_cast<float>(i), 0.0f, 0.0f, 1.0f);
        glTranslatef(config::kCoreRadius + 11.0f, 0.0f, 0.0f);
        gfx::radialGlow({0, 0}, 7.0f, color.withAlpha(0.9f));
        glPopMatrix();
    }
    glPopMatrix();

    // Integrity arc: shrinks as the core is damaged.
    gfx::lineWidth(3.0f);
    gfx::setColor(color.withAlpha(0.9f));
    glBegin(GL_LINE_STRIP);
    for (int i = 0; i <= 40; ++i) {
        const float a = 90.0f + 360.0f * health * static_cast<float>(i) / 40.0f;
        const Vec2 v = fromAngleDegrees(a) * (config::kCoreRadius + 19.0f);
        glVertex2f(v.x, v.y);
    }
    glEnd();
    glPopMatrix();
}

void drawEnemy(const Enemy& e) {
    Color base = palette::kEnemy;
    if (e.type == EnemyType::Striker) base = palette::kStriker;
    if (e.type == EnemyType::Tank) base = palette::kTank;
    if (e.type == EnemyType::Diver) base = palette::kDiver;
    const Color color = mix(base, palette::kWhite, e.hitFlash * 0.85f);
    const float throb = std::sin(e.age * 5.0f + e.phase);

    glPushMatrix();
    glTranslatef(e.position.x, e.position.y, 0.0f);
    gfx::radialGlow({0, 0}, e.radius * 2.1f, base.withAlpha(0.15f));
    // Models point along +X, so the heading angle can be used directly.
    glRotatef(e.heading, 0.0f, 0.0f, 1.0f);

    switch (e.type) {
        case EnemyType::Scout: {  // slim dart
            neonShape({{16, 0}, {-11, 13}, {-4, 0}, {-11, -13}}, color);
            gfx::radialGlow({-2, 0}, 6.0f, color);
            break;
        }
        case EnemyType::Striker: {  // hexagon gunship with two cannons
            neonShape(gfx::regularPolygon({-2, 0}, 14.0f, 6, 0.0f), color);
            for (const float side : {-1.0f, 1.0f}) {
                glPushMatrix();
                glScalef(1.0f, side, 1.0f);
                neonShape({{-6, 12}, {20, 13}, {20, 17}, {-12, 20}}, color, 0.4f);
                glPopMatrix();
            }
            gfx::radialGlow({6, 0}, 8.0f + throb, palette::kText.withAlpha(0.7f));
            break;
        }
        case EnemyType::Tank: {  // armoured octagon
            neonShape(gfx::regularPolygon({0, 0}, 26.0f, 8, 22.5f), color, 0.22f);
            neonShape(gfx::regularPolygon({0, 0}, 16.0f, 8, 22.5f), color, 0.45f);
            for (int i = 0; i < 4; ++i) {
                glPushMatrix();
                glRotatef(90.0f * static_cast<float>(i) + 45.0f, 0.0f, 0.0f, 1.0f);
                neonShape({{19, -6}, {30, -4}, {30, 4}, {19, 6}}, color, 0.5f);
                glPopMatrix();
            }
            gfx::radialGlow({0, 0}, 10.0f + 2.0f * throb, color);
            break;
        }
        case EnemyType::Diver: {  // long spearhead with swept fins
            neonShape({{23, 0}, {0, 8}, {-15, 0}, {0, -8}}, color, 0.4f);
            for (const float side : {-1.0f, 1.0f}) {
                glPushMatrix();
                glScalef(1.0f, side, 1.0f);
                glRotatef(5.0f * throb, 0.0f, 0.0f, 1.0f);
                neonShape({{4, 6}, {-18, 18}, {-9, 5}}, color, 0.3f);
                glPopMatrix();
            }
            gfx::radialGlow({-15, 0}, 9.0f + 3.0f * throb, color);
            break;
        }
        case EnemyType::Boss:
            // Counter the heading so the boss stays upright, then build it up.
            glRotatef(-e.heading, 0.0f, 0.0f, 1.0f);
            drawBossModel(e, color);
            break;
    }
    glPopMatrix();

    // Damage bar for tougher enemies (not rotated).
    if (e.type != EnemyType::Boss && e.maxHealth > 2.0f && e.health < e.maxHealth) {
        gfx::bar(e.position.x - 20.0f, e.position.y + e.radius + 7.0f, 40.0f, 4.0f,
                 e.health / e.maxHealth, base);
    }
}

}  // namespace scene
}  // namespace raster
