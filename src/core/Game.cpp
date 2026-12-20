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
    world_.reset(mode_);
    tool_ = DrawingTool{};
    input_.releaseAll();
    intermission_ = 0.0f;
    endDelay_ = 0.0f;
    lastWaveBonus_ = 0;
    coreBonus_ = 0;
    resumeState_ = GameState::Playing;
    focus_ = config::kFocusTime;
    nextWave_ = 1;
    if (mode_ == GameMode::BossRush) {  // shop first, then the first boss
        world_.bank = config::kBossRushCoins;
        openShop(false);
        return;
    }
    enter(GameState::Playing);
}

void Game::openShop(bool bossCleared) {
    input_.releaseAll();
    shop_.open(nextWave_, bossCleared, world_.upgrades, rng_);
    enter(GameState::Shop);
}

void Game::buy(int index) {
    if (index < 0 || index >= static_cast<int>(shop_.offers().size())) return;
    Offer& offer = shop_.offers()[static_cast<size_t>(index)];
    const Rarity rarity = infoFor(offer.id).rarity;
    if (offer.sold || world_.bank < priceOf(rarity)) {
        sounds_.push(Sound::Denied);
        return;
    }
    world_.bank -= priceOf(rarity);
    offer.sold = true;
    world_.applyUpgrade(offer.id);
    sounds_.push(rarity == Rarity::Legendary ? Sound::BuyLegendary : Sound::Buy);
}

std::vector<Sound> Game::takeSounds() {
    std::vector<Sound> all = sounds_.take();
    for (SoundQueue* queue : {&world_.sounds, &board_.sounds}) {
        const std::vector<Sound> more = queue->take();
        all.insert(all.end(), more.begin(), more.end());
    }
    return all;
}

Music Game::music() const {
    switch (state_) {
        case GameState::MainMenu:
        case GameState::HowToPlay:
        case GameState::ModeSelect: return Music::Menu;
        case GameState::CoinDrop:
        case GameState::Shop: return Music::Bonus;
        case GameState::GameOver:
        case GameState::Victory: return Music::None;
        case GameState::Playing:
        case GameState::Paused:
        case GameState::WaveComplete: break;
    }
    return world_.waves.spec().boss ? Music::Boss : Music::Battle;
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
        case ui::ButtonAction::Start: enter(GameState::ModeSelect); break;
        case ui::ButtonAction::PlayCampaign: startRun(GameMode::Campaign); break;
        case ui::ButtonAction::PlayEndless: startRun(GameMode::Endless); break;
        case ui::ButtonAction::PlayBossRush: startRun(GameMode::BossRush); break;
        case ui::ButtonAction::PlayHardcore: startRun(GameMode::Hardcore); break;
        case ui::ButtonAction::Offer1: buy(0); return;  // these play their own sounds
        case ui::ButtonAction::Offer2: buy(1); return;
        case ui::ButtonAction::Offer3: buy(2); return;
        case ui::ButtonAction::Offer4: buy(3); return;
        case ui::ButtonAction::Reroll:
            if (world_.bank < shop_.rerollPrice()) {
                sounds_.push(Sound::Denied);
                return;
            }
            world_.bank -= shop_.rerollPrice();
            shop_.reroll(world_.upgrades, rng_);
            break;
        case ui::ButtonAction::NextWave:
            input_.releaseAll();
            world_.startWave(nextWave_);
            enter(GameState::Playing);
            break;
        case ui::ButtonAction::Restart: startRun(); break;
        case ui::ButtonAction::HowToPlay: enter(GameState::HowToPlay); break;
        case ui::ButtonAction::Exit: quit_ = true; break;
        case ui::ButtonAction::Resume: togglePause(); break;
        case ui::ButtonAction::MainMenu: showMainMenu(); break;
    }
    sounds_.push(Sound::MenuSelect);
}

bool Game::inMenu() const {
    return state_ != GameState::Playing && state_ != GameState::WaveComplete &&
           state_ != GameState::CoinDrop;
}

bool Game::runInProgress() const {
    return state_ != GameState::MainMenu && state_ != GameState::HowToPlay &&
           state_ != GameState::ModeSelect;
}

void Game::moveSelection(int step) {
    const int count = static_cast<int>(ui::buttonsFor(state_).size());
    if (count == 0) return;
    selected_ = (selected_ + count + step) % count;
    sounds_.push(Sound::MenuMove);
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
        case GameState::CoinDrop: updateCoinDrop(dt); break;
        case GameState::GameOver:
        case GameState::Victory:
            world_.particles.update(dt);  // let the last sparks settle
            world_.core.update(dt);
            world_.shake = std::max(0.0f, world_.shake - dt * 2.2f);
            break;
        case GameState::MainMenu:
        case GameState::HowToPlay:
        case GameState::ModeSelect:
        case GameState::Shop:
        case GameState::Paused:  // simulation time is frozen
            break;
    }
}

