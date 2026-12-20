#pragma once
// Player.h - the movable defensive starfighter (logic only, no OpenGL).

#include "core/Config.h"
#include "math/Vec2.h"

namespace raster {

struct Player {
    Vec2 position{config::kWorldWidth * 0.5f, config::kPlayerY};
    Vec2 previousPosition = position;
    float turretAngle = 90.0f;  // degrees, counter-clockwise from +X
    float bank = 0.0f;          // visual tilt while strafing, degrees
    float time = 0.0f;          // drives wing and exhaust animation
    float health = config::kPlayerMaxHealth;
    float maxHealth = config::kPlayerMaxHealth;
    float speed = config::kPlayerSpeed;
    int lives = config::kPlayerLives;
    float invulnerable = 0.0f;  // seconds of damage immunity left
    float fireCooldown = 0.0f;
    float recoil = 0.0f;  // turret kick-back after firing

    void update(float dt, float moveAxis, const Vec2& aim);

    // Where bullets leave the turret.
    Vec2 muzzle() const;

    // Returns true if this hit cost a life.
    bool damage(float amount);

    bool alive() const { return lives > 0; }
};

}  // namespace raster
