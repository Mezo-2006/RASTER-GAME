#pragma once
// ParticleSystem.h - short-lived visual effects. Simulation only; drawing is in
// EffectsRenderer.

#include <random>
#include <string>
#include <vector>

#include "math/Color.h"
#include "math/Vec2.h"

namespace raster {

struct Particle {
    Vec2 position;
    Vec2 velocity;
    Color color;
    float life = 0.0f;
    float maxLife = 1.0f;
    float size = 3.0f;
    bool streak = false;  // drawn as a motion line instead of a dot
};

struct Shockwave {
    Vec2 center;
    Color color;
    float radius = 0.0f;
    float maxRadius = 60.0f;
    float life = 0.0f;
    float maxLife = 0.4f;
};

struct Popup {  // floating text such as "+300"
    Vec2 position;
    Color color;
    std::string text;
    float life = 0.0f;
    float maxLife = 0.9f;
    float height = 12.0f;
};

class ParticleSystem {
public:
    static constexpr size_t kMaxParticles = 2500;

    void burst(const Vec2& at, const Color& color, int count, float speed, float life = 0.6f);
    void trail(const Vec2& at, const Vec2& velocity, const Color& color, float size, float life);
    void shockwave(const Vec2& at, const Color& color, float maxRadius, float life = 0.4f);
    void popup(const Vec2& at, const std::string& text, const Color& color, float height = 12.0f);
    void update(float dt);
    void clear();

    const std::vector<Particle>& particles() const { return particles_; }
    const std::vector<Shockwave>& shockwaves() const { return shockwaves_; }
    const std::vector<Popup>& popups() const { return popups_; }

private:
    float random(float lo, float hi);

    std::vector<Particle> particles_;
    std::vector<Shockwave> shockwaves_;
    std::vector<Popup> popups_;
    std::mt19937 rng_{2024};
};

}  // namespace raster
