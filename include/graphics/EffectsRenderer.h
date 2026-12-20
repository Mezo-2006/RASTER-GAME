#pragma once
// EffectsRenderer.h - draws weapons, projectiles, particles and drawing previews.

#include "core/World.h"
#include "weapons/DrawingTool.h"

namespace raster {
namespace effects {

void drawShields(const World& world);
void drawLasers(const World& world);
void drawMissiles(const World& world);
void drawProjectiles(const World& world);
void drawPickups(const World& world);
void drawBossTelegraph(const World& world);
void drawParticles(const World& world);
// Live preview of the shape being drawn, plus the aiming reticle.
void drawPreview(const World& world, const DrawingTool& tool, const Vec2& mouse, float time);

}  // namespace effects
}  // namespace raster
