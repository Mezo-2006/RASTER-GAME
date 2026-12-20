// GameplayTests.cpp - rules and state machine, driven through the real Game and
// World classes. No window or OpenGL context is created.

#include <algorithm>
#include <array>
#include <cstdio>

#include "TestFramework.h"
#include "core/Game.h"
#include "math/Viewport.h"

using namespace raster;

namespace {

constexpr float kStep = 1.0f / 60.0f;

void run(Game& g, float seconds) {
    for (float t = 0.0f; t < seconds; t += kStep) g.update(kStep);
}

void run(World& w, float seconds, const PlayerIntent& intent = {}) {
    for (float t = 0.0f; t < seconds; t += kStep) w.update(kStep, intent);
}

// A world with no queued enemies, so each test controls exactly what exists.
World emptyWorld() {
    World w;
    w.waves = WaveManager{};
    w.enemies.clear();
    return w;
}

Enemy& addEnemy(World& w, EnemyType type, const Vec2& at) {
    Enemy e = makeEnemy(static_cast<int>(w.enemies.size()) + 100, type, at, 0.0f);
    e.fireCooldown = 1000.0f;
    w.enemies.push_back(e);
    return w.enemies.back();
}

void click(Game& g, const Vec2& at) {
    g.mouseDown(MouseButton::Left, at, true);
    g.mouseUp(MouseButton::Left, at);
}

// Pours everything and waits until the last coin has landed.
void finishDrop(Game& g) {
    g.mouseDown(MouseButton::Left, {640, 400}, true);
    for (int i = 0; i < 60 * 60 && !g.board().finished(); ++i) g.update(kStep);
    g.mouseUp(MouseButton::Left, {640, 400});
}

// Plays through the coin drop and leaves the shop without buying.
void skipBonus(Game& g) {
    if (g.state() == GameState::CoinDrop) {
        finishDrop(g);
        run(g, 1.0f);
        g.keyDown(13);
    }
    if (g.state() == GameState::Shop) g.activate(ui::ButtonAction::NextWave);
}

}  // namespace

// ---------------------------------------------------------------------- energy

TEST_CASE(energy_consumption) {
    World w = emptyWorld();
    CHECK_NEAR(w.energy.value(), 100.0f, 1e-3f);
    CHECK(w.fireLaser({0, 300}, {200, 300}) == ActionResult::Ok);
    CHECK_NEAR(w.energy.value(), 80.0f, 1e-3f);
    CHECK(w.raiseShield({640, 100}, 40) == ActionResult::Ok);  // minimum size: 25
    CHECK_NEAR(w.energy.value(), 55.0f, 1e-3f);
    CHECK(w.launchMissile({Vec2{0, 0}, Vec2{0, 300}, Vec2{300, 300}, Vec2{300, 0}}) ==
          ActionResult::Ok);
    CHECK_NEAR(w.energy.value(), 20.0f, 1e-3f);
}

TEST_CASE(shield_cost_scales_with_radius) {
    CHECK_NEAR(shieldCost(config::kShieldMinRadius), 25.0f, 1e-3f);
    CHECK_NEAR(shieldCost(config::kShieldMaxRadius), 45.0f, 1e-3f);
    CHECK(shieldCost(105) > 25.0f && shieldCost(105) < 45.0f);
    CHECK(clampShieldRadius(2.0f) == config::kShieldMinRadius);
    CHECK(clampShieldRadius(9000.0f) == config::kShieldMaxRadius);
}

TEST_CASE(energy_regeneration_and_cap) {
    EnergySystem energy;
    CHECK(energy.trySpend(40.0f));
    energy.update(1.0f);
    CHECK_NEAR(energy.value(), 68.0f, 1e-3f);  // 60 + 8 per second
    energy.update(100.0f);
    CHECK_NEAR(energy.value(), 100.0f, 1e-3f);
}

TEST_CASE(insufficient_energy_is_refused_with_feedback) {
    World w = emptyWorld();
    CHECK(w.energy.trySpend(90.0f));
    CHECK(w.fireLaser({0, 0}, {100, 100}) == ActionResult::NotEnoughEnergy);
    CHECK(w.raiseShield({300, 300}, 80) == ActionResult::NotEnoughEnergy);
    CHECK(w.launchMissile({Vec2{0, 0}, Vec2{1, 1}, Vec2{2, 2}, Vec2{3, 3}}) ==
          ActionResult::NotEnoughEnergy);
    CHECK_NEAR(w.energy.value(), 10.0f, 1e-3f);  // nothing was deducted
    CHECK(w.lasers.empty() && w.shields.empty() && w.missiles.empty());
    CHECK(w.message.find("ENERGY") != std::string::npos);
    CHECK(w.messageTime > 0.0f);
}

