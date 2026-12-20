#pragma once
// Screens.h - HUD and full-screen menus.

#include <string>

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
// One standard menu button; `label` may differ from the layout's (reroll price).
void drawButton(const Game& game, const Button& button, int index, const std::string& label);

// BonusScreens.cpp
void drawModeSelect(const Game& game);
void drawCoinDrop(const Game& game);
void drawShop(const Game& game);

}  // namespace ui
}  // namespace raster
