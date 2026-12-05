#include "entities/Player.h"

namespace raster {

void Player::update(float dt, float moveAxis, const Vec2& aim) {
    previousPosition = position;
    time += dt;

    // Frame-rate independent movement: distance = speed * seconds.
    position.x = clampf(position.x + moveAxis * config::kPlayerSpeed * dt,
                        config::kPlayerMargin, config::kWorldWidth - config::kPlayerMargin);

    // Smoothly lean into the direction of travel.
    const float targetBank = -moveAxis * 12.0f;
    bank += (targetBank - bank) * clampf(dt * 10.0f, 0.0f, 1.0f);

    // Turret follows the mouse but cannot point down into the energy core.
    const Vec2 toAim = aim - (position + Vec2{0.0f, 6.0f});
    float angle = angleDegrees(toAim);
    if (angle < -90.0f) angle = config::kTurretMaxAngle;  // lower-left quadrant
    turretAngle = clampf(angle, config::kTurretMinAngle, config::kTurretMaxAngle);

    if (fireCooldown > 0.0f) fireCooldown -= dt;
    if (invulnerable > 0.0f) invulnerable -= dt;
    recoil = clampf(recoil - dt * 40.0f, 0.0f, 8.0f);
}

Vec2 Player::muzzle() const {
    return position + Vec2{0.0f, 6.0f} + fromAngleDegrees(turretAngle) * 36.0f;
}

bool Player::damage(float amount) {
    if (invulnerable > 0.0f || lives <= 0) return false;
    health -= amount;
    if (health > 0.0f) {
        invulnerable = 0.35f;  // brief mercy window between hits
        return false;
    }
    --lives;
    health = lives > 0 ? config::kPlayerMaxHealth : 0.0f;
    invulnerable = config::kPlayerInvulnerableTime;
    return true;
}

}  // namespace raster
