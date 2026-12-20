// UIManager.cpp - composes each frame according to the game state.

#include "ui/UIManager.h"

#include <GL/freeglut.h>

#include <cmath>

#include "graphics/EffectsRenderer.h"
#include "graphics/Renderer.h"
#include "graphics/SceneRenderer.h"
#include "graphics/XRayOverlay.h"
#include "ui/Screens.h"

namespace raster {
namespace ui {

namespace {

// The arena: drawn inside its own matrix so screen shake never moves the HUD.
void drawArena(const Game& game, bool live) {
    const World& w = game.world();
    glPushMatrix();
    if (w.shake > 0.0f && game.state() != GameState::Paused) {
        const float s = w.shake * w.shake * 14.0f;
        glTranslatef(s * std::sin(game.uiTime() * 71.0f), s * std::cos(game.uiTime() * 89.0f), 0.0f);
    }
    scene::drawEnergyCore(w.core);
    effects::drawShields(w);
    effects::drawBossTelegraph(w);
    for (const Enemy& e : w.enemies) scene::drawEnemy(e);
    effects::drawPickups(w);
    effects::drawProjectiles(w);
    effects::drawMissiles(w);
    scene::drawPlayer(w.player);
    effects::drawLasers(w);
    effects::drawParticles(w);
    if (live) effects::drawPreview(w, game.tool(), game.mouse(), game.uiTime());
    glPopMatrix();

    if (w.redFlash > 0.0f) {  // damage vignette on all four edges
        const Color edge = palette::kEnemy.withAlpha(w.redFlash * 0.5f);
        const Color none = palette::kEnemy.withAlpha(0.0f);
        gfx::gradientRect(0, 0, config::kWorldWidth, 90.0f, edge, none);
        gfx::gradientRect(0, config::kWorldHeight - 90.0f, config::kWorldWidth, 90.0f, none, edge);
    }
}

}  // namespace

void render(const Game& game) {
    gfx::beginFrame(palette::kBackground);
    const GameState state = game.state();
    scene::drawBackground(game.sceneTime());

    switch (state) {
        case GameState::MainMenu: drawMainMenu(game); break;
        case GameState::HowToPlay: drawHowToPlay(game); break;
        case GameState::ModeSelect: drawModeSelect(game); break;
        case GameState::CoinDrop: drawCoinDrop(game); break;
        case GameState::Shop: drawShop(game); break;
        case GameState::Playing:
        case GameState::WaveComplete:
            drawArena(game, true);
            if (game.xray()) xray::draw(game);
            drawHud(game);
            if (state == GameState::WaveComplete) drawWaveComplete(game);
            break;
        case GameState::Paused:
            drawArena(game, false);
            if (game.xray()) xray::draw(game);
            drawHud(game);
            drawPause(game);
            break;
        case GameState::GameOver:
            drawArena(game, false);
            drawGameOver(game);
            break;
        case GameState::Victory:
            drawArena(game, false);
            drawVictory(game);
            break;
    }

    scene::drawArenaBorder(game.sceneTime());

    // Smooth transition: a fading veil with a sweeping scan line.
    const float k = game.transition();
    if (k > 0.0f) {
        gfx::fillRect(0, 0, config::kWorldWidth, config::kWorldHeight,
                      palette::kBackground.withAlpha(k * k));
        const float y = config::kWorldHeight * (1.0f - k);
        gfx::glowLine({0.0f, y}, {config::kWorldWidth, y}, palette::kLaser.withAlpha(k), 2.0f);
    }
}

}  // namespace ui
}  // namespace raster
