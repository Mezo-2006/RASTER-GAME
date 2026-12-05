#include "core/Game.h"

#include <cctype>

#include "graphics/RasterAlgorithms.h"

namespace raster {

Game::Game() { reset(); }

void Game::reset() {
    player_ = Player{};
    core_ = EnergyCore{};
    enemies_.clear();
    laser_.clear();
    laserTimer_ = 0.0f;
    dragging_ = false;
    paused_ = false;
    time_ = 0.0f;
    input_.releaseAll();

    const EnemyType rows[3] = {EnemyType::Tank, EnemyType::Striker, EnemyType::Scout};
    const int counts[3] = {4, 8, 10};
    int id = 0;
    for (int row = 0; row < 3; ++row) {
        for (int i = 0; i < counts[row]; ++i) {
            const Vec2 slot{config::kWorldWidth * 0.5f +
                                (static_cast<float>(i) - (counts[row] - 1) * 0.5f) *
                                    config::kFormationSpacingX,
                            config::kFormationTop - static_cast<float>(row) *
                                                        config::kFormationSpacingY};
            enemies_.push_back(makeEnemy(id, rows[row], slot, static_cast<float>(id) * 0.7f));
            ++id;
        }
    }
}

void Game::update(float dt) {
    if (paused_) return;
    dt = clampf(dt, 0.0f, config::kMaxDeltaTime);
    time_ += dt;
    player_.update(dt, input_.moveAxis(), input_.mouse);
    core_.update(dt);

    EnemyContext context;
    context.formationTime = time_;
    context.playerPosition = player_.position;
    context.corePosition = core_.position;
    for (Enemy& e : enemies_) updateEnemy(e, dt, context);

    if (laserTimer_ > 0.0f) laserTimer_ -= dt;
}

void Game::keyDown(unsigned char key) {
    switch (std::tolower(key)) {
        case 'a': input_.set(Control::KeyA, true); break;
        case 'd': input_.set(Control::KeyD, true); break;
        case 'p': paused_ = !paused_; break;
        case 'r': reset(); break;
        case 27: quit_ = true; break;
        default: break;
    }
}

void Game::keyUp(unsigned char key) {
    switch (std::tolower(key)) {
        case 'a': input_.set(Control::KeyA, false); break;
        case 'd': input_.set(Control::KeyD, false); break;
        default: break;
    }
}

void Game::arrowKey(bool left, bool down) {
    input_.set(left ? Control::ArrowLeft : Control::ArrowRight, down);
}

void Game::mouseMove(const Vec2& world) { input_.mouse = world; }

void Game::mouseDown(MouseButton button, const Vec2& world, bool insideViewport) {
    input_.mouse = world;
    if (button == MouseButton::Right) {
        dragging_ = false;
    } else if (insideViewport && !paused_) {
        dragging_ = true;
        dragStart_ = world;
    }
}

void Game::mouseUp(MouseButton button, const Vec2& world) {
    input_.mouse = world;
    if (button != MouseButton::Left || !dragging_) return;
    dragging_ = false;
    const Point a = toPoint(dragStart_);
    const Point b = toPoint(world);
    laser_ = bresenhamLine(a.x, a.y, b.x, b.y);
    laserTimer_ = config::kLaserDuration * 2.0f;
}

}  // namespace raster
