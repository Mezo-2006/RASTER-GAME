#pragma once
// EnergyCore.h - the structure the player defends.

#include "core/Config.h"
#include "math/Vec2.h"

namespace raster {

struct EnergyCore {
    Vec2 position{config::kCoreX, config::kCoreY};
    float health = config::kCoreMaxHealth;
    float time = 0.0f;         // drives ring rotation and pulsing
    float damageFlash = 0.0f;  // 1 right after a hit, fades to 0

    void update(float dt) {
        time += dt;
        damageFlash = clampf(damageFlash - dt * 2.5f, 0.0f, 1.0f);
    }

    void damage(float amount) {
        health = clampf(health - amount, 0.0f, config::kCoreMaxHealth);
        damageFlash = 1.0f;
    }

    void repair(float amount) { health = clampf(health + amount, 0.0f, config::kCoreMaxHealth); }

    bool destroyed() const { return health <= 0.0f; }
};

}  // namespace raster
