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
constexpr float kPi = 3.14159265f;

std::vector<Vec2> ellipsePoly(float cx, float cy, float rx, float ry, int n = 14) {
    std::vector<Vec2> v;
    v.reserve(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(n);
        v.push_back({cx + rx * std::cos(a), cy + ry * std::sin(a)});
    }
    return v;
}

// Cheaper than neonShape: translucent fill plus a plain outline.
void softShape(const std::vector<Vec2>& shape, const Color& color, float fillAlpha = 0.4f,
               float width = 1.2f) {
    gfx::fillPolygon(shape, color.withAlpha(fillAlpha));
    gfx::strokePolygon(shape, color, width);
}

void chickenEye(float x, float y, float r, float open, const Color& white) {
    glPushMatrix();
    glTranslatef(x, y, 0.0f);
    glScalef(1.0f, open, 1.0f);
    gfx::fillPolygon(ellipsePoly(0, 0, r, r, 10), white);
    gfx::fillPolygon(ellipsePoly(0, -r * 0.28f, r * 0.52f, r * 0.52f, 8), palette::kBackground);
    gfx::fillPolygon(ellipsePoly(-r * 0.2f, r * 0.1f, r * 0.2f, r * 0.2f, 6), palette::kWhite);
    glPopMatrix();
}

// Wing for the right side (side = +1) or left side (-1); flap in degrees.
void chickenWing(float side, float flapDeg, const Color& color, float size) {
    glPushMatrix();
    glTranslatef(side * 9.0f * size, 0.0f, 0.0f);
    glScalef(side * size, size, 1.0f);
    glRotatef(flapDeg, 0.0f, 0.0f, 1.0f);
    softShape({{0, 5}, {8, 11}, {17, 5}, {19, -3}, {13, -8}, {7, -11}, {1, -6}}, color, 0.45f, 1.4f);
    gfx::line({3, 1}, {14, 1}, color.withAlpha(0.7f), 1.0f);
    gfx::line({2, -3}, {11, -5}, color.withAlpha(0.7f), 1.0f);
    glPopMatrix();
}

struct BirdLook {
    float bodyRx = 11.0f;
    float eyeR = 3.2f;
    float flapSpeed = 9.0f;
    float flapAmp = 22.0f;
    float wingSize = 1.0f;
    float combSize = 1.0f;
};

// Front view of a space chicken in design units (body radius about 15, y up).
void chickenBody(const Enemy& e, const Color& color, const Color& beakColor, const Color& combColor,
                 const BirdLook& look, float eyeOpen) {
    const float flap = look.flapAmp * std::sin(e.age * look.flapSpeed + e.phase);
    chickenWing(1.0f, flap, color, look.wingSize);
    chickenWing(-1.0f, flap, color, look.wingSize);

    // feet
    for (const float s : {-1.0f, 1.0f}) {
        const Vec2 top{s * 4.5f, -12.0f};
        gfx::line(top, {s * 4.5f, -17.0f}, beakColor, 1.5f);
        gfx::line({s * 4.5f, -17.0f}, {s * 8.0f, -19.5f}, beakColor, 1.2f);
        gfx::line({s * 4.5f, -17.0f}, {s * 4.5f, -20.0f}, beakColor, 1.2f);
        gfx::line({s * 4.5f, -17.0f}, {s * 1.0f, -19.5f}, beakColor, 1.2f);
    }
    // body and head
    softShape(ellipsePoly(0, -3.0f, look.bodyRx, 11.5f, 16), color, 0.38f, 1.6f);
    gfx::fillPolygon(ellipsePoly(0, -6.0f, look.bodyRx * 0.55f, 6.0f, 10), color.withAlpha(0.35f));
    softShape(ellipsePoly(0, 6.5f, 8.5f, 7.5f, 14), color, 0.45f, 1.6f);
    // comb (three bumps) and wattle
    const float c = look.combSize;
    softShape({{-5 * c, 12.5f}, {-5.5f * c, 17 * c + 1.0f}, {-2 * c, 15 * c}, {0, 19 * c + 1.0f},
               {2 * c, 15 * c}, {5.5f * c, 17 * c + 1.0f}, {5 * c, 12.5f}},
              combColor, 0.7f, 1.2f);
    softShape({{-1.6f, -0.5f}, {1.6f, -0.5f}, {0.0f, -5.5f}}, combColor, 0.7f, 1.0f);
    // beak, pointing down at the player
    softShape({{-3.0f, 4.5f}, {3.0f, 4.5f}, {0.0f, -0.5f}}, beakColor, 0.9f, 1.0f);
    // eyes
    chickenEye(-4.0f, 8.0f, look.eyeR, eyeOpen, palette::kText);
    chickenEye(4.0f, 8.0f, look.eyeR, eyeOpen, palette::kText);
}

