#pragma once
// BossController.h - the attack patterns of the OVERMIND.

namespace raster {

class World;

namespace boss {

constexpr float kTelegraphTime = 0.7f;  // warning glow before each attack

void update(World& world, float dt);

}  // namespace boss
}  // namespace raster
