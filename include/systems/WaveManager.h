#pragma once
// WaveManager.h - wave table, formation layout, timed spawning and dive orders.

#include <random>
#include <vector>

#include "core/GameState.h"
#include "entities/Enemy.h"

namespace raster {

struct WaveSpec {
    const char* name;
    int scouts;
    int strikers;
    int tanks;
    int divers;
    bool boss;
    float speedMultiplier;
    float fireInterval;  // seconds between shots of one striker
    float diveInterval;  // seconds between dive orders
    int diveGroup;       // enemies sent per order
    float healthMultiplier = 1.0f;
};

const char* modeName(GameMode mode);

class WaveManager {
public:
    WaveManager() : spec_(specFor(1)) {}
    explicit WaveManager(GameMode mode) : mode_(mode), spec_(specFor(mode, 1)) {}

    static int totalWaves();
    static const WaveSpec& specFor(int wave);  // wave is 1-based

    // The wave as played in a mode, including scaling beyond the table.
    static WaveSpec specFor(GameMode mode, int wave);
    static int waveCount(GameMode mode);  // 0 = endless

    // Builds the spawn queue for a wave.
    void start(int wave);
    // Spawns queued enemies on a timer and periodically orders dives.
    void update(float dt, std::vector<Enemy>& enemies, const Vec2& playerPosition,
                const Vec2& corePosition, std::mt19937& rng);

    int wave() const { return wave_; }
    const WaveSpec& spec() const { return spec_; }
    GameMode mode() const { return mode_; }
    bool isFinalWave() const { return waveCount(mode_) > 0 && wave_ >= waveCount(mode_); }
    int pendingSpawns() const { return static_cast<int>(queue_.size() - next_); }
    bool cleared(const std::vector<Enemy>& enemies) const;
    int remaining(const std::vector<Enemy>& enemies) const;

    // New enemy ids are unique within a run (boss reinforcements use this too).
    int takeId() { return nextId_++; }

private:
    struct Spawn {
        EnemyType type;
        Vec2 slot;
    };
    void orderDives(std::vector<Enemy>& enemies, const Vec2& playerPosition,
                    const Vec2& corePosition, std::mt19937& rng);

    GameMode mode_ = GameMode::Campaign;
    WaveSpec spec_;
    std::vector<Spawn> queue_;
    size_t next_ = 0;
    int wave_ = 1;
    int nextId_ = 1;
    float spawnTimer_ = 0.0f;
    float diveTimer_ = 0.0f;
};

}  // namespace raster