void drawChicken(const Enemy& e, const Color& color) {
    const Color combColor = mix(palette::kMissile, palette::kWhite, e.hitFlash * 0.85f);
    const Color beakColor = mix(mix(palette::kStriker, palette::kWhite, 0.2f), palette::kWhite,
                                e.hitFlash * 0.85f);
    const float s = e.radius / 15.0f;
    const float bob = (e.state == EnemyState::Formation ? 1.6f : 0.6f) *
                      std::sin(e.age * 4.0f + e.phase);
    const float blinkClock = std::fmod(e.age + e.phase * 1.7f, 3.3f);
    const float eyeOpen = blinkClock > 3.15f ? 0.12f : 1.0f;
    float lean = 0.0f;
    if (e.state != EnemyState::Formation) {
        lean = -clampf(e.velocity.x / 200.0f, -1.0f, 1.0f) * 28.0f;
    }

    glPushMatrix();
    glTranslatef(0.0f, bob * s, 0.0f);
    glRotatef(lean, 0.0f, 0.0f, 1.0f);
    glScalef(s, s, 1.0f);

    BirdLook look;
    switch (e.type) {
        case EnemyType::Scout:
            look.eyeR = 4.2f;
            look.flapSpeed = 19.0f;
            look.flapAmp = 30.0f;
            look.wingSize = 0.85f;
            chickenBody(e, color, beakColor, combColor, look, eyeOpen);
            break;
        case EnemyType::Striker: {
            look.flapSpeed = 10.0f;
            chickenBody(e, color, beakColor, combColor, look, eyeOpen);
            // helmet dome + cyan visor
            softShape({{-9, 8}, {-8, 14}, {-3, 17}, {3, 17}, {8, 14}, {9, 8}, {6, 11}, {-6, 11}},
                      palette::kTextDim, 0.7f, 1.2f);
            gfx::fillPolygon({{-8, 6.2f}, {8, 6.2f}, {7, 10.2f}, {-7, 10.2f}},
                             palette::kLaser.withAlpha(0.55f));
            gfx::strokePolygon({{-8, 6.2f}, {8, 6.2f}, {7, 10.2f}, {-7, 10.2f}}, palette::kLaser, 1.0f);
            chickenEye(-3.6f, 8.2f, 2.2f, eyeOpen, palette::kText);
            chickenEye(3.6f, 8.2f, 2.2f, eyeOpen, palette::kText);
            // egg being laid
            const float lay = clampf((0.9f - e.fireCooldown) / 0.9f, 0.0f, 1.0f);
            if (lay > 0.0f) {
                gfx::fillPolygon(ellipsePoly(0, -16.0f - 3.0f * lay, 3.0f * lay + 1.0f,
                                             4.0f * lay + 1.0f, 8),
                                 palette::kText.withAlpha(0.9f));
            }
            break;
        }
        case EnemyType::Tank: {
            look.bodyRx = 13.5f;
            look.flapSpeed = 5.0f;
            look.flapAmp = 12.0f;
            look.wingSize = 1.0f;
            look.combSize = 1.25f;
            chickenBody(e, color, beakColor, combColor, look, eyeOpen);
            // armour: shoulder pads, chest plate, helmet crest, angry brows
            for (const float sd : {-1.0f, 1.0f}) {
                softShape({{sd * 9, 4}, {sd * 18, 2}, {sd * 19, -6}, {sd * 11, -8}}, palette::kTextDim, 0.65f, 1.4f);
                gfx::line({sd * 1.5f, 11.0f}, {sd * 7.0f, 9.0f}, palette::kBackground, 2.0f);
            }
            softShape({{-8, -1}, {8, -1}, {10, -8}, {0, -13}, {-10, -8}}, palette::kTextDim, 0.6f, 1.4f);
            gfx::line({0, -2}, {0, -11}, palette::kText.withAlpha(0.6f), 1.0f);
            softShape({{-6, 14}, {-3, 20}, {0, 15}, {3, 20}, {6, 14}}, palette::kTextDim, 0.7f, 1.2f);
            break;
        }
        case EnemyType::Diver: {
            look.flapSpeed = 6.0f;
            look.flapAmp = 8.0f;
            look.wingSize = 0.95f;
            // rocket flame behind (above) the bird
            const float fl = 1.0f + 0.3f * std::sin(e.age * 40.0f + e.phase);
            gfx::setAdditive(true);
            gfx::fillPolygon({{-5, 15}, {5, 15}, {0, 15 + 17 * fl}}, palette::kStriker.withAlpha(0.8f));
            gfx::fillPolygon({{-2.6f, 15}, {2.6f, 15}, {0, 15 + 9 * fl}}, palette::kText.withAlpha(0.9f));
            gfx::setAdditive(false);
            chickenBody(e, color, beakColor, combColor, look, eyeOpen);
            // swept-back wings: extra fins pointing up
            for (const float sd : {-1.0f, 1.0f}) {
                softShape({{sd * 9, 2}, {sd * 18, 14}, {sd * 11, 12}, {sd * 7, 7}}, color, 0.5f, 1.2f);
            }
            // aviator goggles
            gfx::line({-8.5f, 8.0f}, {8.5f, 8.0f}, palette::kBackground, 1.8f);
            for (const float sd : {-1.0f, 1.0f}) {
                gfx::fillPolygon(ellipsePoly(sd * 4.0f, 8.0f, 3.9f, 3.9f, 10), palette::kLaser.withAlpha(0.45f));
                gfx::strokePolygon(ellipsePoly(sd * 4.0f, 8.0f, 3.9f, 3.9f, 10), palette::kLaser, 1.3f);
            }
            gfx::fillPolygon(ellipsePoly(-4.0f, 7.0f, 1.2f, 1.2f, 6), palette::kBackground);
            gfx::fillPolygon(ellipsePoly(4.0f, 7.0f, 1.2f, 1.2f, 6), palette::kBackground);
            break;
        }
        case EnemyType::Boss:
            break;
    }
    glPopMatrix();
}

