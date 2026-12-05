#pragma once
// ScoreSystem.h - score, combo multiplier and the session high score.

#include <algorithm>

#include "core/Config.h"

namespace raster {

class ScoreSystem {
public:
    int score() const { return score_; }
    int highScore() const { return high_; }
    int combo() const { return combo_; }
    int bestCombo() const { return bestCombo_; }
    float comboTimeFraction() const { return comboTimer_ / config::kComboWindow; }

    // x1 for the first kills of a chain, +1 every kKillsPerMultiplier, capped.
    int multiplier() const {
        if (combo_ <= 0) return 1;
        return std::min(1 + (combo_ - 1) / config::kKillsPerMultiplier, config::kMaxMultiplier);
    }

    // Returns the points actually awarded for this kill.
    int addKill(int basePoints) {
        ++combo_;
        bestCombo_ = std::max(bestCombo_, combo_);
        comboTimer_ = config::kComboWindow;
        const int awarded = basePoints * multiplier();
        addBonus(awarded);
        return awarded;
    }

    void addBonus(int points) {
        score_ += points;
        high_ = std::max(high_, score_);
    }

    void update(float dt) {
        if (comboTimer_ > 0.0f) {
            comboTimer_ -= dt;
            if (comboTimer_ <= 0.0f) {
                comboTimer_ = 0.0f;
                combo_ = 0;
            }
        }
    }

    // New run: the high score survives for the whole session.
    void reset() {
        score_ = 0;
        combo_ = 0;
        bestCombo_ = 0;
        comboTimer_ = 0.0f;
    }

private:
    int score_ = 0;
    int high_ = 0;
    int combo_ = 0;
    int bestCombo_ = 0;
    float comboTimer_ = 0.0f;
};

}  // namespace raster
