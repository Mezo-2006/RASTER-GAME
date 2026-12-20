#pragma once
// Config.h - every tunable number in one place. Change balance here, nowhere else.

namespace raster {
namespace config {

// ---- Window / world ---------------------------------------------------------
constexpr float kWorldWidth = 1280.0f;
constexpr float kWorldHeight = 720.0f;
constexpr int kWindowWidth = 1280;
constexpr int kWindowHeight = 720;
constexpr float kTargetFrameMs = 1000.0f / 60.0f;
constexpr float kMaxDeltaTime = 0.05f;  // a stalled window never causes a huge jump

// ---- Player -----------------------------------------------------------------
constexpr float kPlayerY = 180.0f;
constexpr float kPlayerSpeed = 460.0f;
constexpr float kPlayerRadius = 24.0f;
constexpr float kPlayerMargin = 44.0f;
constexpr float kPlayerMaxHealth = 100.0f;
constexpr int kPlayerLives = 3;
constexpr float kPlayerInvulnerableTime = 2.2f;
constexpr float kFireCooldown = 0.24f;
constexpr float kBulletSpeed = 760.0f;
constexpr float kBulletRadius = 4.0f;
constexpr float kBulletDamage = 1.0f;
constexpr float kTurretMinAngle = 15.0f;
constexpr float kTurretMaxAngle = 165.0f;

// ---- Energy core ------------------------------------------------------------
constexpr float kCoreX = kWorldWidth * 0.5f;
constexpr float kCoreY = 66.0f;
constexpr float kCoreRadius = 34.0f;
constexpr float kCoreMaxHealth = 100.0f;

// ---- Energy -----------------------------------------------------------------
constexpr float kMaxEnergy = 100.0f;
constexpr float kEnergyRegenPerSecond = 8.0f;
constexpr float kLaserCost = 20.0f;
constexpr float kShieldMinCost = 25.0f;
constexpr float kShieldMaxCost = 45.0f;
constexpr float kMissileCost = 35.0f;

// ---- Laser (Bresenham) ------------------------------------------------------
constexpr float kLaserDamage = 3.0f;
constexpr float kLaserHalfWidth = 5.0f;
constexpr float kLaserDuration = 0.45f;
constexpr float kLaserMinLength = 14.0f;

// ---- Shield (Midpoint circle) -----------------------------------------------
constexpr int kShieldMinRadius = 40;
constexpr int kShieldMaxRadius = 170;
constexpr int kShieldDurability = 8;
constexpr float kShieldLifetime = 8.0f;
constexpr int kMaxActiveShields = 3;
constexpr int kShieldRamCost = 3;  // durability lost when a diving enemy hits it

// ---- Missile (cubic Bezier) -------------------------------------------------
constexpr float kMissileSpeed = 560.0f;
constexpr float kMissileRadius = 9.0f;
constexpr float kMissileDirectDamage = 6.0f;
constexpr float kMissileSplashDamage = 3.0f;
constexpr float kMissileBlastRadius = 95.0f;
constexpr int kMissilePreviewSamples = 90;
constexpr int kMissileArcSamples = 192;
constexpr float kMissileMaxStep = 6.0f;  // collision sub-step length in world units

// ---- Enemies ----------------------------------------------------------------
constexpr float kEnemyBulletSpeed = 300.0f;
constexpr float kEnemyBulletRadius = 6.0f;
constexpr float kEnemyBulletPlayerDamage = 12.0f;
constexpr float kEnemyBulletCoreDamage = 4.0f;
constexpr float kRamPlayerDamage = 24.0f;
constexpr float kEntryDuration = 1.8f;

// ---- Waves ------------------------------------------------------------------
constexpr int kRegularWaves = 5;
constexpr bool kBossWaveEnabled = true;
constexpr float kIntermissionTime = 3.2f;
constexpr float kWaveHullRepair = 45.0f;  // hull restored after each cleared wave
constexpr float kSpawnInterval = 0.12f;
constexpr float kFormationTop = 610.0f;
constexpr float kFormationSpacingX = 78.0f;
constexpr float kFormationSpacingY = 56.0f;

// ---- Boss -------------------------------------------------------------------
constexpr float kBossHealth = 150.0f;
constexpr float kBossY = 505.0f;

// ---- Coins and pickups ---------------------------------------------------------
constexpr int kWaveCoins = 8;           // granted on top of the coins from kills
constexpr int kBossRushCoins = 120;     // starting money of Boss Rush
constexpr int kDrumstickChance = 35;    // percent per enemy
constexpr int kGiftChance = 10;         // percent per enemy; tanks x3
constexpr float kPickupReach = 42.0f;
constexpr float kOverdriveTime = 7.0f;  // double fire rate
constexpr float kFocusTime = 3.0f;      // longest Bullet Time slow-down

// ---- Scoring ----------------------------------------------------------------
constexpr int kWaveBonusPerWave = 500;
constexpr int kCoreBonusPerPoint = 20;
constexpr float kComboWindow = 2.5f;
constexpr int kKillsPerMultiplier = 4;
constexpr int kMaxMultiplier = 4;

}  // namespace config
}  // namespace raster
