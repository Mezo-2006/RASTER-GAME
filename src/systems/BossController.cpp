#include "systems/BossController.h"

#include <vector>

#include "core/World.h"

namespace raster {
namespace boss {

namespace {

void fire(World& world, const Vec2& from, float angleDeg, float speed) {
    world.projectiles.push_back(makeProjectile(from, fromAngleDegrees(angleDeg) * speed, false));
}

// Pattern 0: ring burst across the lower half-plane.
void radialBurst(World& world, const Vec2& from, bool enraged) {
    const int count = enraged ? 17 : 12;
    for (int i = 0; i < count; ++i) {
        fire(world, from, 195.0f + 150.0f * static_cast<float>(i) / static_cast<float>(count - 1),
             config::kEnemyBulletSpeed * 0.8f);
    }
}

// Pattern 1: a fan aimed at the player.
void aimedFan(World& world, const Vec2& from, bool enraged) {
    const float aim = angleDegrees(world.player.position - from);
    const int half = enraged ? 3 : 2;
    for (int i = -half; i <= half; ++i) {
        fire(world, from, aim + 7.0f * static_cast<float>(i), config::kEnemyBulletSpeed * 1.15f);
    }
}

// Pattern 2: three cannons bombard the core - this is what shields are for.
void coreBarrage(World& world, const Vec2& from) {
    for (const float offset : {-55.0f, 0.0f, 55.0f}) {
        const Vec2 muzzle = from + Vec2{offset, 0.0f};
        fire(world, muzzle, angleDegrees(world.core.position - muzzle), config::kEnemyBulletSpeed);
    }
}

// Pattern 3: launch divers. Collected first so the enemy list is not resized
// while the caller still holds a reference into it.
void summonDivers(World& world, const Vec2& from, std::vector<Enemy>& reinforcements) {
    for (const float offset : {-90.0f, 90.0f}) {
        const Vec2 at = from + Vec2{offset, -30.0f};
        Enemy diver = makeEnemy(world.waves.takeId(), EnemyType::Diver, at, offset);
        beginDive(diver, world.core.position);
        reinforcements.push_back(diver);
        world.particles.shockwave(at, palette::kDiver, 45.0f);
    }
}

}  // namespace

void update(World& world, float dt) {
    std::vector<Enemy> reinforcements;
    for (const Enemy& e : world.enemies) {
        if (!e.alive || e.type != EnemyType::Boss || e.state == EnemyState::Entering) continue;

        world.bossBrain.attackTimer -= dt;
        if (world.bossBrain.attackTimer > 0.0f) continue;

        const bool enraged = e.health < e.maxHealth * 0.5f;
        const Vec2 muzzle = e.position + Vec2{0.0f, -55.0f};
        switch (world.bossBrain.pattern % 4) {
            case 0: radialBurst(world, muzzle, enraged); break;
            case 1: aimedFan(world, muzzle, enraged); break;
            case 2: coreBarrage(world, muzzle); break;
            default: summonDivers(world, e.position, reinforcements); break;
        }
        world.sounds.push(Sound::EnemyShoot);
        ++world.bossBrain.pattern;
        world.bossBrain.attackTimer = enraged ? 2.2f : 3.1f;
    }
    world.enemies.insert(world.enemies.end(), reinforcements.begin(), reinforcements.end());
}

}  // namespace boss
}  // namespace raster
