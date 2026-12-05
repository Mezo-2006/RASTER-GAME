#include "core/World.h"

#include <algorithm>

#include "systems/BossController.h"
#include "systems/CombatSystem.h"

namespace raster {

namespace {
// Erase-remove idiom: the only place where entities leave their containers.
template <typename T, typename Predicate>
void eraseIf(std::vector<T>& items, Predicate predicate) {
    items.erase(std::remove_if(items.begin(), items.end(), predicate), items.end());
}
}  // namespace

World::World() { reset(); }

void World::reset() {
    player = Player{};
    core = EnergyCore{};
    enemies.clear();
    projectiles.clear();
    lasers.clear();
    shields.clear();
    missiles.clear();
    particles.clear();
    energy.reset();
    score.reset();
    waves = WaveManager{};
    bossBrain = BossBrain{};
    stats = RunStats{};
    time = shake = redFlash = slowMotion = 0.0f;
    message.clear();
    messageTime = 0.0f;
    lastLaser.reset();
    lastCurve.reset();
    coreDestructionShown_ = false;
    startWave(1);
}

void World::startWave(int wave) {
    enemies.clear();
    projectiles.clear();
    bossBrain = BossBrain{};
    waves.start(wave);
    notify("WAVE " + std::to_string(waves.wave()) + "  -  " + waves.spec().name, palette::kText, 2.4f);
}

void World::update(float dt, const PlayerIntent& intent) {
    time += dt;
    shake = std::max(0.0f, shake - dt * 2.2f);
    redFlash = std::max(0.0f, redFlash - dt * 2.0f);
    messageTime = std::max(0.0f, messageTime - dt);
    if (!defeated()) stats.playTime += dt;

    energy.update(dt);
    score.update(dt);
    core.update(dt);
    updateShooting(dt, intent);

    if (!defeated()) {
        waves.update(dt, enemies, player.position, core.position, rng);
    }
    updateEnemies(dt);
    boss::update(*this, dt);

    for (Projectile& p : projectiles) p.update(dt);
    for (Laser& l : lasers) l.age += dt;
    for (Shield& s : shields) s.update(dt);

    combat::updateMissiles(*this, dt);
    combat::resolveCollisions(*this);

    particles.update(dt);
    removeDead();
}

void World::updateShooting(float dt, const PlayerIntent& intent) {
    if (!player.alive()) return;
    player.update(dt, intent.moveAxis, intent.aim);

    if (intent.firing && player.fireCooldown <= 0.0f) {
        const Vec2 velocity = fromAngleDegrees(player.turretAngle) * config::kBulletSpeed;
        projectiles.push_back(makeProjectile(player.muzzle(), velocity, true));
        player.fireCooldown = config::kFireCooldown;
        player.recoil = 5.0f;
        ++stats.shotsFired;
    }
    // Engine trail while moving.
    if (intent.moveAxis != 0.0f) {
        particles.trail(player.position + Vec2{0.0f, -32.0f}, {-intent.moveAxis * 80.0f, -70.0f},
                        palette::kShield, 4.0f, 0.3f);
    }
}

void World::updateEnemies(float dt) {
    EnemyContext context;
    context.formationTime = time;
    context.playerPosition = player.position;
    context.corePosition = core.position;
    context.speedMultiplier = waves.spec().speedMultiplier;

    std::uniform_real_distribution<float> jitter(-7.0f, 7.0f);
    std::uniform_real_distribution<float> spread(0.7f, 1.4f);

    for (Enemy& e : enemies) {
        updateEnemy(e, dt, context);

        // Strikers shoot at the player while holding formation.
        if (e.type == EnemyType::Striker && e.state == EnemyState::Formation && player.alive()) {
            e.fireCooldown -= dt;
            if (e.fireCooldown <= 0.0f) {
                const float angle = angleDegrees(player.position - e.position) + jitter(rng);
                projectiles.push_back(makeProjectile(
                    e.position + Vec2{0.0f, -18.0f},
                    fromAngleDegrees(angle) * config::kEnemyBulletSpeed, false));
                e.fireCooldown = waves.spec().fireInterval * spread(rng);
            }
        }
        // A diver that missed everything leaves the arena and comes back from the top.
        if (e.position.y < -50.0f) {
            e.position = e.previousPosition = {e.position.x, config::kWorldHeight + 40.0f};
            e.state = EnemyState::Returning;
        }
    }
}

// ------------------------------------------------------------------- weapons

ActionResult World::fireLaser(const Vec2& from, const Vec2& to) {
    if (distance(from, to) < config::kLaserMinLength) {
        notify("DRAG A LONGER LINE TO FIRE THE LASER", palette::kTextDim);
        return ActionResult::TooShort;
    }
    if (!energy.trySpend(config::kLaserCost)) {
        notify("NOT ENOUGH ENERGY  -  LASER NEEDS 20", palette::kEnemy);
        return ActionResult::NotEnoughEnergy;
    }
    Laser laser = makeLaser(from, to);
    ++stats.lasersFired;

    // Damage is applied exactly once, here: one pass over the enemies means no
    // enemy can be hit twice by the same laser, however long it stays visible.
    for (Enemy& e : enemies) {
        if (e.alive && laser.hits(e.position, e.radius)) {
            particles.burst(e.position, palette::kLaser, 16, 240.0f, 0.45f);
            damageEnemy(e, config::kLaserDamage);
        }
    }
    for (size_t i = 0; i < laser.pixels.size(); i += 22) {
        particles.burst(toVec2(laser.pixels[i]), palette::kLaser, 1, 90.0f, 0.4f);
    }
    shake = std::max(shake, 0.18f);
    lastLaser = laser;
    lasers.push_back(std::move(laser));
    return ActionResult::Ok;
}

ActionResult World::raiseShield(const Vec2& center, float dragDistance) {
    const int radius = clampShieldRadius(dragDistance);
    const float cost = shieldCost(radius);
    if (static_cast<int>(shields.size()) >= config::kMaxActiveShields) {
        notify("SHIELD LIMIT REACHED  -  3 ACTIVE", palette::kShield);
        return ActionResult::LimitReached;
    }
    if (!energy.trySpend(cost)) {
        notify("NOT ENOUGH ENERGY  -  SHIELD NEEDS " + std::to_string(static_cast<int>(cost)),
               palette::kEnemy);
        return ActionResult::NotEnoughEnergy;
    }
    shields.push_back(makeShield(center, radius));
    ++stats.shieldsRaised;
    particles.shockwave(center, palette::kShield, static_cast<float>(radius) * 1.15f);
    return ActionResult::Ok;
}

ActionResult World::launchMissile(const std::array<Vec2, 4>& control) {
    if (!energy.trySpend(config::kMissileCost)) {
        notify("NOT ENOUGH ENERGY  -  MISSILE NEEDS 35", palette::kEnemy);
        return ActionResult::NotEnoughEnergy;
    }
    missiles.push_back(makeMissile(control));
    lastCurve = control;
    ++stats.missilesLaunched;
    particles.burst(control[0], palette::kMissile, 18, 170.0f, 0.4f);
    return ActionResult::Ok;
}

// -------------------------------------------------------------------- events

void World::damageEnemy(Enemy& enemy, float amount) {
    if (enemy.alive && enemy.applyDamage(amount)) destroyEnemy(enemy, true);
}

void World::destroyEnemy(Enemy& enemy, bool awardScore) {
    if (!enemy.alive) return;
    enemy.alive = false;
    const bool isBoss = enemy.type == EnemyType::Boss;
    const Color color = enemy.type == EnemyType::Tank ? palette::kTank : palette::kEnemy;

    particles.burst(enemy.position, color, isBoss ? 220 : 28, isBoss ? 520.0f : 280.0f,
                    isBoss ? 1.5f : 0.65f);
    particles.shockwave(enemy.position, color, isBoss ? 340.0f : enemy.radius * 3.0f,
                        isBoss ? 1.1f : 0.4f);
    if (isBoss) {
        shake = 1.0f;
        slowMotion = 1.4f;
        notify("OVERMIND DESTROYED", palette::kCore, 3.0f);
        // Its shots dissolve with it (flagged only; removed after all loops).
        for (Projectile& p : projectiles) {
            if (!p.fromPlayer) p.alive = false;
        }
    }
    if (awardScore) {
        ++stats.enemiesDestroyed;
        const int points = score.addKill(statsFor(enemy.type).score);
        particles.popup(enemy.position, "+" + std::to_string(points), palette::kText,
                        isBoss ? 28.0f : 11.0f);
    }
}

void World::damageCore(float amount) {
    if (core.destroyed()) return;
    core.damage(amount);
    shake = std::max(shake, 0.75f);
    redFlash = std::max(redFlash, 0.6f);
    particles.burst(core.position, palette::kCore, 30, 260.0f, 0.7f);

    if (core.destroyed() && !coreDestructionShown_) {
        coreDestructionShown_ = true;
        particles.burst(core.position, palette::kCore, 260, 560.0f, 1.6f);
        particles.shockwave(core.position, palette::kCore, 520.0f, 1.3f);
        particles.shockwave(core.position, palette::kWhite, 300.0f, 0.8f);
        shake = 1.0f;
        slowMotion = 1.2f;
        notify("CORE DESTROYED", palette::kEnemy, 3.0f);
    } else if (core.health <= 25.0f) {
        notify("WARNING  -  CORE CRITICAL", palette::kEnemy);
    }
}

void World::damagePlayer(float amount) {
    if (!player.alive() || player.invulnerable > 0.0f) return;
    const bool lostLife = player.damage(amount);
    shake = std::max(shake, 0.35f);
    redFlash = std::max(redFlash, 0.35f);
    particles.burst(player.position, palette::kLaser, 18, 220.0f, 0.5f);
    if (lostLife) {
        particles.burst(player.position, palette::kText, 90, 380.0f, 1.0f);
        particles.shockwave(player.position, palette::kLaser, 150.0f, 0.7f);
        notify(player.alive() ? "SHIP LOST  -  " + std::to_string(player.lives) + " REMAINING"
                              : "ALL SHIPS LOST",
               palette::kEnemy, 2.2f);
    }
}

void World::explodeMissile(BezierMissile& missile, Enemy* directHit) {
    if (!missile.alive) return;
    missile.alive = false;
    const Vec2 at = missile.position;

    particles.burst(at, palette::kMissile, 70, 400.0f, 0.8f);
    particles.shockwave(at, palette::kMissile, config::kMissileBlastRadius, 0.45f);
    particles.shockwave(at, palette::kWhite, config::kMissileBlastRadius * 0.55f, 0.25f);
    shake = std::max(shake, 0.4f);

    if (directHit != nullptr) damageEnemy(*directHit, config::kMissileDirectDamage);
    for (Enemy& e : enemies) {
        // The direct target already took its damage; others get splash damage.
        if (&e == directHit || !e.alive) continue;
        if (distance(at, e.position) <= config::kMissileBlastRadius + e.radius * 0.5f) {
            damageEnemy(e, config::kMissileSplashDamage);
        }
    }
    for (Projectile& p : projectiles) {  // the blast also clears enemy fire
        if (!p.fromPlayer && distance(at, p.position) <= config::kMissileBlastRadius) p.alive = false;
    }
}

void World::notify(const std::string& text, const Color& color, float seconds) {
    message = text;
    messageColor = color;
    messageTime = seconds;
}

void World::removeDead() {
    eraseIf(enemies, [](const Enemy& e) { return !e.alive; });
    eraseIf(projectiles, [](const Projectile& p) { return !p.alive; });
    eraseIf(lasers, [](const Laser& l) { return l.finished(); });
    eraseIf(missiles, [](const BezierMissile& m) { return !m.alive; });
    for (const Shield& s : shields) {
        if (s.expired()) {
            for (size_t i = 0; i < s.pixels.size(); i += 14) {
                particles.burst(toVec2(s.pixels[i]), palette::kShield, 1, 80.0f, 0.5f);
            }
        }
    }
    eraseIf(shields, [](const Shield& s) { return s.expired(); });
}

}  // namespace raster
