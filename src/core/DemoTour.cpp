#include "core/DemoTour.h"

#include <utility>

namespace raster {

namespace {

void click(Game& g, const Vec2& at) {
    g.mouseDown(MouseButton::Left, at, true);
    g.mouseUp(MouseButton::Left, at);
}

void drag(Game& g, const Vec2& from, const Vec2& to) {
    g.mouseDown(MouseButton::Left, from, true);
    g.mouseMove(to);
    g.mouseUp(MouseButton::Left, to);
}

// Keeps the staged run alive and fully charged between screenshots.
void refill(Game& g) {
    World& w = g.world();
    w.energy.reset();
    w.core.health = config::kCoreMaxHealth;
    w.player.health = config::kPlayerMaxHealth;
    w.player.lives = config::kPlayerLives;
}

void destroyAll(Game& g) {
    for (Enemy& e : g.world().enemies) g.world().destroyEnemy(e, true);
}

void shieldCore(Game& g) {
    g.keyDown('2');
    drag(g, {640.0f, 100.0f}, {640.0f, 236.0f});
}

void missile(Game& g) {
    g.keyDown('3');
    click(g, {210.0f, 170.0f});
    click(g, {150.0f, 520.0f});
    click(g, {700.0f, 300.0f});
    click(g, {770.0f, 590.0f});
}

}  // namespace

void DemoTour::add(int frames, std::function<void(Game&)> action, std::string shot) {
    steps_.push_back({frames, std::move(action), std::move(shot)});
}

DemoTour::DemoTour() {
    add(100, [](Game& g) { g.mouseMove({640.0f, 326.0f}); }, "01_start_screen");
    add(70, [](Game& g) { g.activate(ui::ButtonAction::HowToPlay); }, "02_how_to_play");

    add(70, [](Game& g) { g.activate(ui::ButtonAction::Start); }, "14_mode_select");

    // Laser: preview while dragging, then the beam.
    add(360, [](Game& g) { g.startRun(); g.mouseMove({620.0f, 500.0f}); });
    add(30, [](Game& g) {
        g.keyDown('1');
        g.mouseDown(MouseButton::Left, {190.0f, 360.0f}, true);
        g.mouseMove({1080.0f, 600.0f});
    }, "03_laser_preview");
    add(6, [](Game& g) { g.mouseUp(MouseButton::Left, {1080.0f, 600.0f}); }, "04_laser_fired");

    // Busy mid-game frame with all three weapons.
    add(430, [](Game& g) { g.world().startWave(4); refill(g); });
    add(40, [](Game& g) {
        refill(g);
        shieldCore(g);
        g.keyDown('d');
        g.keyDown(' ');
        g.mouseMove({760.0f, 520.0f});
    });
    add(22, [](Game& g) { refill(g); missile(g); });
    add(7, [](Game& g) {
        refill(g);
        g.keyUp('d');
        g.keyDown('1');
        drag(g, {330.0f, 640.0f}, {1010.0f, 400.0f});
        g.mouseMove({760.0f, 520.0f});
    }, "05_gameplay");

    // X-Ray views.
    add(80, [](Game& g) {
        g.keyUp(' ');
        refill(g);
        g.keyDown('x');
        g.keyDown('1');
        g.mouseDown(MouseButton::Left, {420.0f, 250.0f}, true);
        g.mouseMove({1120.0f, 560.0f});
    }, "06_xray_bresenham");
    add(80, [](Game& g) {
        refill(g);
        g.mouseDown(MouseButton::Right, {420.0f, 250.0f}, true);
        g.keyDown('2');
        g.mouseDown(MouseButton::Left, {760.0f, 370.0f}, true);
        g.mouseMove({760.0f, 530.0f});
    }, "07_xray_midpoint");
    add(55, [](Game& g) {
        refill(g);
        g.mouseDown(MouseButton::Right, {760.0f, 370.0f}, true);
        g.keyDown('3');
        click(g, {420.0f, 200.0f});  // placed to the right of the X-Ray panel
        click(g, {400.0f, 540.0f});
        click(g, {960.0f, 300.0f});
        click(g, {900.0f, 600.0f});
        g.mouseMove({1120.0f, 300.0f});
    }, "08_xray_bezier");

    add(50, [](Game& g) { g.keyDown('x'); g.keyDown('p'); g.mouseMove({640.0f, 386.0f}); }, "09_pause");

    // Wave complete banner.
    add(420, [](Game& g) { g.keyDown('p'); g.world().startWave(2); refill(g); });
    add(60, [](Game& g) { destroyAll(g); }, "10_wave_complete");

    // Bonus round and shop.
    add(260, [](Game&) {});
    add(105, [](Game& g) { g.mouseMove({560.0f, 400.0f}); g.keyDown(' '); }, "15_coin_drop");
    add(1200, [](Game& g) { g.mouseMove({700.0f, 400.0f}); }, "16_coin_total");
    add(70, [](Game& g) {
        g.keyUp(' ');
        g.keyDown(' ');
        g.world().bank = 300;
        g.shop().offers() = {{UpgradeId::RapidLoader, false}, {UpgradeId::WideBeam, false},
                             {UpgradeId::MirrorShield, false}, {UpgradeId::BulletTime, false}};
        g.keyDown('1');
        g.mouseMove({1060.0f, 400.0f});
    }, "17_shop");

    // Boss fight.
    add(520, [](Game& g) {
        g.startRun();
        g.world().startWave(WaveManager::totalWaves());
    });
    add(200, [](Game& g) { refill(g); shieldCore(g); g.mouseMove({640.0f, 560.0f}); g.keyDown(' '); });
    add(24, [](Game& g) {
        refill(g);
        g.world().shields.clear();
        shieldCore(g);
        missile(g);
    }, "11_boss");

    // Defeat.
    add(300, [](Game& g) { g.keyUp(' '); g.world().damageCore(1000.0f); }, "12_game_over");

    // Victory.
    add(420, [](Game& g) {
        g.startRun();
        g.world().startWave(WaveManager::totalWaves());
    });
    add(300, [](Game& g) { destroyAll(g); }, "13_victory");
}

std::string DemoTour::advance(Game& game) {
    if (finished()) return "";
    const Step& step = steps_[next_];
    if (frame_ == 0 && step.action) step.action(game);
    if (++frame_ < step.frames) return "";
    frame_ = 0;
    ++next_;
    return step.shot;
}

}  // namespace raster
