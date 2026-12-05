#pragma once
// SceneRenderer.h - draws the arena and the entities. Read-only on game data.

#include "entities/Enemy.h"
#include "entities/EnergyCore.h"
#include "entities/Player.h"

namespace raster {
namespace scene {

void drawBackground(float time);
void drawArenaBorder(float time);
void drawPlayer(const Player& player);
void drawEnergyCore(const EnergyCore& core);
void drawEnemy(const Enemy& enemy);
// Small ship icon (used for the lives counter).
void drawShipIcon(float x, float y, float scale);

}  // namespace scene
}  // namespace raster
