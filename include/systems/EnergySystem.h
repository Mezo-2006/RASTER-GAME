#pragma once
// EnergySystem.h - the resource that limits how often weapons can be drawn.

#include "core/Config.h"

namespace raster {

class EnergySystem {
public:
    float value() const { return value_; }
    float fraction() const { return value_ / config::kMaxEnergy; }
    bool canAfford(float cost) const { return value_ + 1e-4f >= cost; }

    // Spends only when affordable; never goes negative.
    bool trySpend(float cost) {
        if (!canAfford(cost)) return false;
        value_ -= cost;
        if (value_ < 0.0f) value_ = 0.0f;
        return true;
    }

    void update(float dt) {
        value_ += config::kEnergyRegenPerSecond * dt;
        if (value_ > config::kMaxEnergy) value_ = config::kMaxEnergy;
    }

    void reset() { value_ = config::kMaxEnergy; }

private:
    float value_ = config::kMaxEnergy;
};

}  // namespace raster
