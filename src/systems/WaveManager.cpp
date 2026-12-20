#include "systems/WaveManager.h"

#include <algorithm>

#include "core/Config.h"

namespace raster {

namespace {

// name              scout striker tank diver boss  speed  fire  dive  group
constexpr WaveSpec kWaves[] = {
    {"FIRST CONTACT",    12,   0,    0,   0,   false, 1.00f, 3.6f, 4.0f, 1},
    {"CROSSFIRE",        12,   8,    0,   0,   false, 1.08f, 3.3f, 3.4f, 2},
    {"IRON WALL",        12,   8,    4,   0,   false, 1.14f, 3.0f, 3.0f, 2},
    {"FREEFALL",         12,  10,    4,   8,   false, 1.22f, 2.8f, 2.5f, 3},
    {"THE SWARM",        14,  12,    6,  12,   false, 1.32f, 2.6f, 2.1f, 3},
    {"OVERMIND",          8,   0,    0,   0,   true,  1.25f, 2.6f, 3.0f, 2, 1.5f},
};

constexpr WaveSpec kBossRush[] = {
    {"OVERMIND MK I",     4,   0,    0,   0,   true,  1.00f, 3.0f, 3.6f, 1, 0.7f},
    {"OVERMIND MK II",    6,   0,    0,   4,   true,  1.12f, 2.8f, 3.2f, 2, 1.3f},
    {"OVERMIND MK III",   8,   4,    0,   4,   true,  1.25f, 2.5f, 2.8f, 2, 2.2f},
    {"OVERMIND OMEGA",    8,   6,    0,   6,   true,  1.40f, 2.2f, 2.4f, 3, 3.4f},
};

constexpr int kMaxPerRow = 12;

}  // namespace

int WaveManager::totalWaves() {
    return config::kRegularWaves + (config::kBossWaveEnabled ? 1 : 0);
}

const WaveSpec& WaveManager::specFor(int wave) {
    return kWaves[std::clamp(wave, 1, totalWaves()) - 1];
}

const char* modeName(GameMode mode) {
    switch (mode) {
        case GameMode::Campaign: return "CAMPAIGN";
        case GameMode::Endless: return "ENDLESS";
        case GameMode::BossRush: return "BOSS RUSH";
        case GameMode::Hardcore: return "HARDCORE";
    }
    return "?";
}

int WaveManager::waveCount(GameMode mode) {
    if (mode == GameMode::Endless) return 0;
    if (mode == GameMode::BossRush) return static_cast<int>(sizeof(kBossRush) / sizeof(kBossRush[0]));
    return totalWaves();
}

WaveSpec WaveManager::specFor(GameMode mode, int wave) {
    wave = std::max(wave, 1);
    if (mode == GameMode::BossRush) return kBossRush[std::min(wave, waveCount(mode)) - 1];
    if (mode == GameMode::Endless) {
        // The table repeats; every lap adds enemies, health and speed.
        WaveSpec s = specFor((wave - 1) % totalWaves() + 1);
        const int lap = (wave - 1) / totalWaves();
        const float k = static_cast<float>(lap);
        if (lap > 0) {
            s.scouts = std::min(s.scouts + 3 * lap, s.boss ? 12 : 24);
            if (!s.boss) {
                s.strikers = std::min(s.strikers + 2 * lap, 12);
                s.tanks = std::min(s.tanks + 2 * lap, 12);
                s.divers = std::min(s.divers + 2 * lap, 12);
            }
        }
        s.healthMultiplier *= 1.0f + 0.6f * k;
        s.speedMultiplier = std::min(s.speedMultiplier + 0.15f * k, 2.0f);
        s.fireInterval = std::max(s.fireInterval - 0.3f * k, 1.3f);
        s.diveInterval = std::max(s.diveInterval - 0.3f * k, 1.2f);
        s.diveGroup = std::min(s.diveGroup + lap, 6);
        return s;
    }
    WaveSpec s = specFor(wave);
    if (mode == GameMode::Hardcore) {
        s.speedMultiplier *= 1.2f;
        s.fireInterval *= 0.8f;
        s.diveInterval *= 0.8f;
    }
    return s;
}

void WaveManager::start(int wave) {
    wave_ = std::max(wave, 1);
    if (waveCount(mode_) > 0) wave_ = std::min(wave_, waveCount(mode_));
    spec_ = specFor(mode_, wave_);
    const WaveSpec& spec = spec_;
    queue_.clear();
    next_ = 0;
    spawnTimer_ = 0.6f;
    diveTimer_ = spec.diveInterval + 1.5f;

    float rowY = config::kFormationTop;
    if (spec.boss) {
        queue_.push_back({EnemyType::Boss, {config::kWorldWidth * 0.5f, config::kBossY}});
        rowY = config::kBossY - 125.0f;  // escorts fly below the boss
    }

    // Formation: one block of rows per class, tanks on top, scouts at the front.
    auto addRows = [&](EnemyType type, int count) {
        while (count > 0) {
            const int inRow = std::min(count, kMaxPerRow);
            for (int i = 0; i < inRow; ++i) {
                const float offset = static_cast<float>(i) - static_cast<float>(inRow - 1) * 0.5f;
                queue_.push_back({type, {config::kWorldWidth * 0.5f +
                                             offset * config::kFormationSpacingX, rowY}});
            }
            rowY -= config::kFormationSpacingY;
            count -= inRow;
        }
    };
    addRows(EnemyType::Tank, spec.tanks);
    addRows(EnemyType::Striker, spec.strikers);
    addRows(EnemyType::Diver, spec.divers);
    addRows(EnemyType::Scout, spec.scouts);
}

void WaveManager::update(float dt, std::vector<Enemy>& enemies, const Vec2& playerPosition,
                         const Vec2& corePosition, std::mt19937& rng) {
    // Timer-driven spawning, alternating between the left and right edges.
    if (next_ < queue_.size()) {
        spawnTimer_ -= dt;
        while (spawnTimer_ <= 0.0f && next_ < queue_.size()) {
            const Spawn& s = queue_[next_];
            std::uniform_real_distribution<float> phase(0.0f, 2.0f * kPi);
            Enemy e = makeEnemy(takeId(), s.type, s.slot, phase(rng));
            // Boss waves toughen the boss only; one-hit escorts stay one-hit.
            if (!spec_.boss || s.type == EnemyType::Boss || mode_ == GameMode::Endless) {
                e.health = e.maxHealth = e.maxHealth * spec_.healthMultiplier;
            }
            const Vec2 start = s.type == EnemyType::Boss
                                   ? Vec2{config::kWorldWidth * 0.5f, config::kWorldHeight + 120.0f}
                                   : Vec2{next_ % 2 == 0 ? -40.0f : config::kWorldWidth + 40.0f,
                                          600.0f};
            beginEntry(e, start);
            if (s.type == EnemyType::Boss) {  // straight, slow arrival from above
                e.entryPath = {start, {start.x, 690.0f}, {s.slot.x, 640.0f}, s.slot};
            }
            enemies.push_back(e);
            ++next_;
            spawnTimer_ += config::kSpawnInterval;
        }
        return;  // no dives until the formation has arrived
    }

    diveTimer_ -= dt;
    if (diveTimer_ <= 0.0f) {
        orderDives(enemies, playerPosition, corePosition, rng);
        diveTimer_ = spec().diveInterval;
    }
}

void WaveManager::orderDives(std::vector<Enemy>& enemies, const Vec2& playerPosition,
                             const Vec2& corePosition, std::mt19937& rng) {
    std::vector<size_t> ready;
    std::vector<size_t> tanks;
    for (size_t i = 0; i < enemies.size(); ++i) {
        const Enemy& e = enemies[i];
        if (!e.alive || e.state != EnemyState::Formation) continue;
        if (e.type == EnemyType::Scout || e.type == EnemyType::Diver) ready.push_back(i);
        if (e.type == EnemyType::Tank) tanks.push_back(i);
    }
    // Tanks advance rarely - or whenever nothing faster is left, so waves always end.
    if (!tanks.empty() && (ready.empty() || rng() % 4 == 0)) ready.push_back(tanks[rng() % tanks.size()]);
    if (ready.empty()) return;

    std::shuffle(ready.begin(), ready.end(), rng);
    const size_t count = std::min(ready.size(), static_cast<size_t>(spec().diveGroup));
    for (size_t i = 0; i < count; ++i) {
        Enemy& e = enemies[ready[i]];
        beginDive(e, e.type == EnemyType::Scout ? playerPosition : corePosition);
    }
}

bool WaveManager::cleared(const std::vector<Enemy>& enemies) const {
    return remaining(enemies) == 0;
}

int WaveManager::remaining(const std::vector<Enemy>& enemies) const {
    const auto living = std::count_if(enemies.begin(), enemies.end(),
                                      [](const Enemy& e) { return e.alive; });
    return pendingSpawns() + static_cast<int>(living);
}

}  // namespace raster
