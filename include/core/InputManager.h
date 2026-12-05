#pragma once
// InputManager.h - remembers which movement/fire controls are held and where the
// mouse is. It is independent of GLUT so it can be unit-tested.

#include "math/Vec2.h"

namespace raster {

// Physical controls that can be held down.
enum class Control { KeyA, KeyD, ArrowLeft, ArrowRight, Space, Count };

class InputManager {
public:
    void set(Control control, bool down) { held_[index(control)] = down; }
    bool isDown(Control control) const { return held_[index(control)]; }

    // -1 = left, +1 = right, 0 = none or both. A/Left and D/Right are combined,
    // so releasing A while the Left arrow is still held keeps the ship moving.
    float moveAxis() const {
        const bool left = isDown(Control::KeyA) || isDown(Control::ArrowLeft);
        const bool right = isDown(Control::KeyD) || isDown(Control::ArrowRight);
        return (right ? 1.0f : 0.0f) - (left ? 1.0f : 0.0f);
    }

    bool fireHeld() const { return isDown(Control::Space); }

    void releaseAll() {
        for (bool& h : held_) h = false;
    }

    Vec2 mouse{640.0f, 400.0f};  // world coordinates

private:
    static int index(Control c) { return static_cast<int>(c); }
    bool held_[static_cast<int>(Control::Count)] = {};
};

}  // namespace raster
