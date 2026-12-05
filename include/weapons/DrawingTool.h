#pragma once
// DrawingTool.h - what the player is currently drawing with the mouse.

#include <vector>

#include "core/GameState.h"
#include "math/Vec2.h"

namespace raster {

struct DrawingTool {
    WeaponType weapon = WeaponType::Laser;
    bool dragging = false;             // laser and shield: button held
    Vec2 anchor;                       // laser start / shield centre
    std::vector<Vec2> controlPoints;   // missile: P0..P2 placed so far

    bool active() const { return dragging || !controlPoints.empty(); }

    void cancel() {
        dragging = false;
        controlPoints.clear();
    }

    void select(WeaponType type) {
        if (type != weapon) cancel();
        weapon = type;
    }
};

}  // namespace raster
