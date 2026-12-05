#pragma once
// Color.h - RGBA colour type and the project palette.

namespace raster {

struct Color {
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;

    constexpr Color() = default;
    constexpr Color(float pr, float pg, float pb, float pa = 1.0f) : r(pr), g(pg), b(pb), a(pa) {}

    constexpr Color withAlpha(float alpha) const { return {r, g, b, alpha}; }
};

// Builds a colour from a 0xRRGGBB literal so the palette reads like the design brief.
constexpr Color hexColor(unsigned int rgb, float alpha = 1.0f) {
    return {static_cast<float>((rgb >> 16) & 0xFF) / 255.0f,
            static_cast<float>((rgb >> 8) & 0xFF) / 255.0f,
            static_cast<float>(rgb & 0xFF) / 255.0f, alpha};
}

inline Color mix(const Color& a, const Color& b, float t) {
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
            a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t};
}

namespace palette {
constexpr Color kBackground = hexColor(0x050814);
constexpr Color kLaser = hexColor(0x00F5FF);
constexpr Color kShield = hexColor(0x7B61FF);
constexpr Color kMissile = hexColor(0xFF2E88);
constexpr Color kCore = hexColor(0x00FFB2);
constexpr Color kEnemy = hexColor(0xFF405C);
constexpr Color kText = hexColor(0xE5F4FF);
// Supporting shades (no golds).
constexpr Color kTextDim = hexColor(0x7F93B5);
constexpr Color kPanel = hexColor(0x0A1230);
constexpr Color kStriker = hexColor(0xFF6A4D);
constexpr Color kTank = hexColor(0xE0245E);
constexpr Color kDiver = hexColor(0xFF6FAE);
constexpr Color kEnemyShot = hexColor(0xFF7A8C);
constexpr Color kWhite = hexColor(0xFFFFFF);
}  // namespace palette

}  // namespace raster
