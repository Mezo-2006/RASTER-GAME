// Phase 1: scene composition and the initial HUD.

#include "ui/UIManager.h"

#include <string>

#include "graphics/RasterAlgorithms.h"
#include "graphics/Renderer.h"
#include "graphics/SceneRenderer.h"

namespace raster {
namespace ui {

void render(const Game& game) {
    gfx::beginFrame(palette::kBackground);
    scene::drawBackground(game.time());
    scene::drawArenaBorder(game.time());
    scene::drawEnergyCore(game.core());
    for (const Enemy& e : game.enemies()) scene::drawEnemy(e);
    scene::drawPlayer(game.player());

    if (game.dragging()) {  // preview uses the very same Bresenham output
        const Point a = toPoint(game.dragStart());
        const Point b = toPoint(game.mouse());
        gfx::points(bresenhamLine(a.x, a.y, b.x, b.y), palette::kLaser.withAlpha(0.35f), 1.5f);
    }
    if (game.laserTimer() > 0.0f) {
        const float fade = clampf(game.laserTimer() / config::kLaserDuration, 0.0f, 1.0f);
        gfx::glowPoints(game.laser(), palette::kLaser.withAlpha(fade), 3.0f);
    }

    // ---- Initial HUD
    gfx::panel(18, 650, 300, 52, palette::kLaser);
    gfx::glowText(32, 675, 16, "RASTER", palette::kLaser);
    gfx::text(32, 658, 9, "PHASE 1 PROTOTYPE", palette::kTextDim);

    gfx::panel(962, 650, 300, 52, palette::kCore);
    gfx::text(976, 679, 11, "CORE INTEGRITY", palette::kText);
    gfx::bar(976, 660, 272, 9, game.core().health / config::kCoreMaxHealth, palette::kCore);

    gfx::panel(18, 18, 330, 72, palette::kShield);
    gfx::text(32, 68, 10, "A / D  OR  ARROWS : MOVE", palette::kText);
    gfx::text(32, 50, 10, "MOUSE : AIM    DRAG : LASER DEMO", palette::kText);
    gfx::text(32, 32, 10, "P : PAUSE   R : RESTART   ESC : EXIT", palette::kTextDim);

    gfx::text(1262, 28, 10, "ENEMIES " + std::to_string(game.enemies().size()), palette::kEnemy,
              gfx::Align::Right);
    if (game.paused()) {
        gfx::fillRect(0, 0, config::kWorldWidth, config::kWorldHeight,
                      palette::kBackground.withAlpha(0.6f));
        gfx::glowText(640, 350, 42, "PAUSED", palette::kText, gfx::Align::Center, 3.0f);
    }
}

}  // namespace ui
}  // namespace raster