// ----------------------------------------------------------------------- laser

TEST_CASE(laser_damages_each_enemy_once) {
    World w = emptyWorld();
    addEnemy(w, EnemyType::Tank, {300, 400});
    const float full = statsFor(EnemyType::Tank).health;
    const float hit = full - config::kLaserDamage;
    addEnemy(w, EnemyType::Tank, {500, 400});
    addEnemy(w, EnemyType::Tank, {400, 560});  // not on the line
    w.fireLaser({200, 400}, {600, 400});
    CHECK_NEAR(w.enemies[0].health, hit, 1e-3f);
    CHECK_NEAR(w.enemies[1].health, hit, 1e-3f);
    CHECK_NEAR(w.enemies[2].health, full, 1e-3f);
    // The beam stays on screen for a while but deals no further damage.
    for (Laser& l : w.lasers) l.age = 0.0f;
    w.update(kStep, {});
    CHECK_NEAR(w.enemies[0].health, hit, 1e-3f);
}

TEST_CASE(laser_destroys_enemies_and_scores) {
    World w = emptyWorld();
    addEnemy(w, EnemyType::Scout, {300, 400});
    addEnemy(w, EnemyType::Striker, {500, 400});
    w.fireLaser({200, 400}, {600, 400});
    CHECK(w.stats.enemiesDestroyed == 2);
    CHECK(w.score.score() == 250);
    w.update(kStep, {});
    CHECK(w.enemies.empty());  // deferred removal
}

TEST_CASE(laser_too_short_costs_nothing) {
    World w = emptyWorld();
    CHECK(w.fireLaser({100, 100}, {101, 100}) == ActionResult::TooShort);
    CHECK_NEAR(w.energy.value(), 100.0f, 1e-3f);
}

// ---------------------------------------------------------------------- shield

TEST_CASE(shield_blocks_fast_enemy_projectile) {
    World w = emptyWorld();
    w.raiseShield(w.core.position, 150);
    // 6000 units/s: crosses the whole shield area within a couple of frames.
    w.projectiles.push_back(makeProjectile({640, 400}, {0, -6000}, false));
    run(w, 0.2f);
    CHECK(w.stats.projectilesBlocked == 1);
    CHECK(w.projectiles.empty());
    CHECK_NEAR(w.core.health, 100.0f, 1e-3f);
    CHECK(w.shields.front().durability == config::kShieldDurability - 1);
}

TEST_CASE(shield_does_not_block_player_bullets) {
    World w = emptyWorld();
    w.raiseShield({640, 300}, 80);
    w.projectiles.push_back(makeProjectile({640, 200}, {0, 760}, true));
    run(w, 0.3f);
    CHECK(w.stats.projectilesBlocked == 0);
}

TEST_CASE(shield_durability_runs_out) {
    World w = emptyWorld();
    w.raiseShield(w.core.position, 150);
    for (int i = 0; i < config::kShieldDurability; ++i) {
        w.projectiles.push_back(makeProjectile({640, 250}, {0, -600}, false));
        run(w, 0.1f);
    }
    CHECK(w.shields.empty());
    CHECK(w.stats.projectilesBlocked == config::kShieldDurability);
}

TEST_CASE(shield_expires_after_its_lifetime) {
    World w = emptyWorld();
    w.raiseShield({300, 300}, 80);
    run(w, config::kShieldLifetime - 0.2f);
    CHECK(w.shields.size() == 1);
    run(w, 0.4f);
    CHECK(w.shields.empty());
}

TEST_CASE(shield_limit) {
    World w = emptyWorld();
    for (int i = 0; i < config::kMaxActiveShields; ++i) {
        w.energy.reset();
        CHECK(w.raiseShield({200.0f + 300.0f * static_cast<float>(i), 300}, 50) == ActionResult::Ok);
    }
    w.energy.reset();
    CHECK(w.raiseShield({640, 600}, 50) == ActionResult::LimitReached);
}

TEST_CASE(shield_stops_a_diving_enemy) {
    World w = emptyWorld();
    w.raiseShield(w.core.position, 150);
    Enemy& diver = addEnemy(w, EnemyType::Diver, {640, 300});
    beginDive(diver, w.core.position);
    run(w, 1.0f);
    CHECK_NEAR(w.core.health, 100.0f, 1e-3f);
    CHECK(w.stats.enemiesDestroyed == 1);
}

