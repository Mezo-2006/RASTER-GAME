#include "entities/Enemy.h"

#include <cmath>

#include "core/Config.h"
#include "graphics/RasterAlgorithms.h"

namespace raster {

const EnemyStats& statsFor(EnemyType type) {
    //                                health              radius dive  coreDmg score
    static const EnemyStats scout   = {1.0f,               15.0f, 330.0f, 6.0f,  100};
    static const EnemyStats striker = {2.0f,               19.0f, 200.0f, 8.0f,  150};
    static const EnemyStats tank    = {7.0f,               26.0f,  38.0f, 25.0f, 300};
    static const EnemyStats diver   = {2.0f,               17.0f, 250.0f, 12.0f, 200};
    static const EnemyStats boss    = {config::kBossHealth, 74.0f, 0.0f,  0.0f,  5000};

    switch (type) {
        case EnemyType::Scout: return scout;
        case EnemyType::Striker: return striker;
        case EnemyType::Tank: return tank;
        case EnemyType::Diver: return diver;
        case EnemyType::Boss: return boss;
    }
    return scout;
}

const char* enemyName(EnemyType type) {
    switch (type) {
        case EnemyType::Scout: return "SCOUT";
        case EnemyType::Striker: return "STRIKER";
        case EnemyType::Tank: return "TANK";
        case EnemyType::Diver: return "DIVER";
        case EnemyType::Boss: return "OVERMIND";
    }
    return "?";
}

bool Enemy::applyDamage(float amount) {
    if (!alive) return false;  // already destroyed: never score twice
    health -= amount;
    hitFlash = 1.0f;
    if (health > 0.0f) return false;
    health = 0.0f;
    alive = false;
    return true;
}

Enemy makeEnemy(int id, EnemyType type, const Vec2& slot, float phase) {
    const EnemyStats& s = statsFor(type);
    Enemy e;
    e.id = id;
    e.type = type;
    e.slot = slot;
    e.position = e.previousPosition = slot;
    e.health = e.maxHealth = s.health;
    e.radius = s.radius;
    e.phase = phase;
    e.fireCooldown = 1.2f + std::fmod(phase * 1.7f, 2.5f);
    return e;
}

Vec2 formationOffset(EnemyType type, float t, float phase) {
    if (type == EnemyType::Boss) {
        return {360.0f * std::sin(t * 0.38f), 22.0f * std::sin(t * 1.1f)};
    }
    // Common sway: every enemy uses the same x term, so the block moves together.
    Vec2 offset{90.0f * std::sin(t * 0.7f), 8.0f * std::sin(t * 1.9f + phase)};
    if (type == EnemyType::Scout) {  // scouts are nervous and fast
        offset.x += 16.0f * std::sin(t * 3.4f + phase);
        offset.y += 12.0f * std::cos(t * 2.8f + phase);
    }
    return offset;
}

void beginEntry(Enemy& e, const Vec2& start) {
    const float side = start.x < config::kWorldWidth * 0.5f ? 1.0f : -1.0f;
    // A swooping cubic Bezier from off-screen into the slot.
    e.entryPath = {start,
                   Vec2{start.x + side * 420.0f, start.y - 330.0f},
                   Vec2{e.slot.x - side * 160.0f, e.slot.y - 190.0f},
                   e.slot};
    e.entryT = 0.0f;
    e.state = EnemyState::Entering;
    e.position = e.previousPosition = start;
}

void beginDive(Enemy& e, const Vec2& target) {
    e.state = EnemyState::Diving;
    e.diveTarget = target;
    e.age = 0.0f;
    e.velocity = normalized(target - e.position) * statsFor(e.type).diveSpeed;
}

namespace {

void updateDive(Enemy& e, float dt, const EnemyContext& ctx) {
    const float speed = statsFor(e.type).diveSpeed * ctx.speedMultiplier;

    if (e.type == EnemyType::Scout) {
        // Swoop: steer towards the player until level with them, then fly through.
        if (e.position.y > ctx.playerPosition.y + 90.0f) {
            const Vec2 desired = normalized(ctx.playerPosition - e.position) * speed;
            e.velocity = lerp(e.velocity, desired, clampf(dt * 2.2f, 0.0f, 1.0f));
        }
        e.position += e.velocity * dt;
        if (e.position.y < 110.0f) e.state = EnemyState::Returning;
        return;
    }

    // Divers, tanks and strikers head for their target (normally the core).
    const Vec2 direction = normalized(e.diveTarget - e.position, {0.0f, -1.0f});
    Vec2 step = direction * speed;
    if (e.type == EnemyType::Diver) {
        const Vec2 side{-direction.y, direction.x};  // perpendicular weave
        step += side * (110.0f * std::sin(e.age * 6.0f + e.phase));
    }
    e.velocity = step;
    e.position += step * dt;
}

}  // namespace

void updateEnemy(Enemy& e, float dt, const EnemyContext& ctx) {
    e.previousPosition = e.position;
    e.age += dt;
    e.hitFlash = clampf(e.hitFlash - dt * 6.0f, 0.0f, 1.0f);
    if (e.contactCooldown > 0.0f) e.contactCooldown -= dt;

    const Vec2 home = e.slot + formationOffset(e.type, ctx.formationTime, e.phase);

    switch (e.state) {
        case EnemyState::Entering: {
            e.entryT += dt / config::kEntryDuration;
            std::array<Vec2, 4> path = e.entryPath;
            path[3] = home;  // aim at the moving slot, so arrival is seamless
            e.position = evaluateBezier(path[0], path[1], path[2], path[3], e.entryT);
            if (e.entryT >= 1.0f) e.state = EnemyState::Formation;
            break;
        }
        case EnemyState::Formation:
            e.position = home;
            break;
        case EnemyState::Diving:
            updateDive(e, dt, ctx);
            break;
        case EnemyState::Returning: {
            const Vec2 toHome = home - e.position;
            const float step = 260.0f * ctx.speedMultiplier * dt;
            if (length(toHome) <= step) {
                e.position = home;
                e.state = EnemyState::Formation;
            } else {
                e.position += normalized(toHome) * step;
            }
            break;
        }
    }

    // Face the direction of motion while flying, face downwards in formation.
    const Vec2 motion = e.position - e.previousPosition;
    const bool flying = e.state != EnemyState::Formation && lengthSquared(motion) > 0.01f;
    const float target = flying ? angleDegrees(motion) : -90.0f;
    const float difference = std::remainder(target - e.heading, 360.0f);
    e.heading += difference * clampf(dt * 8.0f, 0.0f, 1.0f);
}

}  // namespace raster
