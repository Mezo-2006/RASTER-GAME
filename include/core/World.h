#pragma once
// World.h - all gameplay objects of one run and how they evolve over time.
// No OpenGL and no input handling here, so every rule can be unit-tested.

#include <array>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "audio/SoundEvents.h"
#include "entities/Enemy.h"
#include "entities/EnergyCore.h"
#include "entities/Pickup.h"
#include "entities/Player.h"
#include "entities/Projectile.h"
#include "graphics/ParticleSystem.h"
#include "math/Color.h"
#include "systems/EnergySystem.h"
#include "systems/ScoreSystem.h"
#include "systems/Upgrades.h"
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

    // New run (keeps the session high score).
    void reset(GameMode mode = GameMode::Campaign);
    void startWave(int wave);
    void update(float dt, const PlayerIntent& intent);

    // ---- The three drawing weapons ------------------------------------------
    ActionResult fireLaser(const Vec2& from, const Vec2& to);
    ActionResult raiseShield(const Vec2& center, float dragDistance);
    ActionResult launchMissile(const std::array<Vec2, 4>& control);

    // ---- Coins and upgrades --------------------------------------------------
    void applyUpgrade(UpgradeId id);
    void collect(const Pickup& pickup);
    int coinsToDrop() const;             // coins of this wave, with all bonuses
    float energyCost(float base) const;  // weapon price after discounts
    float missileBlastRadius() const;
    float missileDamage(bool direct) const;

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
    std::vector<Pickup> pickups;
    ParticleSystem particles;
    SoundQueue sounds;
    EnergySystem energy;
    ScoreSystem score;
    WaveManager waves;
    BossBrain bossBrain;
    RunStats stats;
    Upgrades upgrades;
    int bank = 0;            // coins to spend in the shop
    int waveCoins = 0;       // coins earned in this wave
    float overdrive = 0.0f;  // seconds of double fire rate left
    bool phoenixUsed = false;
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
    void updatePickups(float dt);
    void dropLoot(const Enemy& enemy);
    void castBeam(const Vec2& from, const Vec2& to);
    void removeDead();
    bool coreDestructionShown_ = false;
};

}  // namespace raster