// --------------------------------------------------------------------- missile

TEST_CASE(missile_follows_the_curve_and_arrives) {
    const std::array<Vec2, 4> p = {Vec2{100, 100}, Vec2{200, 600}, Vec2{900, 600}, Vec2{1100, 200}};
    BezierMissile m = makeMissile(p);
    const float total = m.arcLength.totalLength();
    float travelled = 0.0f;
    while (!m.arrived()) {
        m.advance(10.0f);
        travelled += 10.0f;
        const Vec2 expected = evaluateBezier(p[0], p[1], p[2], p[3], m.t);
        CHECK_NEAR(distance(m.position, expected), 0.0f, 1e-3f);
    }
    CHECK_NEAR(distance(m.position, p[3]), 0.0f, 1e-3f);
    CHECK(travelled >= total && travelled < total + 10.0f);
}

TEST_CASE(missile_hits_enemy_on_its_path_with_splash) {
    World w = emptyWorld();
    addEnemy(w, EnemyType::Tank, {400, 400});  // on the path: direct hit
    addEnemy(w, EnemyType::Tank, {400, 470});  // nearby: splash only
    addEnemy(w, EnemyType::Tank, {900, 400});  // far away: untouched
    w.launchMissile({Vec2{100, 400}, Vec2{300, 400}, Vec2{500, 400}, Vec2{700, 400}});
    run(w, 1.5f);
    CHECK(w.missiles.empty());
    // Tanks hold formation, drifting with the sway, so find them by health.
    int direct = 0, splash = 0, untouched = 0;
    for (const Enemy& e : w.enemies) {
        const float full = statsFor(EnemyType::Tank).health;
        if (e.health == full - config::kMissileDirectDamage) ++direct;
        if (e.health == full - config::kMissileSplashDamage) ++splash;
        if (e.health == full) ++untouched;
    }
    CHECK(direct == 1);
    CHECK(splash == 1);
    CHECK(untouched == 1);
}

// ------------------------------------------------------- bullets, core, player

TEST_CASE(player_bullet_destroys_enemy) {
    World w = emptyWorld();
    addEnemy(w, EnemyType::Scout, {640, 400});
    w.enemies[0].phase = 0.0f;
    w.projectiles.push_back(makeProjectile({640, 300}, {0, config::kBulletSpeed}, true));
    w.projectiles.back().velocity = normalized(w.enemies[0].position - Vec2{640, 300}) *
                                    config::kBulletSpeed;
    run(w, 0.3f);
    CHECK(w.stats.enemiesDestroyed == 1);
}

TEST_CASE(enemy_projectile_damages_core) {
    World w = emptyWorld();
    w.player.position = {200, config::kPlayerY};  // out of the way
    w.projectiles.push_back(makeProjectile({640, 250}, {0, -500}, false));
    PlayerIntent intent;
    run(w, 0.6f, intent);
    CHECK_NEAR(w.core.health, 100.0f - config::kEnemyBulletCoreDamage, 1e-3f);
}

TEST_CASE(enemy_reaching_core_damages_it) {
    World w = emptyWorld();
    w.player.position = {200, config::kPlayerY};
    Enemy& diver = addEnemy(w, EnemyType::Diver, {640, 130});
    beginDive(diver, w.core.position);
    run(w, 1.0f);
    CHECK_NEAR(w.core.health, 100.0f - statsFor(EnemyType::Diver).coreDamage, 1e-3f);
    CHECK(w.stats.enemiesDestroyed == 0);  // no points for letting it through
}

TEST_CASE(player_damage_and_lives) {
    Player p;
    CHECK(!p.damage(40));
    CHECK_NEAR(p.health, 60.0f, 1e-3f);
    CHECK(!p.damage(40));  // still inside the mercy window
    CHECK_NEAR(p.health, 60.0f, 1e-3f);
    p.invulnerable = 0.0f;
    CHECK(p.damage(80));
    CHECK(p.lives == 2);
    CHECK_NEAR(p.health, 100.0f, 1e-3f);
    for (int i = 0; i < 2; ++i) {
        p.invulnerable = 0.0f;
        p.damage(500);
    }
    CHECK(!p.alive());
}

TEST_CASE(player_stays_inside_arena) {
    Player p;
    for (int i = 0; i < 600; ++i) p.update(kStep, -1.0f, {0, 400});
    CHECK_NEAR(p.position.x, config::kPlayerMargin, 1e-3f);
    for (int i = 0; i < 600; ++i) p.update(kStep, 1.0f, {0, 0});
    CHECK_NEAR(p.position.x, config::kWorldWidth - config::kPlayerMargin, 1e-3f);
    CHECK(p.turretAngle >= config::kTurretMinAngle && p.turretAngle <= config::kTurretMaxAngle);
}

