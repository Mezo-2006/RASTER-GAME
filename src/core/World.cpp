#include "core/World.h"

#include <algorithm>
#include <cmath>

#include "systems/BossController.h"
#include "systems/CombatSystem.h"

namespace raster {

namespace {
// Erase-remove idiom: the only place where entities leave their containers.
template <typename T, typename Predicate>
void eraseIf(std::vector<T>& items, Predicate predicate) {
    items.erase(std::remove_if(items.begin(), items.end(), predicate), items.end());
}

int coinsFor(EnemyType type) {
    switch (type) {
        case EnemyType::Scout: return 1;
        case EnemyType::Striker: return 2;
        case EnemyType::Diver: return 2;
        case EnemyType::Tank: return 4;
        case EnemyType::Boss: return 30;
    }
    return 1;
}

Vec2 rotated(const Vec2& v, float degrees) {
    const Vec2 axis = fromAngleDegrees(degrees);
    return {v.x * axis.x - v.y * axis.y, v.x * axis.y + v.y * axis.x};
}

// Reflection of p about the line through a and b.
Vec2 mirrored(const Vec2& p, const Vec2& a, const Vec2& b) {
    const Vec2 axis = normalized(b - a);
    const Vec2 along = a + axis * dot(p - a, axis);
    return along * 2.0f - p;
}
}  // namespace

World::World() { reset(); }

void World::reset(GameMode mode) {
    player = Player{};
    core = EnergyCore{};
    enemies.clear();
    projectiles.clear();
    lasers.clear();
    shields.clear();
    missiles.clear();
    pickups.clear();
    particles.clear();
    energy = EnergySystem{};
    score.reset();
    waves = WaveManager{mode};
    if (mode == GameMode::Hardcore) player.lives = 1;
    upgrades = Upgrades{};
    bank = waveCoins = 0;
    overdrive = 0.0f;
    phoenixUsed = false;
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
    pickups.clear();
    waveCoins = 0;
    bossBrain = BossBrain{};
    waves.start(wave);
    notify("WAVE " + std::to_string(waves.wave()) + "  -  " + waves.spec().name, palette::kText, 2.4f);
    sounds.push(Sound::WaveStart);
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
    updatePickups(dt);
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
        const Vec2 direction = fromAngleDegrees(player.turretAngle);
        const Vec2 side{-direction.y, direction.x};
        const int barrels = 1 + upgrades.level(UpgradeId::TwinCannon);
        for (int i = 0; i < barrels; ++i) {
            const float offset = static_cast<float>(i) - static_cast<float>(barrels - 1) * 0.5f;
            Projectile shot = makeProjectile(player.muzzle() + side * (offset * 14.0f),
                                             direction * config::kBulletSpeed, true);
            shot.damage += static_cast<float>(upgrades.level(UpgradeId::HeavyRounds));
            shot.pierce = 2 * upgrades.level(UpgradeId::PiercingRounds);
            projectiles.push_back(shot);
        }
        const float rate = (1.0f + 0.15f * static_cast<float>(upgrades.level(UpgradeId::RapidLoader))) *
                           (overdrive > 0.0f ? 2.0f : 1.0f);
        player.fireCooldown = config::kFireCooldown / rate;
        sounds.push(Sound::Shoot);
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
                sounds.push(Sound::EnemyShoot);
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

// --------------------------------------------------------- coins and upgrades

void World::updatePickups(float dt) {
    overdrive = std::max(0.0f, overdrive - dt);
    for (Pickup& p : pickups) {
        p.update(dt);
        if (p.alive && player.alive() && distance(p.position, player.position) <= config::kPickupReach) {
            p.alive = false;
            collect(p);
        }
    }
}

void World::dropLoot(const Enemy& enemy) {
    waveCoins += coinsFor(enemy.type);
    if (enemy.type == EnemyType::Boss) {  // a feast
        for (int i = 0; i < 12; ++i) {
            const float k = static_cast<float>(i);
            pickups.push_back({enemy.position + Vec2{(k - 5.5f) * 34.0f, 40.0f * std::sin(k * 2.1f)},
                               PickupType::Drumstick, 0.0f, true});
        }
        return;
    }
    const int giftChance = config::kGiftChance * (enemy.type == EnemyType::Tank ? 3 : 1);
    const int roll = static_cast<int>(rng() % 100);
    if (roll < giftChance) {
        const unsigned gifts = static_cast<unsigned>(PickupType::Count) - 1;
        pickups.push_back({enemy.position, static_cast<PickupType>(1 + rng() % gifts), 0.0f, true});
    } else if (roll < giftChance + config::kDrumstickChance) {
        pickups.push_back({enemy.position, PickupType::Drumstick, 0.0f, true});
    }
}

void World::collect(const Pickup& pickup) {
    std::string text;
    Color color = palette::kCore;
    switch (pickup.type) {
        case PickupType::Drumstick:
            ++waveCoins;
            score.addBonus(50);
            text = "YUM +1";
            color = palette::kStriker;
            break;
        case PickupType::Repair:
            player.health = std::min(player.health + 30.0f, player.maxHealth);
            text = "+30 HULL";
            break;
        case PickupType::Energy:
            energy.add(40.0f);
            text = "+40 ENERGY";
            color = palette::kShield;
            break;
        case PickupType::Overdrive:
            overdrive = config::kOverdriveTime;
            text = "OVERDRIVE";
            color = palette::kMissile;
            break;
        case PickupType::CorePatch:
            core.repair(10.0f);
            text = "+10 CORE";
            break;
        case PickupType::Coins:
        case PickupType::Count:
            waveCoins += 5;
            text = "+5 COINS";
            color = palette::kLaser;
            break;
    }
    sounds.push(pickup.type == PickupType::Drumstick ? Sound::Munch : Sound::Pickup);
    particles.popup(pickup.position, text, color, 13.0f);
    particles.shockwave(pickup.position, color, 48.0f);
}

int World::coinsToDrop() const {
    float coins = static_cast<float>(waveCoins + config::kWaveCoins);
    coins *= 1.0f + 0.25f * static_cast<float>(upgrades.level(UpgradeId::CoinMagnet));
    if (waves.mode() == GameMode::Hardcore) coins *= 2.0f;
    return static_cast<int>(std::lround(coins));
}

float World::energyCost(float base) const {
    return std::round(base * (1.0f - 0.12f * static_cast<float>(upgrades.level(UpgradeId::LeanRaster))));
}

float World::missileBlastRadius() const {
    return config::kMissileBlastRadius *
           (1.0f + 0.25f * static_cast<float>(upgrades.level(UpgradeId::BigPayload)));
}

float World::missileDamage(bool direct) const {
    return (direct ? config::kMissileDirectDamage : config::kMissileSplashDamage) +
           2.0f * static_cast<float>(upgrades.level(UpgradeId::BigPayload));
}

// Passive upgrades are read where they matter; this handles the immediate part.
void World::applyUpgrade(UpgradeId id) {
    upgrades.add(id);
    switch (id) {
        case UpgradeId::HullPlating:
            player.maxHealth += 25.0f;
            player.health = std::min(player.health + 25.0f, player.maxHealth);
            break;
        case UpgradeId::PowerCells: energy.raiseMaximum(20.0f); break;
        case UpgradeId::QuickCharge: energy.raiseRegen(0.25f); break;
        case UpgradeId::Thrusters: player.speed += config::kPlayerSpeed * 0.12f; break;
        case UpgradeId::CorePatch: core.repair(30.0f); break;
        case UpgradeId::SpareShip: ++player.lives; break;
        default: break;
    }
}

// ------------------------------------------------------------------- weapons

ActionResult World::fireLaser(const Vec2& from, const Vec2& to) {
    if (distance(from, to) < config::kLaserMinLength) {
        notify("DRAG A LONGER LINE TO FIRE THE LASER", palette::kTextDim);
        return ActionResult::TooShort;
    }
    const float cost = energyCost(config::kLaserCost);
    if (!energy.trySpend(cost)) {
        sounds.push(Sound::Denied);
        notify("NOT ENOUGH ENERGY  -  LASER NEEDS " + std::to_string(static_cast<int>(cost)),
               palette::kEnemy);
        return ActionResult::NotEnoughEnergy;
    }
    ++stats.lasersFired;
    castBeam(from, to);
    lastLaser = lasers.back();
    if (upgrades.has(UpgradeId::PrismLaser)) {
        castBeam(from, from + rotated(to - from, 8.0f));
        castBeam(from, from + rotated(to - from, -8.0f));
    }
    sounds.push(Sound::LaserBeam);
    shake = std::max(shake, 0.18f);
    return ActionResult::Ok;
}

void World::castBeam(const Vec2& from, const Vec2& to) {
    const float wide = static_cast<float>(upgrades.level(UpgradeId::WideBeam));
    Laser laser = makeLaser(from, to);
    laser.halfWidth += 4.0f * wide;
    std::vector<Vec2> killed;

    // Damage is applied exactly once, here: one pass over the enemies means no
    // enemy can be hit twice by the same laser, however long it stays visible.
    for (Enemy& e : enemies) {
        if (e.alive && laser.hits(e.position, e.radius)) {
            particles.burst(e.position, palette::kLaser, 16, 240.0f, 0.45f);
            damageEnemy(e, config::kLaserDamage + 2.0f * wide);
            if (!e.alive) killed.push_back(e.position);
        }
    }
    if (upgrades.has(UpgradeId::SupernovaLine)) {  // explosions do not chain further
        for (const Vec2& at : killed) {
            particles.shockwave(at, palette::kWhite, 100.0f, 0.4f);
            particles.burst(at, palette::kLaser, 24, 320.0f, 0.5f);
            for (Enemy& e : enemies) {
                if (e.alive && distance(at, e.position) <= 100.0f + e.radius * 0.5f) damageEnemy(e, 3.0f);
            }
        }
    }
    for (size_t i = 0; i < laser.pixels.size(); i += 22) {
        particles.burst(toVec2(laser.pixels[i]), palette::kLaser, 1, 90.0f, 0.4f);
    }
    lasers.push_back(std::move(laser));
}

ActionResult World::raiseShield(const Vec2& center, float dragDistance) {
    const int radius = clampShieldRadius(dragDistance);
    const float cost = energyCost(shieldCost(radius));
    if (static_cast<int>(shields.size()) >= config::kMaxActiveShields) {
        sounds.push(Sound::Denied);
        notify("SHIELD LIMIT REACHED  -  3 ACTIVE", palette::kShield);
        return ActionResult::LimitReached;
    }
    if (!energy.trySpend(cost)) {
        sounds.push(Sound::Denied);
        notify("NOT ENOUGH ENERGY  -  SHIELD NEEDS " + std::to_string(static_cast<int>(cost)),
               palette::kEnemy);
        return ActionResult::NotEnoughEnergy;
    }
    Shield shield = makeShield(center, radius);
    const int hardened = upgrades.level(UpgradeId::HardenedRing);
    shield.durability = shield.maxDurability = config::kShieldDurability + 4 * hardened;
    shield.lifetime += 3.0f * static_cast<float>(hardened);
    shields.push_back(std::move(shield));
    sounds.push(Sound::ShieldUp);
    ++stats.shieldsRaised;
    particles.shockwave(center, palette::kShield, static_cast<float>(radius) * 1.15f);
    return ActionResult::Ok;
}

ActionResult World::launchMissile(const std::array<Vec2, 4>& control) {
    const float cost = energyCost(config::kMissileCost);
    if (!energy.trySpend(cost)) {
        sounds.push(Sound::Denied);
        notify("NOT ENOUGH ENERGY  -  MISSILE NEEDS " + std::to_string(static_cast<int>(cost)),
               palette::kEnemy);
        return ActionResult::NotEnoughEnergy;
    }
    missiles.push_back(makeMissile(control));
    if (upgrades.has(UpgradeId::TwinCurve)) {  // reflected about the chord P0-P3
        missiles.push_back(makeMissile({control[0], mirrored(control[1], control[0], control[3]),
                                        mirrored(control[2], control[0], control[3]), control[3]}));
    }
    sounds.push(Sound::MissileLaunch);
    lastCurve = control;
    ++stats.missilesLaunched;
    particles.burst(control[0], palette::kMissile, 18, 170.0f, 0.4f);
    return ActionResult::Ok;
}

// -------------------------------------------------------------------- events

void World::damageEnemy(Enemy& enemy, float amount) {
    if (!enemy.alive) return;
    if (enemy.applyDamage(amount)) {
        destroyEnemy(enemy, true);
    } else {
        sounds.push(Sound::EnemyHit);
    }
}

void World::destroyEnemy(Enemy& enemy, bool awardScore) {
    if (!enemy.alive) return;
    enemy.alive = false;
    const bool isBoss = enemy.type == EnemyType::Boss;
    sounds.push(isBoss ? Sound::BossDown : Sound::EnemyDown);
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
        dropLoot(enemy);
        const int points = score.addKill(statsFor(enemy.type).score);
        particles.popup(enemy.position, "+" + std::to_string(points), palette::kText,
                        isBoss ? 28.0f : 11.0f);
    }
}

void World::damageCore(float amount) {
    if (core.destroyed()) return;
    core.damage(amount);
    sounds.push(Sound::CoreHit);
    if (core.destroyed() && upgrades.has(UpgradeId::PhoenixCore) && !phoenixUsed) {
        phoenixUsed = true;
        core.repair(50.0f);
        particles.shockwave(core.position, palette::kCore, 420.0f, 1.0f);
        sounds.push(Sound::BuyLegendary);
        notify("PHOENIX CORE  -  REBORN", palette::kCore, 2.6f);
        for (Projectile& p : projectiles) {  // the rebirth clears hostile fire
            if (!p.fromPlayer) p.alive = false;
        }
        return;
    }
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
    sounds.push(lostLife ? Sound::ShipLost : Sound::PlayerHit);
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
    const float blast = missileBlastRadius();
    sounds.push(Sound::Explosion);

    particles.burst(at, palette::kMissile, 70, 400.0f, 0.8f);
    particles.shockwave(at, palette::kMissile, blast, 0.45f);
    particles.shockwave(at, palette::kWhite, blast * 0.55f, 0.25f);
    shake = std::max(shake, 0.4f);

    if (directHit != nullptr) damageEnemy(*directHit, missileDamage(true));
    for (Enemy& e : enemies) {
        // The direct target already took its damage; others get splash damage.
        if (&e == directHit || !e.alive) continue;
        if (distance(at, e.position) <= blast + e.radius * 0.5f) {
            damageEnemy(e, missileDamage(false));
        }
    }
    for (Projectile& p : projectiles) {  // the blast also clears enemy fire
        if (!p.fromPlayer && distance(at, p.position) <= blast) p.alive = false;
    }
    if (upgrades.has(UpgradeId::ClusterCurve)) {
        for (int i = 0; i < 10; ++i) {
            projectiles.push_back(makeProjectile(
                at, fromAngleDegrees(36.0f * static_cast<float>(i)) * (config::kBulletSpeed * 0.7f), true));
            projectiles.back().damage = 2.0f;
        }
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
    eraseIf(pickups, [](const Pickup& p) { return !p.alive; });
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
