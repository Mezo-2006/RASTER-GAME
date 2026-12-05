#pragma once
// Game.h - Phase 1 prototype: movement, aiming, animation, early laser demo.
// Contains no OpenGL so it can be tested headlessly.

#include <vector>

#include "core/InputManager.h"
#include "entities/Enemy.h"
#include "entities/EnergyCore.h"
#include "entities/Player.h"
#include "math/Point.h"

namespace raster {

enum class MouseButton { Left, Right };

class Game {
public:
    Game();

    void update(float dt);
    void reset();

    // Input, already translated into world coordinates.
    void keyDown(unsigned char key);
    void keyUp(unsigned char key);
    void arrowKey(bool left, bool down);
    void mouseMove(const Vec2& world);
    void mouseDown(MouseButton button, const Vec2& world, bool insideViewport);
    void mouseUp(MouseButton button, const Vec2& world);

    bool quitRequested() const { return quit_; }
    bool paused() const { return paused_; }
    float time() const { return time_; }
    const Player& player() const { return player_; }
    const EnergyCore& core() const { return core_; }
    const std::vector<Enemy>& enemies() const { return enemies_; }
    const std::vector<Point>& laser() const { return laser_; }
    float laserTimer() const { return laserTimer_; }
    bool dragging() const { return dragging_; }
    Vec2 dragStart() const { return dragStart_; }
    Vec2 mouse() const { return input_.mouse; }

private:
    InputManager input_;
    Player player_;
    EnergyCore core_;
    std::vector<Enemy> enemies_;
    std::vector<Point> laser_;
    float laserTimer_ = 0.0f;
    bool dragging_ = false;
    Vec2 dragStart_;
    float time_ = 0.0f;
    bool paused_ = false;
    bool quit_ = false;
};

}  // namespace raster