// --------------------------------------------------------------------- scoring

TEST_CASE(score_combo_and_high_score) {
    ScoreSystem s;
    for (int i = 0; i < config::kKillsPerMultiplier; ++i) CHECK(s.addKill(100) == 100);
    CHECK(s.addKill(100) == 200);  // multiplier x2
    CHECK(s.score() == 600);
    s.update(config::kComboWindow + 0.1f);
    CHECK(s.combo() == 0);
    CHECK(s.addKill(100) == 100);
    s.reset();
    CHECK(s.score() == 0);
    CHECK(s.highScore() == 700);
}

// ----------------------------------------------------------------------- waves

TEST_CASE(wave_spawns_on_a_timer) {
    World w;
    CHECK(w.enemies.empty());
    CHECK(w.remainingEnemies() == 12);
    run(w, 0.7f);
    CHECK(!w.enemies.empty() && w.enemies.size() < 10);
    run(w, 2.0f);
    CHECK(w.enemies.size() == 12);
    CHECK(w.waves.pendingSpawns() == 0);
}

TEST_CASE(waves_get_harder) {
    CHECK(WaveManager::totalWaves() >= 6);
    for (int i = 2; i <= config::kRegularWaves; ++i) {
        const WaveSpec& a = WaveManager::specFor(i - 1);
        const WaveSpec& b = WaveManager::specFor(i);
        CHECK(b.speedMultiplier >= a.speedMultiplier);
        CHECK(b.fireInterval <= a.fireInterval);
        CHECK(b.diveInterval <= a.diveInterval);
    }
}

// ------------------------------------------------------------- state machine

TEST_CASE(menu_flow) {
    Game g;
    CHECK(g.state() == GameState::MainMenu);
    g.activate(ui::ButtonAction::HowToPlay);
    CHECK(g.state() == GameState::HowToPlay);
    g.keyDown(27);
    CHECK(g.state() == GameState::MainMenu);
    const ui::Button start = ui::buttonsFor(GameState::MainMenu).front();
    click(g, {start.rect.x + 10, start.rect.y + 10});
    CHECK(g.state() == GameState::ModeSelect);
    const ui::Button campaign = ui::buttonsFor(GameState::ModeSelect).front();
    click(g, {campaign.rect.x + 10, campaign.rect.y + 10});
    CHECK(g.state() == GameState::Playing);
    g.keyDown(27);
    CHECK(g.state() == GameState::MainMenu);
    g.keyDown(27);
    CHECK(g.quitRequested());
}

TEST_CASE(pause_freezes_simulation) {
    Game g;
    g.startRun();
    run(g, 2.0f);
    g.world().energy.trySpend(60.0f);
    g.keyDown('p');
    CHECK(g.state() == GameState::Paused);
    const float time = g.world().time;
    const float energy = g.world().energy.value();
    const Vec2 first = g.world().enemies.front().position;
    run(g, 5.0f);
    CHECK_NEAR(g.world().time, time, 1e-5f);
    CHECK_NEAR(g.world().energy.value(), energy, 1e-5f);
    CHECK_NEAR(distance(first, g.world().enemies.front().position), 0.0f, 1e-5f);
    g.keyDown('p');
    CHECK(g.state() == GameState::Playing);
}

TEST_CASE(large_delta_time_is_clamped) {
    Game g;
    g.startRun();
    g.update(30.0f);  // e.g. the window was dragged for half a minute
    CHECK_NEAR(g.world().time, config::kMaxDeltaTime, 1e-5f);
}

TEST_CASE(held_keys_move_smoothly) {
    Game g;
    g.startRun();
    const float x0 = g.world().player.position.x;
    g.keyDown('D');  // upper case (caps lock) works too
    run(g, 0.5f);
    CHECK(g.world().player.position.x > x0 + 200.0f);
    g.arrow(ArrowKey::Right, true);
    g.keyUp('d');
    const float x1 = g.world().player.position.x;
    run(g, 0.2f);
    CHECK(g.world().player.position.x > x1);  // arrow still held
    g.arrow(ArrowKey::Right, false);
    const float x2 = g.world().player.position.x;
    run(g, 0.2f);
    CHECK_NEAR(g.world().player.position.x, x2, 1e-3f);
}

