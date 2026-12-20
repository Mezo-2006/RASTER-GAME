#pragma once
// Pickup.h - drumsticks and gift boxes dropped by destroyed enemies.

#include "math/Vec2.h"

namespace raster {

enum class PickupType {
    Drumstick,  // +1 coin and points
    Repair,     // gift: hull
    Energy,     // gift: energy
    Overdrive,  // gift: double fire rate for a while
    CorePatch,  // gift: core health
    Coins,      // gift: +5 coins
    Count
};

struct Pickup {
    Vec2 position;
    PickupType type = PickupType::Drumstick;
    float age = 0.0f;
    bool alive = true;

    void update(float dt) {
        age += dt;
        position.y -= (type == PickupType::Drumstick ? 165.0f : 125.0f) * dt;
        if (position.y < -30.0f) alive = false;
    }
};

}  // namespace raster
