#pragma once

namespace raster {

enum class GameState {
    MainMenu,
    HowToPlay,
    ModeSelect,
    Playing,
    Paused,
    WaveComplete,
    CoinDrop,  // bonus round: pour the coins of the wave
    Shop,      // spend them on upgrades
    GameOver,
    Victory
};

enum class GameMode { Campaign, Endless, BossRush, Hardcore };

// The three drawing-based weapons.
enum class WeaponType { Laser, Shield, Missile };

}  // namespace raster
