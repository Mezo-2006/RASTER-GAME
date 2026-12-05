#pragma once
// Screens.h - HUD and full-screen menus.

#include "core/Game.h"

namespace raster {
namespace ui {

void drawHud(const Game& game);
void drawMainMenu(const Game& game);
void drawHowToPlay(const Game& game);
void drawPause(const Game& game);
void drawWaveComplete(const Game& game);
void drawGameOver(const Game& game);
void drawVictory(const Game& game);
void drawButtons(const Game& game);

}  // namespace ui
}  // namespace raster
