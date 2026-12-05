#pragma once
// Vec2.h - a small 2D float vector used for positions, velocities and directions.

#include <cmath>

namespace raster {

constexpr float kPi = 3.14159265358979323846f;

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    constexpr Vec2() = default;
    constexpr Vec2(float px, float py) : x(px), y(py) {}

    constexpr Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    constexpr Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    constexpr Vec2 operator*(float s) const { return {x * s, y * s}; }
    Vec2& operator+=(const Vec2& o) { x += o.x; y += o.y; return *this; }
    Vec2& operator-=(const Vec2& o) { x -= o.x; y -= o.y; return *this; }
};

inline float dot(const Vec2& a, const Vec2& b) { return a.x * b.x + a.y * b.y; }
inline float lengthSquared(const Vec2& v) { return dot(v, v); }
inline float length(const Vec2& v) { return std::sqrt(lengthSquared(v)); }
inline float distance(const Vec2& a, const Vec2& b) { return length(b - a); }

// Unit vector in the direction of v. A zero vector returns `fallback`.
inline Vec2 normalized(const Vec2& v, const Vec2& fallback = {0.0f, 1.0f}) {
    const float len = length(v);
    return len > 1e-6f ? v * (1.0f / len) : fallback;
}

inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline Vec2 lerp(const Vec2& a, const Vec2& b, float t) { return a + (b - a) * t; }

inline float radToDeg(float r) { return r * 180.0f / kPi; }
inline float degToRad(float d) { return d * kPi / 180.0f; }

// Angle of a direction vector in degrees, measured counter-clockwise from +X.
inline float angleDegrees(const Vec2& v) { return radToDeg(std::atan2(v.y, v.x)); }
inline Vec2 fromAngleDegrees(float deg) { return {std::cos(degToRad(deg)), std::sin(degToRad(deg))}; }

}  // namespace raster
