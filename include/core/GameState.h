#pragma once

namespace raster {

enum class GameState {
    MainMenu,
    HowToPlay,
    Playing,
    Paused,
    WaveComplete,
    GameOver,
    Victory
};

// The three drawing-based weapons.
enum class WeaponType { Laser, Shield, Missile };

}  // namespace raster