void drawBossModel(const Enemy& e, const Color& color) {
    const float hp = e.health / e.maxHealth;
    const bool rage = hp < 0.5f;
    const Color metal = palette::kTextDim;
    const Color combColor = mix(palette::kMissile, palette::kWhite, e.hitFlash * 0.85f);
    const Color beakColor = mix(palette::kStriker, palette::kWhite, e.hitFlash * 0.85f);
    const Color eyeColor = rage ? palette::kEnemy : palette::kLaser;

    glPushMatrix();
    if (rage) {  // shaking with fury
        glTranslatef(1.8f * std::sin(e.age * 61.0f), 1.3f * std::cos(e.age * 53.0f), 0.0f);
    }
    gfx::radialGlow({0, 0}, 150.0f, (rage ? palette::kEnemy : color).withAlpha(rage ? 0.26f : 0.18f));

    // steam from the shoulder vents when enraged
    if (rage) {
        gfx::setAdditive(true);
        for (int i = 0; i < 6; ++i) {
            const float t = std::fmod(e.age * 0.9f + static_cast<float>(i) * 0.17f, 1.0f);
            const float side = (i % 2 == 0) ? -1.0f : 1.0f;
            gfx::radialGlow({side * (34.0f + 8.0f * std::sin(t * 6.0f + static_cast<float>(i))), 42.0f + t * 60.0f},
                            7.0f + t * 14.0f, palette::kText.withAlpha(0.35f * (1.0f - t)));
        }
        gfx::setAdditive(false);
    }

    // mechanical wings: four feather blades each, slowly flapping
    const float flap = (rage ? 14.0f : 8.0f) * std::sin(e.age * (rage ? 7.0f : 3.0f));
    for (const float side : {-1.0f, 1.0f}) {
        glPushMatrix();
        glScalef(side, 1.0f, 1.0f);
        glTranslatef(52.0f, 6.0f, 0.0f);
        glRotatef(flap, 0.0f, 0.0f, 1.0f);
        for (int k = 0; k < 4; ++k) {
            glPushMatrix();
            glRotatef(38.0f - 22.0f * static_cast<float>(k), 0.0f, 0.0f, 1.0f);
            const float len = 50.0f - 4.0f * static_cast<float>(k);
            neonShape({{0, 7}, {len, 8}, {len + 8, 0}, {len, -8}, {0, -7}}, color, 0.3f);
            gfx::line({10, 0}, {len - 4, 0}, color.withAlpha(0.6f), 1.0f);
            glPopMatrix();
        }
        glPopMatrix();
    }

    // cannons around y = -55 (the muzzles the boss controller fires from)
    for (const float x : {-55.0f, 0.0f, 55.0f}) {
        neonShape({{x - 8, -40}, {x + 8, -40}, {x + 6, -64}, {x - 6, -64}}, metal, 0.5f);
        gfx::fillRect(x - 8.0f, -52.0f, 16.0f, 3.0f, color.withAlpha(0.8f));
        const float charge = 0.6f + 0.4f * std::sin(e.age * 6.0f + x);
        gfx::radialGlow({x, -64.0f}, 10.0f, (rage ? palette::kEnemy : palette::kMissile).withAlpha(0.8f * charge));
    }

    // armoured body, rivets and a spinning reactor gear
    neonShape({{-42, -44}, {42, -44}, {62, -20}, {62, 12}, {40, 42}, {-40, 42}, {-62, 12}, {-62, -20}}, color, 0.35f);
    neonShape({{-30, -30}, {30, -30}, {44, -10}, {44, 8}, {28, 28}, {-28, 28}, {-44, 8}, {-44, -10}}, metal, 0.18f);
    for (const float sd : {-1.0f, 1.0f}) {
        for (int i = 0; i < 3; ++i) {
            gfx::radialGlow({sd * 52.0f, -12.0f + 12.0f * static_cast<float>(i)}, 3.0f, palette::kText.withAlpha(0.7f));
        }
    }
    glPushMatrix();
    glTranslatef(0.0f, -6.0f, 0.0f);
    glRotatef(-e.age * (rage ? 80.0f : 35.0f), 0.0f, 0.0f, 1.0f);
    neonShape(gfx::regularPolygon({0, 0}, 20.0f, 6, 0.0f), color, 0.45f);
    glPopMatrix();
    gfx::radialGlow({0, -6}, 18.0f, (rage ? palette::kEnemy : palette::kMissile).withAlpha(0.8f));

    // head, crown-like comb, beak
    neonShape({{-24, 36}, {24, 36}, {29, 54}, {17, 66}, {-17, 66}, {-29, 54}}, color, 0.4f);
    const Color combGlow = combColor;
    neonShape({{-24, 64}, {-28, 90}, {-14, 76}, {-7, 100}, {0, 80}, {7, 100}, {14, 76}, {28, 90}, {24, 64}},
              combGlow, 0.55f);
    neonShape({{-10, 54}, {10, 54}, {0, 33}}, beakColor, 0.85f);
    gfx::line({-6, 58}, {-20, 62}, palette::kBackground, 2.5f);  // heavy brows
    gfx::line({6, 58}, {20, 62}, palette::kBackground, 2.5f);

    // glowing eyes
    const float pulse = 1.0f + 0.12f * std::sin(e.age * (rage ? 12.0f : 4.0f));
    for (const float sd : {-1.0f, 1.0f}) {
        const Vec2 c{sd * 14.0f, 52.0f};
        gfx::radialGlow(c, 17.0f * pulse, eyeColor.withAlpha(0.85f));
        gfx::fillPolygon(ellipsePoly(c.x, c.y, 6.0f, 5.0f, 10), mix(eyeColor, palette::kWhite, rage ? 0.15f : 0.7f));
        gfx::fillPolygon(ellipsePoly(c.x, c.y - 1.5f, 2.2f, 2.8f, 6), palette::kBackground);
    }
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

    glPushMatrix();
    glTranslatef(e.position.x, e.position.y, 0.0f);
    gfx::radialGlow({0, 0}, e.radius * 2.1f, base.withAlpha(0.15f));
    if (e.type == EnemyType::Boss) {
        drawBossModel(e, color);
    } else {
        drawChicken(e, color);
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
