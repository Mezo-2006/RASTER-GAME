#pragma once
// EnergySystem.h - the resource that limits how often weapons can be drawn.

#include "core/Config.h"

namespace raster {

class EnergySystem {
public:
    float value() const { return value_; }
    float maximum() const { return max_; }
    float fraction() const { return value_ / max_; }
    bool canAfford(float cost) const { return value_ + 1e-4f >= cost; }

    // Spends only when affordable; never goes negative.
    bool trySpend(float cost) {
        if (!canAfford(cost)) return false;
        value_ -= cost;
        if (value_ < 0.0f) value_ = 0.0f;
        return true;
    }

    void update(float dt) {
        value_ += regen_ * dt;
        if (value_ > max_) value_ = max_;
    }

    void reset() { value_ = max_; }
    void add(float amount) { value_ = value_ + amount > max_ ? max_ : value_ + amount; }

    // Permanent upgrades for this run.
    void raiseMaximum(float amount) { max_ += amount; add(amount); }
    void raiseRegen(float fraction) { regen_ += config::kEnergyRegenPerSecond * fraction; }

private:
    float value_ = config::kMaxEnergy;
    float max_ = config::kMaxEnergy;
    float regen_ = config::kEnergyRegenPerSecond;
};

}  // namespace raster