TEST_CASE(weapon_selection_and_cancel) {
    Game g;
    g.startRun();
    g.keyDown('3');
    CHECK(g.tool().weapon == WeaponType::Missile);
    click(g, {100, 300});
    click(g, {200, 500});
    CHECK(g.tool().controlPoints.size() == 2);
    g.mouseDown(MouseButton::Right, {200, 500}, true);
    CHECK(g.tool().controlPoints.empty());
    CHECK_NEAR(g.world().energy.value(), 100.0f, 1e-3f);
    g.keyDown('2');
    g.mouseDown(MouseButton::Left, {600, 300}, true);
    CHECK(g.tool().dragging);
    g.keyDown('1');  // switching weapon cancels the drag
    CHECK(!g.tool().dragging);
}

TEST_CASE(four_clicks_launch_a_missile) {
    Game g;
    g.startRun();
    g.keyDown('3');
    click(g, {100, 300});
    click(g, {200, 500});
    click(g, {900, 500});
    CHECK(g.world().missiles.empty());
    click(g, {1000, 300});
    CHECK(g.world().missiles.size() == 1);
    CHECK(g.tool().controlPoints.empty());
    CHECK_NEAR(g.world().energy.value(), 65.0f, 1e-3f);
}

TEST_CASE(mouse_drag_casts_weapons) {
    Game g;
    g.startRun();
    g.mouseDown(MouseButton::Left, {100, 300}, true);
    g.mouseMove({500, 450});
    g.mouseUp(MouseButton::Left, {500, 450});
    CHECK(g.world().stats.lasersFired == 1);
    g.keyDown('2');
    g.mouseDown(MouseButton::Left, {640, 300}, true);
    g.mouseUp(MouseButton::Left, {640, 400});
    CHECK(g.world().shields.size() == 1);
    CHECK(g.world().shields.front().radius == 100);
}

TEST_CASE(letterbox_clicks_and_hud_cards_do_not_draw) {
    Game g;
    g.startRun();
    g.mouseDown(MouseButton::Left, {100, 300}, false);  // outside the viewport
    CHECK(!g.tool().dragging);
    const ui::Rect card = ui::weaponCard(1);
    click(g, {card.x + 5, card.y + 5});
    CHECK(g.tool().weapon == WeaponType::Shield);
    CHECK(g.world().shields.empty());
}

TEST_CASE(resized_window_maps_mouse_correctly) {
    const Viewport vp = computeViewport(1920, 1200, config::kWorldWidth, config::kWorldHeight);
    Vec2 world;
    CHECK(screenToWorld(vp, 1200, 960, 600, config::kWorldWidth, config::kWorldHeight, world));
    CHECK_NEAR(world.x, 640.0f, 1.0f);
    CHECK_NEAR(world.y, 360.0f, 1.0f);
}

TEST_CASE(wave_complete_then_next_wave) {
    Game g;
    g.startRun();
    run(g, 3.0f);
    g.world().player.health = 20.0f;
    for (Enemy& e : g.world().enemies) g.world().destroyEnemy(e, true);
    g.update(kStep);
    g.update(kStep);
    CHECK_NEAR(g.world().player.health, 20.0f + config::kWaveHullRepair, 1e-3f);
    CHECK(g.state() == GameState::WaveComplete);
    CHECK(g.lastWaveBonus() == config::kWaveBonusPerWave);
    CHECK(g.world().stats.wavesCleared == 1);
    run(g, config::kIntermissionTime + 0.2f);
    CHECK(g.state() == GameState::CoinDrop);
    CHECK(g.board().startCoins() >= 12 + config::kWaveCoins);  // one per scout, plus the bonus
    finishDrop(g);
    CHECK(g.world().bank == g.board().banked());
    run(g, 1.0f);
    g.keyDown(' ');
    CHECK(g.state() == GameState::Shop);
    g.activate(ui::ButtonAction::NextWave);
    CHECK(g.state() == GameState::Playing);
    CHECK(g.world().waves.wave() == 2);
    CHECK(g.world().waveCoins == 0);
}

TEST_CASE(clearing_every_wave_wins) {
    Game g;
    g.startRun();
    int guard = 0;
    while (g.state() != GameState::Victory && ++guard < 60 * 400) {
        g.world().core.health = config::kCoreMaxHealth;
        g.world().player.health = config::kPlayerMaxHealth;
        if (g.world().waves.pendingSpawns() == 0) {
            for (Enemy& e : g.world().enemies) g.world().destroyEnemy(e, true);
        }
        g.update(kStep);
        skipBonus(g);
    }
    CHECK(g.state() == GameState::Victory);
    CHECK(g.world().stats.wavesCleared == WaveManager::totalWaves());
    CHECK(g.coreBonus() == static_cast<int>(config::kCoreMaxHealth) * config::kCoreBonusPerPoint);
}

