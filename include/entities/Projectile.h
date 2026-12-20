#pragma once
// Projectile.h - straight-flying bullets, both friendly and hostile.

#include <array>

#include "core/Config.h"
#include "math/Vec2.h"

namespace raster {

struct Projectile {
    Vec2 position;
    Vec2 previousPosition;  // start of this frame's swept path
    Vec2 velocity;
    float radius = config::kBulletRadius;
    float damage = 1.0f;
    int pierce = 0;              // extra enemies this bullet can still pass through
    std::array<int, 4> hitIds{};  // enemies already hit, so none is hit twice
    int hits = 0;
    bool fromPlayer = true;
    bool alive = true;

    void update(float dt) {
        previousPosition = position;
        position += velocity * dt;
        constexpr float kMargin = 60.0f;
        if (position.x < -kMargin || position.x > config::kWorldWidth + kMargin ||
            position.y < -kMargin || position.y > config::kWorldHeight + kMargin) {
            alive = false;
        }
    }
};

inline Projectile makeProjectile(const Vec2& from, const Vec2& velocity, bool fromPlayer) {
    Projectile p;
    p.position = p.previousPosition = from;
    p.velocity = velocity;
    p.fromPlayer = fromPlayer;
    p.radius = fromPlayer ? config::kBulletRadius : config::kEnemyBulletRadius;
    p.damage = fromPlayer ? config::kBulletDamage : config::kEnemyBulletPlayerDamage;
    return p;
}

}  // namespace raster