void Game::simulate(float dt) {
    if (world_.slowMotion > 0.0f) {
        world_.slowMotion -= dt;
        dt *= 0.35f;
    }

    // Bullet Time: slow motion while drawing, on a meter that refills afterwards.
    if (world_.upgrades.has(UpgradeId::BulletTime) && tool_.active() && focus_ > 0.0f) {
        focus_ = std::max(0.0f, focus_ - dt);
        dt *= 0.4f;
    } else if (!tool_.active()) {
        focus_ = std::min(config::kFocusTime, focus_ + dt * 0.6f);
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
            sounds_.push(Sound::GameOver);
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
            sounds_.push(Sound::Victory);
        } else {
            ++world_.stats.wavesCleared;
            lastWaveBonus_ = config::kWaveBonusPerWave * world_.waves.wave();
            world_.score.addBonus(lastWaveBonus_);
            world_.projectiles.clear();
            Player& ship = world_.player;
            ship.health = std::min(ship.health + config::kWaveHullRepair, ship.maxHealth);
            intermission_ = config::kIntermissionTime;
            enter(GameState::WaveComplete);
            sounds_.push(Sound::WaveClear);
        }
    } else {  // WaveComplete
        intermission_ -= dt;
        if (intermission_ <= 0.0f) {
            nextWave_ = world_.waves.wave() + 1;
            tool_.cancel();
            input_.releaseAll();
            board_.start(world_.coinsToDrop(), rng_);
            enter(GameState::CoinDrop);
        }
    }
}

void Game::updateCoinDrop(float dt) {
    if (board_.finished()) return;  // the total stays up until the player continues
    const float axis = input_.moveAxis();
    if (axis != 0.0f) board_.moveCup(board_.cupX() + axis * 420.0f * dt);
    board_.setPouring(input_.fireHeld() || tool_.dragging);
    board_.update(dt);
    if (board_.finished()) {
        world_.bank += board_.banked();
        tool_.cancel();
        stateTime_ = 0.0f;
        sounds_.push(Sound::WaveClear);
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

    if (k == 'm') {
        muted_ = !muted_;
        return;
    }
    if (state_ == GameState::CoinDrop && board_.finished() && stateTime_ > 0.8f &&
        (k == kEnter || k == ' ')) {
        openShop(world_.waves.spec().boss);
        return;
    }
    if (state_ == GameState::ModeSelect && k >= '1' && k <= '4') {
        activate(ui::buttonsFor(state_)[static_cast<size_t>(k - '1')].action);
        return;
    }
    if (state_ == GameState::Shop) {
        if (k >= '1' && k <= '4') buy(k - '1');
        if (k == 'e') activate(ui::ButtonAction::Reroll);
        if (k == 'a') moveSelection(-1);
        if (k == 'd') moveSelection(1);
        if (k == 'r') return;  // too close to "reroll": never restart from the shop
    }

    if (inMenu()) {  // keyboard navigation of buttons
        const auto buttons = ui::buttonsFor(state_);
        const int count = static_cast<int>(buttons.size());
        if (k == 'w') moveSelection(-1);
        if (k == 's') moveSelection(1);
        // These wait longer so a player still hammering SPACE does not skip or buy by accident.
        const bool ended = state_ == GameState::GameOver || state_ == GameState::Victory ||
                           state_ == GameState::Shop;
        if ((k == kEnter || k == ' ') && selected_ < count && stateTime_ > (ended ? 1.2f : 0.35f)) {
            activate(buttons[static_cast<size_t>(selected_)].action);
            return;
        }
    }

    if (k == 'r' && runInProgress()) {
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
        const bool cards = state_ == GameState::Shop || state_ == GameState::ModeSelect;
        if (key == ArrowKey::Up || (cards && key == ArrowKey::Left)) moveSelection(-1);
        if (key == ArrowKey::Down || (cards && key == ArrowKey::Right)) moveSelection(1);
    }
}

// --------------------------------------------------------------------- mouse

void Game::mouseMove(const Vec2& world) {
    input_.mouse = world;
    if (state_ == GameState::CoinDrop) board_.moveCup(world.x);
    const auto buttons = ui::buttonsFor(state_);
    for (size_t i = 0; i < buttons.size(); ++i) {
        const int index = static_cast<int>(i);
        if (!buttons[i].rect.contains(world) || selected_ == index) continue;
        selected_ = index;
        sounds_.push(Sound::MenuMove);
    }
}

void Game::mouseDown(MouseButton button, const Vec2& world, bool insideViewport) {
    input_.mouse = world;
    if (button == MouseButton::Right) {  // cancel the current drawing
        tool_.cancel();
        return;
    }
    if (!insideViewport) return;  // clicks in the letterbox bars are ignored

    if (state_ == GameState::CoinDrop) {
        if (board_.finished()) {
            if (stateTime_ > 0.8f) openShop(world_.waves.spec().boss);
            return;
        }
        board_.moveCup(world.x);
        tool_.dragging = true;  // pours while the button is held
        return;
    }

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
    if (state_ == GameState::CoinDrop) return;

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
