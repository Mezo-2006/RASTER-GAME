#pragma once
// CombatSystem.h - applies the CollisionSystem maths to the entities in a World.

namespace raster {

class World;

namespace combat {

// Moves missiles in short sub-steps, testing enemies at every step.
void updateMissiles(World& world, float dt);

// Projectiles vs shields / enemies / player / core, and enemy body contacts.
void resolveCollisions(World& world);

}  // namespace combat
}  // namespace raster
