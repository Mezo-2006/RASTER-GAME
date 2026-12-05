#pragma once
// Enemy.h - the four alien classes plus the boss (logic only, no OpenGL).

#include <array>

#include "math/Vec2.h"

namespace raster {

enum class EnemyType { Scout, Striker, Tank, Diver, Boss };

enum class EnemyState {
    Entering,   // flying along a Bezier path into its formation slot
    Formation,  // synchronised sinusoidal movement
    Diving,     // attacking the core or the player
    Returning   // flying back to its slot
};

// Per-type constants.
struct EnemyStats {
    float health;
    float radius;
    float diveSpeed;
    float coreDamage;  // damage dealt when it reaches the core
    int score;
};

const EnemyStats& statsFor(EnemyType type);
const char* enemyName(EnemyType type);

struct Enemy {
    int id = 0;
    EnemyType type = EnemyType::Scout;
    EnemyState state = EnemyState::Formation;
    Vec2 position;
    Vec2 previousPosition;
    Vec2 slot;  // home position inside the formation
    Vec2 diveTarget;
    Vec2 velocity;
    std::array<Vec2, 4> entryPath{};
    float entryT = 0.0f;
    float health = 1.0f;
    float maxHealth = 1.0f;
    float radius = 16.0f;
    float age = 0.0f;
    float phase = 0.0f;  // de-synchronises individual wobble
    float fireCooldown = 2.0f;
    float hitFlash = 0.0f;
    float contactCooldown = 0.0f;  // prevents one touch counting every frame
    float heading = -90.0f;        // facing direction in degrees
    bool alive = true;

    // Applies damage; returns true when this call took the last health point.
    // The World then destroys the enemy (effects, score, removal).
    bool applyDamage(float amount);
};

// Everything outside the enemy that its movement depends on.
struct EnemyContext {
    float formationTime = 0.0f;  // shared clock => the whole wave moves in step
    Vec2 playerPosition;
    Vec2 corePosition;
    float speedMultiplier = 1.0f;
};

Enemy makeEnemy(int id, EnemyType type, const Vec2& slot, float phase);

// Shared sinusoidal offset of the formation at time t.
Vec2 formationOffset(EnemyType type, float t, float phase);

// Starts a Bezier entry flight from `start` to the enemy's slot.
void beginEntry(Enemy& enemy, const Vec2& start);

// Breaks formation towards a target.
void beginDive(Enemy& enemy, const Vec2& target);

void updateEnemy(Enemy& enemy, float dt, const EnemyContext& context);

}  // namespace raster
