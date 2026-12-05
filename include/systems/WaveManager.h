#pragma once
// WaveManager.h - wave table, formation layout, timed spawning and dive orders.

#include <random>
#include <vector>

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
};

class WaveManager {
public:
    static int totalWaves();
    static const WaveSpec& specFor(int wave);  // wave is 1-based

    // Builds the spawn queue for a wave.
    void start(int wave);
    // Spawns queued enemies on a timer and periodically orders dives.
    void update(float dt, std::vector<Enemy>& enemies, const Vec2& playerPosition,
                const Vec2& corePosition, std::mt19937& rng);

    int wave() const { return wave_; }
    const WaveSpec& spec() const { return specFor(wave_); }
    bool isFinalWave() const { return wave_ >= totalWaves(); }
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

    std::vector<Spawn> queue_;
    size_t next_ = 0;
    int wave_ = 1;
    int nextId_ = 1;
    float spawnTimer_ = 0.0f;
    float diveTimer_ = 0.0f;
};

}  // namespace raster
