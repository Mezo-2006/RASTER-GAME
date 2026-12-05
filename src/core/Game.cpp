#include "core/Game.h"

#include <algorithm>
#include <cctype>

namespace raster {

namespace {
constexpr unsigned char kEscape = 27;
constexpr unsigned char kEnter = 13;
constexpr float kEndDelay = 2.2f;
}  // namespace

// ------------------------------------------------------------- state machine

void Game::enter(GameState next) {
    state_ = next;
    stateTime_ = 0.0f;
    selected_ = 0;
    // Fade for screen changes; not between combat and the wave-complete banner.
    if (next != GameState::WaveComplete) transition_ = 1.0f;
}

void Game::startRun() {
    // Restart resets entities, energy, health, projectiles, timers and drawing.
    world_.reset();
    tool_ = DrawingTool{};
    input_.releaseAll();
    intermission_ = 0.0f;
    endDelay_ = 0.0f;
    lastWaveBonus_ = 0;
    coreBonus_ = 0;
    resumeState_ = GameState::Playing;
    enter(GameState::Playing);
}

void Game::showMainMenu() {
    tool_.cancel();
    input_.releaseAll();
    enter(GameState::MainMenu);
}

void Game::togglePause() {
    if (state_ == GameState::Playing || state_ == GameState::WaveComplete) {
        resumeState_ = state_;
        tool_.dragging = false;  // placed missile points are kept
        input_.releaseAll();
        enter(GameState::Paused);
    } else if (state_ == GameState::Paused) {
        input_.releaseAll();
        enter(resumeState_);
        transition_ = 0.0f;
    }
}

void Game::pauseIfRunning() {
    if (state_ == GameState::Playing || state_ == GameState::WaveComplete) togglePause();
}

void Game::activate(ui::ButtonAction action) {
    switch (action) {
        case ui::ButtonAction::Start: startRun(); break;
        case ui::ButtonAction::Restart: startRun(); break;
        case ui::ButtonAction::HowToPlay: enter(GameState::HowToPlay); break;
        case ui::ButtonAction::Exit: quit_ = true; break;
        case ui::ButtonAction::Resume: togglePause(); break;
        case ui::ButtonAction::MainMenu: showMainMenu(); break;
    }
}

bool Game::inMenu() const {
    return state_ != GameState::Playing && state_ != GameState::WaveComplete;
}

// ---------------------------------------------------------------- simulation

void Game::update(float dt) {
    dt = clampf(dt, 0.0f, config::kMaxDeltaTime);
    uiTime_ += dt;
    stateTime_ += dt;
    if (state_ != GameState::Paused) sceneTime_ += dt;
    transition_ = std::max(0.0f, transition_ - dt * 2.6f);

    switch (state_) {
        case GameState::Playing:
        case GameState::WaveComplete:
            simulate(dt);
            break;
        case GameState::GameOver:
        case GameState::Victory:
            world_.particles.update(dt);  // let the last sparks settle
            world_.core.update(dt);
            world_.shake = std::max(0.0f, world_.shake - dt * 2.2f);
            break;
        case GameState::MainMenu:
        case GameState::HowToPlay:
        case GameState::Paused:  // simulation time is frozen
            break;
    }
}

void Game::simulate(float dt) {
    if (world_.slowMotion > 0.0f) {
        world_.slowMotion -= dt;
        dt *= 0.35f;
    }

    PlayerIntent intent;
    intent.moveAxis = input_.moveAxis();
    intent.aim = input_.mouse;
    intent.firing = input_.fireHeld();
    world_.update(dt, intent);

    // Defeat has priority over clearing a wave in the same frame.
    if (world_.defeated()) {
        endDelay_ += dt;
        tool_.cancel();
        if (endDelay_ >= (world_.core.destroyed() ? kEndDelay * 0.8f : kEndDelay * 0.6f)) {
            enter(GameState::GameOver);
        }
        return;
    }

    if (state_ == GameState::Playing) {
        if (!world_.waveCleared()) return;
        if (world_.waves.isFinalWave()) {
            endDelay_ += dt;
            if (endDelay_ < kEndDelay) return;
            ++world_.stats.wavesCleared;
            lastWaveBonus_ = config::kWaveBonusPerWave * world_.waves.wave();
            coreBonus_ = static_cast<int>(world_.core.health) * config::kCoreBonusPerPoint;
            world_.score.addBonus(lastWaveBonus_ + coreBonus_);
            tool_.cancel();
            enter(GameState::Victory);
        } else {
            ++world_.stats.wavesCleared;
            lastWaveBonus_ = config::kWaveBonusPerWave * world_.waves.wave();
            world_.score.addBonus(lastWaveBonus_);
            world_.projectiles.clear();
            Player& ship = world_.player;
            ship.health = std::min(ship.health + config::kWaveHullRepair, config::kPlayerMaxHealth);
            intermission_ = config::kIntermissionTime;
            enter(GameState::WaveComplete);
        }
    } else {  // WaveComplete
        intermission_ -= dt;
        if (intermission_ <= 0.0f) {
            world_.startWave(world_.waves.wave() + 1);
            enter(GameState::Playing);
            transition_ = 0.0f;
        }
    }
}

// ------------------------------------------------------------------ keyboard

void Game::keyDown(unsigned char key) {
    const int k = std::tolower(key);

    // Movement keys are tracked in every state so they never get "stuck".
    if (k == 'a') input_.set(Control::KeyA, true);
    if (k == 'd') input_.set(Control::KeyD, true);
    if (k == ' ' && !inMenu()) input_.set(Control::Space, true);

    if (k == kEscape) {
        if (state_ == GameState::MainMenu) {
            quit_ = true;
        } else {
            showMainMenu();
        }
        return;
    }
    if (k == 'x') {
        xray_ = !xray_;
        return;
    }

    if (inMenu()) {  // keyboard navigation of buttons
        const auto buttons = ui::buttonsFor(state_);
        const int count = static_cast<int>(buttons.size());
        if (k == 'w' && count > 0) selected_ = (selected_ + count - 1) % count;
        if (k == 's' && count > 0) selected_ = (selected_ + 1) % count;
        // End screens wait longer so a player still hammering SPACE does not skip them.
        const bool ended = state_ == GameState::GameOver || state_ == GameState::Victory;
        if ((k == kEnter || k == ' ') && selected_ < count && stateTime_ > (ended ? 1.2f : 0.35f)) {
            activate(buttons[static_cast<size_t>(selected_)].action);
            return;
        }
    }

    const bool inRun = state_ != GameState::MainMenu && state_ != GameState::HowToPlay;
    if (k == 'r' && inRun) {
        startRun();
        return;
    }
    if (k == 'p') {
        togglePause();
        return;
    }
    if (!inMenu()) {
        if (k == '1') tool_.select(WeaponType::Laser);
        if (k == '2') tool_.select(WeaponType::Shield);
        if (k == '3') tool_.select(WeaponType::Missile);
    }
}

void Game::keyUp(unsigned char key) {
    const int k = std::tolower(key);
    if (k == 'a') input_.set(Control::KeyA, false);
    if (k == 'd') input_.set(Control::KeyD, false);
    if (k == ' ') input_.set(Control::Space, false);
}

void Game::arrow(ArrowKey key, bool down) {
    if (key == ArrowKey::Left) input_.set(Control::ArrowLeft, down);
    if (key == ArrowKey::Right) input_.set(Control::ArrowRight, down);
    if (down && inMenu()) {
        const int count = static_cast<int>(ui::buttonsFor(state_).size());
        if (count == 0) return;
        if (key == ArrowKey::Up) selected_ = (selected_ + count - 1) % count;
        if (key == ArrowKey::Down) selected_ = (selected_ + 1) % count;
    }
}

// --------------------------------------------------------------------- mouse

void Game::mouseMove(const Vec2& world) {
    input_.mouse = world;
    const auto buttons = ui::buttonsFor(state_);
    for (size_t i = 0; i < buttons.size(); ++i) {
        if (buttons[i].rect.contains(world)) selected_ = static_cast<int>(i);
    }
}

void Game::mouseDown(MouseButton button, const Vec2& world, bool insideViewport) {
    input_.mouse = world;
    if (button == MouseButton::Right) {  // cancel the current drawing
        tool_.cancel();
        return;
    }
    if (!insideViewport) return;  // clicks in the letterbox bars are ignored

    if (inMenu()) {
        for (const ui::Button& b : ui::buttonsFor(state_)) {
            if (b.rect.contains(world)) {
                activate(b.action);
                return;
            }
        }
        return;
    }
    pressInArena(world);
}

void Game::pressInArena(const Vec2& at) {
    // Clicking a HUD weapon card selects it instead of drawing underneath it.
    for (int i = 0; i < 3; ++i) {
        if (ui::weaponCard(i).contains(at)) {
            tool_.select(static_cast<WeaponType>(i));
            return;
        }
    }
    if (world_.defeated()) return;

    if (tool_.weapon == WeaponType::Missile) {
        if (tool_.controlPoints.size() < 3) {
            tool_.controlPoints.push_back(at);  // P0, P1, P2
            return;
        }
        // Fourth click is P3: launch. On failure keep P0..P2 so the player can retry.
        const std::array<Vec2, 4> control = {tool_.controlPoints[0], tool_.controlPoints[1],
                                             tool_.controlPoints[2], at};
        if (world_.launchMissile(control) == ActionResult::Ok) tool_.controlPoints.clear();
        return;
    }
    tool_.dragging = true;
    tool_.anchor = at;
}

void Game::mouseUp(MouseButton button, const Vec2& world) {
    input_.mouse = world;
    if (button != MouseButton::Left || !tool_.dragging || inMenu()) return;
    tool_.dragging = false;

    if (tool_.weapon == WeaponType::Laser) {
        world_.fireLaser(tool_.anchor, world);
    } else if (tool_.weapon == WeaponType::Shield) {
        const float drag = distance(tool_.anchor, world);
        if (drag < config::kLaserMinLength) {
            world_.notify("DRAG OUTWARDS TO SET THE SHIELD RADIUS", palette::kTextDim);
            return;
        }
        world_.raiseShield(tool_.anchor, drag);
    }
}

}  // namespace raster