TEST_CASE(core_destruction_ends_the_game) {
    Game g;
    g.startRun();
    g.world().damageCore(1000.0f);
    g.update(kStep);
    CHECK(g.state() == GameState::Playing);  // the explosion is shown first
    run(g, 4.0f);
    CHECK(g.state() == GameState::GameOver);
}

TEST_CASE(losing_all_lives_ends_the_game) {
    Game g;
    g.startRun();
    for (int i = 0; i < config::kPlayerLives; ++i) {
        g.world().player.invulnerable = 0.0f;
        g.world().damagePlayer(500.0f);
    }
    run(g, 4.0f);
    CHECK(g.state() == GameState::GameOver);
}

TEST_CASE(restart_resets_everything) {
    Game g;
    g.startRun();
    run(g, 3.0f);
    g.world().fireLaser({0, 610}, {1280, 610});
    g.world().raiseShield({640, 100}, 80);
    g.world().damageCore(30.0f);
    g.world().damagePlayer(30.0f);
    g.keyDown('3');
    click(g, {100, 300});
    const int high = g.world().score.highScore();
    g.keyDown('r');
    const World& w = g.world();
    CHECK(g.state() == GameState::Playing);
    CHECK(w.score.score() == 0);
    CHECK(w.score.highScore() == high);
    CHECK_NEAR(w.energy.value(), 100.0f, 1e-3f);
    CHECK_NEAR(w.core.health, 100.0f, 1e-3f);
    CHECK_NEAR(w.player.health, 100.0f, 1e-3f);
    CHECK(w.player.lives == config::kPlayerLives);
    CHECK(w.enemies.empty() && w.projectiles.empty() && w.lasers.empty());
    CHECK(w.shields.empty() && w.missiles.empty());
    CHECK(w.waves.wave() == 1);
    CHECK(!g.tool().active());
}

TEST_CASE(boss_wave_attacks) {
    World w;
    w.startWave(WaveManager::totalWaves());
    PlayerIntent intent;
    bool sawEnemyFire = false;
    for (int i = 0; i < 60 * 12; ++i) {
        w.core.health = 100.0f;
        w.player.health = 100.0f;
        w.update(kStep, intent);
        for (const Projectile& p : w.projectiles) sawEnemyFire = sawEnemyFire || !p.fromPlayer;
    }
    CHECK(sawEnemyFire);
    CHECK(w.bossBrain.pattern >= 3);
}

// -------------------------------------------------- coin drop, shop, upgrades

TEST_CASE(coin_board_always_finishes_and_rewards_fairly) {
    std::mt19937 rng{99};
    for (const int haul : {1, 20, 60, 250}) {
        double sum = 0.0;
        double worst = 1e9;
        double best = 0.0;
        constexpr int kRounds = 40;
        for (int round = 0; round < kRounds; ++round) {
            CoinBoard b;
            b.start(haul, rng);
            b.setPouring(true);
            int frames = 0;
            while (!b.finished() && ++frames < 60 * 40) {
                b.update(kStep);
                CHECK(b.coins().size() <= CoinBoard::kMaxCoins + 12);
            }
            CHECK(b.finished());
            int landed = 0;
            for (const Bin& bin : b.bins()) landed += bin.coins;
            CHECK(b.banked() <= landed * 3);
            const double ratio = static_cast<double>(b.banked()) / haul;
            sum += ratio;
            worst = std::min(worst, ratio);
            best = std::max(best, ratio);
        }
        std::printf("    haul %3d: average x%.2f, worst x%.2f, best x%.2f\n", haul, sum / kRounds, worst, best);
        if (haul >= 20) CHECK(sum / kRounds > 1.0 && sum / kRounds < 5.0);
    }
}

