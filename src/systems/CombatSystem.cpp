#include "systems/CombatSystem.h"

#include <algorithm>

#include "core/World.h"
#include "systems/CollisionSystem.h"

// Nothing here erases from a container. Objects are only flagged as dead and the
// World removes them after every system has finished iterating.

namespace raster {
namespace combat {

namespace {

// Enemy fire is stopped by the first shield whose boundary it crosses.
bool blockedByShield(World& world, Projectile& shot) {
    for (Shield& shield : world.shields) {
        if (shield.expired()) continue;
        if (!shield.blocks(shot.previousPosition, shot.position, shot.radius)) continue;
        shield.absorb(1);
        if (world.upgrades.has(UpgradeId::MirrorShield)) {  // turn it into a player bullet
            shot.fromPlayer = true;
            shot.velocity = shot.velocity * -1.6f;
            shot.damage = 2.0f;
        } else {
            shot.alive = false;
        }
        world.sounds.push(Sound::ShieldHit);
        ++world.stats.projectilesBlocked;
        world.particles.burst(shot.position, palette::kShield, 14, 190.0f, 0.4f);
        world.particles.shockwave(shot.position, palette::kShield, 22.0f, 0.25f);
        return true;
    }
    return false;
}

void playerShot(World& world, Projectile& shot) {
    for (Enemy& e : world.enemies) {
        if (!e.alive) continue;
        if (!collision::sweptCircleCollision(shot.previousPosition, shot.position, shot.radius,
                                             e.previousPosition, e.position, e.radius)) {
            continue;
        }
        const auto seen = shot.hitIds.begin() + shot.hits;
        if (std::find(shot.hitIds.begin(), seen, e.id) != seen) continue;
        if (shot.pierce > 0 && shot.hits < static_cast<int>(shot.hitIds.size())) {
            shot.hitIds[static_cast<size_t>(shot.hits++)] = e.id;
            --shot.pierce;
        } else {
            shot.alive = false;
        }
        world.particles.burst(shot.position, palette::kLaser, 5, 140.0f, 0.25f);
        world.damageEnemy(e, shot.damage);
        return;  // one bullet damages one enemy
    }
}

void enemyShot(World& world, Projectile& shot) {
    if (blockedByShield(world, shot)) return;

    Player& player = world.player;
    if (player.alive() &&
        collision::sweptCircleCollision(shot.previousPosition, shot.position, shot.radius,
                                        player.previousPosition, player.position,
                                        config::kPlayerRadius)) {
        shot.alive = false;
        world.damagePlayer(shot.damage);
        return;
    }
    if (!world.core.destroyed() &&
        collision::segmentCircleCollision(shot.previousPosition, shot.position,
                                          world.core.position,
                                          config::kCoreRadius + shot.radius)) {
        shot.alive = false;
        world.damageCore(config::kEnemyBulletCoreDamage);
    }
}

void enemyBodies(World& world) {
    for (Enemy& e : world.enemies) {
        if (!e.alive) continue;

        // Diving enemies can be stopped by a shield.
        if (e.state == EnemyState::Diving && e.contactCooldown <= 0.0f) {
            for (Shield& shield : world.shields) {
                if (shield.expired() || !shield.blocks(e.previousPosition, e.position, e.radius)) continue;
                shield.absorb(config::kShieldRamCost);
                world.sounds.push(Sound::ShieldHit);
                e.contactCooldown = 0.8f;
                e.state = EnemyState::Returning;
                world.particles.shockwave(e.position, palette::kShield, 40.0f);
                world.damageEnemy(e, 2.0f);
                break;
            }
            if (!e.alive || e.state != EnemyState::Diving) continue;
        }

        // Enemy reaches the energy core.
        if (e.type != EnemyType::Boss && !world.core.destroyed() &&
            collision::circleCircleCollision(e.position, e.radius, world.core.position,
                                             config::kCoreRadius)) {
            world.damageCore(statsFor(e.type).coreDamage);
            world.destroyEnemy(e, false);
            continue;
        }

        // Enemy rams the player.
        Player& player = world.player;
        if (player.alive() && player.invulnerable <= 0.0f && e.contactCooldown <= 0.0f &&
            collision::circleCircleCollision(e.position, e.radius, player.position,
                                             config::kPlayerRadius)) {
            e.contactCooldown = 1.0f;
            world.damagePlayer(config::kRamPlayerDamage);
            if (e.type != EnemyType::Boss) world.damageEnemy(e, 3.0f);
        }
    }
}

}  // namespace

void updateMissiles(World& world, float dt) {
    for (BezierMissile& m : world.missiles) {
        if (!m.alive) continue;
        float remaining = config::kMissileSpeed * dt;
        while (m.alive && remaining > 0.0f) {
            const float step = std::min(remaining, config::kMissileMaxStep);
            remaining -= step;
            m.advance(step);

            for (Enemy& e : world.enemies) {
                if (e.alive && collision::segmentCircleCollision(m.previousPosition, m.position,
                                                                 e.position,
                                                                 e.radius + config::kMissileRadius)) {
                    world.explodeMissile(m, &e);
                    break;
                }
            }
            if (m.alive && m.arrived()) world.explodeMissile(m, nullptr);
        }
        if (m.alive) {
            world.particles.trail(m.position, m.tangent() * -60.0f, palette::kMissile, 5.0f, 0.35f);
        }
    }
}

void resolveCollisions(World& world) {
    for (Projectile& shot : world.projectiles) {
        if (!shot.alive) continue;
        if (shot.fromPlayer) {
            playerShot(world, shot);
        } else {
            enemyShot(world, shot);
        }
    }
    enemyBodies(world);
}

}  // namespace combat
}  // namespace raster
