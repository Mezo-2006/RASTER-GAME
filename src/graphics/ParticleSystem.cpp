#include "graphics/ParticleSystem.h"

#include <algorithm>
#include <cmath>

namespace raster {

namespace {
// "Erase-remove": drop every expired element after the update pass.
template <typename T>
void removeExpired(std::vector<T>& items) {
    items.erase(std::remove_if(items.begin(), items.end(),
                               [](const T& item) { return item.life >= item.maxLife; }),
                items.end());
}
}  // namespace

float ParticleSystem::random(float lo, float hi) {
    return std::uniform_real_distribution<float>(lo, hi)(rng_);
}

void ParticleSystem::burst(const Vec2& at, const Color& color, int count, float speed, float life) {
    for (int i = 0; i < count && particles_.size() < kMaxParticles; ++i) {
        Particle p;
        p.position = at;
        p.velocity = fromAngleDegrees(random(0.0f, 360.0f)) * random(speed * 0.2f, speed);
        p.color = mix(color, palette::kWhite, random(0.0f, 0.35f));
        p.maxLife = random(life * 0.5f, life * 1.3f);
        p.size = random(1.8f, 4.5f);
        p.streak = i % 3 == 0;
        particles_.push_back(p);
    }
}

void ParticleSystem::trail(const Vec2& at, const Vec2& velocity, const Color& color, float size,
                           float life) {
    if (particles_.size() >= kMaxParticles) return;
    Particle p;
    p.position = at + Vec2{random(-2.0f, 2.0f), random(-2.0f, 2.0f)};
    p.velocity = velocity;
    p.color = color;
    p.size = size;
    p.maxLife = life;
    particles_.push_back(p);
}

void ParticleSystem::shockwave(const Vec2& at, const Color& color, float maxRadius, float life) {
    Shockwave s;
    s.center = at;
    s.color = color;
    s.maxRadius = maxRadius;
    s.maxLife = life;
    shockwaves_.push_back(s);
}

void ParticleSystem::popup(const Vec2& at, const std::string& text, const Color& color,
                           float height) {
    Popup p;
    p.position = at;
    p.text = text;
    p.color = color;
    p.height = height;
    popups_.push_back(p);
}

void ParticleSystem::update(float dt) {
    const float drag = std::pow(0.12f, dt);  // keeps 12 % of the speed after one second
    for (Particle& p : particles_) {
        p.life += dt;
        p.position += p.velocity * dt;
        p.velocity = p.velocity * drag;
    }
    for (Shockwave& s : shockwaves_) {
        s.life += dt;
        const float k = clampf(s.life / s.maxLife, 0.0f, 1.0f);
        s.radius = s.maxRadius * (1.0f - (1.0f - k) * (1.0f - k));  // ease out
    }
    for (Popup& p : popups_) {
        p.life += dt;
        p.position.y += 34.0f * dt;
    }
    removeExpired(particles_);
    removeExpired(shockwaves_);
    removeExpired(popups_);
}

void ParticleSystem::clear() {
    particles_.clear();
    shockwaves_.clear();
    popups_.clear();
}

}  // namespace raster