TEST_CASE(shop_spends_coins_once) {
    Game g;
    g.startRun(GameMode::BossRush);  // opens with the shop
    CHECK(g.state() == GameState::Shop);
    CHECK(g.world().bank == config::kBossRushCoins);
    g.shop().offers() = {{UpgradeId::PowerCells, false}, {UpgradeId::BulletTime, false}};
    g.keyDown('1');
    CHECK(g.world().bank == config::kBossRushCoins - priceOf(Rarity::Common));
    CHECK_NEAR(g.world().energy.maximum(), 120.0f, 1e-3f);
    g.keyDown('1');  // already sold
    g.keyDown('2');  // too expensive
    g.keyDown('4');  // no such offer
    CHECK(g.world().bank == config::kBossRushCoins - priceOf(Rarity::Common));
    CHECK(!g.world().upgrades.has(UpgradeId::BulletTime));
    g.keyDown('e');
    CHECK(g.world().bank == config::kBossRushCoins - priceOf(Rarity::Common) - Shop::kFirstReroll);
    g.keyDown('r');  // must not restart the run
    CHECK(g.state() == GameState::Shop);
    g.activate(ui::ButtonAction::NextWave);
    CHECK(g.state() == GameState::Playing);
    CHECK(g.world().waves.wave() == 1 && g.world().waves.spec().boss);
    g.startRun(GameMode::Campaign);
    CHECK(g.world().bank == 0);
    CHECK(!g.world().upgrades.has(UpgradeId::PowerCells));
    CHECK_NEAR(g.world().energy.maximum(), 100.0f, 1e-3f);
}

TEST_CASE(shop_offers_are_unique_and_respect_limits) {
    std::mt19937 rng{5};
    Upgrades owned;
    for (int i = 0; i < kUpgradeCount; ++i) {
        const UpgradeInfo& u = infoFor(static_cast<UpgradeId>(i));
        CHECK(static_cast<int>(u.id) == i);  // catalogue order matches the enum
        if (u.rarity == Rarity::Rare) {
            for (int k = 0; k < u.maxLevel; ++k) owned.add(u.id);
        }
    }
    Shop shop;
    for (int round = 0; round < 200; ++round) {
        shop.open(1 + round % 12, round % 2 == 0, owned, rng);
        CHECK(shop.offers().size() == static_cast<size_t>(Shop::kOffers));
        bool legendary = false;
        for (size_t i = 0; i < shop.offers().size(); ++i) {
            const UpgradeInfo& u = infoFor(shop.offers()[i].id);
            CHECK(u.rarity != Rarity::Rare);
            legendary = legendary || u.rarity == Rarity::Legendary;
            for (size_t j = 0; j < i; ++j) CHECK(shop.offers()[j].id != shop.offers()[i].id);
        }
        if (round % 2 == 0) CHECK(legendary);  // after a boss
    }
    for (int i = 0; i < kUpgradeCount; ++i) {
        while (owned.canTake(static_cast<UpgradeId>(i)) && owned.level(static_cast<UpgradeId>(i)) < 9) {
            owned.add(static_cast<UpgradeId>(i));
        }
    }
    shop.open(12, true, owned, rng);  // everything owned: only the repeatable one is left
    CHECK(shop.offers().size() == 1);
}

TEST_CASE(weapon_upgrades_work) {
    World w = emptyWorld();
    w.applyUpgrade(UpgradeId::TwinCannon);
    w.applyUpgrade(UpgradeId::HeavyRounds);
    PlayerIntent intent;
    intent.firing = true;
    w.update(kStep, intent);
    CHECK(w.projectiles.size() == 2);
    CHECK_NEAR(w.projectiles.front().damage, 2.0f, 1e-3f);

    w = emptyWorld();
    w.applyUpgrade(UpgradeId::PrismLaser);
    w.applyUpgrade(UpgradeId::LeanRaster);
    w.fireLaser({200, 400}, {600, 400});
    CHECK(w.lasers.size() == 3);
    CHECK_NEAR(w.energy.value(), 100.0f - 18.0f, 1e-3f);

    w = emptyWorld();
    w.applyUpgrade(UpgradeId::SupernovaLine);
    addEnemy(w, EnemyType::Scout, {400, 400});
    addEnemy(w, EnemyType::Tank, {400, 480});  // beside the line, inside the explosion
    w.fireLaser({200, 400}, {600, 400});
    CHECK_NEAR(w.enemies[1].health, statsFor(EnemyType::Tank).health - 3.0f, 1e-3f);

    w = emptyWorld();
    w.applyUpgrade(UpgradeId::TwinCurve);
    w.launchMissile({Vec2{100, 300}, Vec2{200, 500}, Vec2{600, 500}, Vec2{700, 300}});
    CHECK(w.missiles.size() == 2);
    CHECK_NEAR(w.missiles[1].control[1].y, 100.0f, 1e-2f);  // mirrored about the chord
    w.applyUpgrade(UpgradeId::ClusterCurve);
    w.explodeMissile(w.missiles[0], nullptr);
    CHECK(w.projectiles.size() == 10);
}

