#pragma once
// SoundEvents.h - what the game wants to hear. Gameplay only queues events here;
// main.cpp drains the queue into the audio engine, so the rules stay testable.

#include <vector>

namespace raster {

enum class Sound {
    Shoot,         // cannon, very frequent: short and soft
    LaserBeam,     // a drawn laser fires
    ShieldUp,
    ShieldHit,
    MissileLaunch,
    Explosion,     // missile blast
    EnemyHit,      // damaged but not destroyed, frequent
    EnemyDown,     // space chicken destroyed: a comic squawk/cluck with a pop
    EnemyShoot,    // an egg is laid: soft "plop"
    BossDown,
    PlayerHit,
    ShipLost,
    CoreHit,
    Pickup,        // gift caught
    Munch,         // drumstick eaten
    Denied,        // not enough energy / coins
    MenuMove,
    MenuSelect,
    WaveStart,     // short fanfare
    WaveClear,     // longer fanfare
    CoinPour,      // frequent
    CoinGood,      // a coin passes x2 / +N, frequent
    CoinBad,       // a coin passes HALF / -N, frequent
    CoinLand,      // frequent
    Buy,
    BuyLegendary,
    GameOver,
    Victory,
    Count
};

enum class Music { None, Menu, Battle, Boss, Bonus };

// Bounded, because tests and minimised windows may never drain it.
class SoundQueue {
public:
    void push(Sound s) {
        if (events_.size() < 48) events_.push_back(s);
    }
    std::vector<Sound> take() {
        std::vector<Sound> out;
        out.swap(events_);
        return out;
    }

private:
    std::vector<Sound> events_;
};

}  // namespace raster
