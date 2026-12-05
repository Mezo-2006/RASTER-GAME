#pragma once
// World.h - all gameplay objects of one run and how they evolve over time.
// No OpenGL and no input handling here, so every rule can be unit-tested.

#include <array>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "entities/Enemy.h"
#include "entities/EnergyCore.h"
#include "entities/Player.h"
#include "entities/Projectile.h"
#include "graphics/ParticleSystem.h"
#include "math/Color.h"
#include "systems/EnergySystem.h"
#include "systems/ScoreSystem.h"
#include "systems/WaveManager.h"
#include "weapons/BezierMissile.h"
#include "weapons/Laser.h"
#include "weapons/Shield.h"

namespace raster {

// What the player wants to do this frame.
struct PlayerIntent {
    float moveAxis = 0.0f;
    Vec2 aim{config::kWorldWidth * 0.5f, 500.0f};
    bool firing = false;
};

struct RunStats {
    int enemiesDestroyed = 0;
    int wavesCleared = 0;
    int shotsFired = 0;
    int lasersFired = 0;
    int shieldsRaised = 0;
    int missilesLaunched = 0;
    int projectilesBlocked = 0;
    float playTime = 0.0f;
};

enum class ActionResult { Ok, NotEnoughEnergy, TooShort, LimitReached };

struct BossBrain {
    float attackTimer = 3.0f;
    int pattern = 0;
};

class World {
public:
    World();

    void reset();  // new run (keeps the session high score)
    void startWave(int wave);
    void update(float dt, const PlayerIntent& intent);

    // ---- The three drawing weapons ------------------------------------------
    ActionResult fireLaser(const Vec2& from, const Vec2& to);
    ActionResult raiseShield(const Vec2& center, float dragDistance);
    ActionResult launchMissile(const std::array<Vec2, 4>& control);

    // ---- Events shared with the combat and boss systems ---------------------
    void damageEnemy(Enemy& enemy, float amount);
    void destroyEnemy(Enemy& enemy, bool awardScore);  // explosion + bookkeeping
    void damageCore(float amount);
    void damagePlayer(float amount);
    void explodeMissile(BezierMissile& missile, Enemy* directHit);
    void notify(const std::string& text, const Color& color, float seconds = 1.6f);

    bool defeated() const { return core.destroyed() || !player.alive(); }
    bool waveCleared() const { return waves.cleared(enemies); }
    int remainingEnemies() const { return waves.remaining(enemies); }

    // ---- State (read by the renderer) ---------------------------------------
    Player player;
    EnergyCore core;
    std::vector<Enemy> enemies;
    std::vector<Projectile> projectiles;
    std::vector<Laser> lasers;
    std::vector<Shield> shields;
    std::vector<BezierMissile> missiles;
    ParticleSystem particles;
    EnergySystem energy;
    ScoreSystem score;
    WaveManager waves;
    BossBrain bossBrain;
    RunStats stats;
    std::mt19937 rng{90210};

    float time = 0.0f;
    float shake = 0.0f;       // screen shake strength, decays to 0
    float redFlash = 0.0f;    // full-screen warning flash
    float slowMotion = 0.0f;  // seconds of slow motion left

    std::string message;
    Color messageColor = palette::kText;
    float messageTime = 0.0f;

    // Last used geometry, kept for the X-Ray overlay after the effect has faded.
    std::optional<Laser> lastLaser;
    std::optional<std::array<Vec2, 4>> lastCurve;

private:
    void updateShooting(float dt, const PlayerIntent& intent);
    void updateEnemies(float dt);
    void removeDead();
    bool coreDestructionShown_ = false;
};

}  // namespace raster