TEST_CASE(piercing_bullet_hits_each_enemy_once) {
    World w = emptyWorld();
    addEnemy(w, EnemyType::Tank, {640, 400});
    Projectile shot = makeProjectile({640, 300}, {0, 300}, true);
    shot.pierce = 2;
    w.projectiles.push_back(shot);
    run(w, 1.0f);
    CHECK(w.enemies.size() == 1);
    CHECK_NEAR(w.enemies[0].health, statsFor(EnemyType::Tank).health - 1.0f, 1e-3f);
}

TEST_CASE(mirror_shield_returns_fire) {
    World w = emptyWorld();
    w.applyUpgrade(UpgradeId::MirrorShield);
    w.raiseShield(w.core.position, 150);
    w.projectiles.push_back(makeProjectile({300, 260}, normalized(w.core.position - Vec2{300, 260}) * 400.0f, false));
    run(w, 1.0f);
    CHECK(w.projectiles.size() == 1 && w.projectiles[0].fromPlayer);
    CHECK_NEAR(w.core.health, 100.0f, 1e-3f);
}

TEST_CASE(phoenix_core_saves_the_core_once) {
    World w = emptyWorld();
    w.applyUpgrade(UpgradeId::PhoenixCore);
    w.damageCore(1000.0f);
    CHECK(!w.defeated());
    CHECK_NEAR(w.core.health, 50.0f, 1e-3f);
    w.damageCore(1000.0f);
    CHECK(w.defeated());
}

TEST_CASE(bullet_time_slows_the_battle_for_a_limited_time) {
    Game g;
    g.startRun();
    g.world().applyUpgrade(UpgradeId::BulletTime);
    g.mouseDown(MouseButton::Left, {300, 400}, true);
    const float t0 = g.world().time;
    run(g, 1.0f);
    CHECK_NEAR(g.world().time - t0, 0.4f, 0.03f);
    run(g, 3.0f);
    const float t1 = g.world().time;
    run(g, 1.0f);
    CHECK_NEAR(g.world().time - t1, 1.0f, 0.03f);
}

TEST_CASE(pickups_are_collected_by_the_ship) {
    World w = emptyWorld();
    w.player.health = 50.0f;
    w.energy.trySpend(80.0f);
    for (int i = 0; i < static_cast<int>(PickupType::Count); ++i) {
        w.pickups.push_back({w.player.position + Vec2{0, 30}, static_cast<PickupType>(i), 0.0f, true});
    }
    w.pickups.push_back({{60, 300}, PickupType::Coins, 0.0f, true});  // out of reach: falls away
    run(w, 4.0f);
    CHECK(w.pickups.empty());
    CHECK(w.waveCoins == 1 + 5);
    CHECK_NEAR(w.player.health, 80.0f, 1e-3f);
    CHECK(w.overdrive > 0.0f);
}

TEST_CASE(game_modes) {
    CHECK(WaveManager::waveCount(GameMode::Endless) == 0);
    for (int wave = 1; wave <= 60; ++wave) {
        const WaveSpec s = WaveManager::specFor(GameMode::Endless, wave);
        CHECK(s.boss == (wave % 6 == 0));
        World w;
        w.reset(GameMode::Endless);
        w.startWave(wave);
        CHECK(w.waves.wave() == wave && !w.waves.isFinalWave());
        run(w, 8.0f);
        for (const Enemy& e : w.enemies) CHECK(e.slot.y > config::kPlayerY + 100.0f);  // formation fits
    }
    for (int wave = 1; wave <= WaveManager::waveCount(GameMode::BossRush); ++wave) {
        CHECK(WaveManager::specFor(GameMode::BossRush, wave).boss);
    }
    World hard;
    hard.reset(GameMode::Hardcore);
    CHECK(hard.player.lives == 1);
    CHECK(hard.coinsToDrop() == 2 * config::kWaveCoins);
    Game g;
    g.activate(ui::ButtonAction::Start);
    g.keyDown('4');
    CHECK(g.state() == GameState::Playing && g.mode() == GameMode::Hardcore);
}

TEST_CASE(sounds_are_queued_and_bounded) {
    Game g;
    g.startRun();
    CHECK(g.music() == Music::Battle);
    bool fanfare = false;
    for (const Sound s : g.takeSounds()) fanfare = fanfare || s == Sound::WaveStart;
    CHECK(fanfare);
    for (int i = 0; i < 1000; ++i) g.world().sounds.push(Sound::Shoot);
    CHECK(g.takeSounds().size() <= 48);
    CHECK(g.takeSounds().empty());
}

int main() { return testfw::runAll("GameplayTests"); }
