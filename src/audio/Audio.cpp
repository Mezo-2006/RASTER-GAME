// Audio.cpp - procedural sound engine. Every effect and every music loop is synthesised
// here in plain C++ (no audio files). Output goes through winmm waveOut, which ships
// with Windows. Layout of this file:
//   1. small DSP toolkit        2. sound effects        3. music step sequencer
//   4. mixer thread + public API
// The render functions (renderSfx / renderMusic) do not touch the device, so tests can
// include this file and render offline.

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmsystem.h>

#include "audio/Audio.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <thread>
#include <vector>

namespace raster {
namespace audio {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 2.0 * kPi;
constexpr int kRate = 44100;
constexpr int kSoundCount = static_cast<int>(Sound::Count);
constexpr int kMusicCount = 5;  // None, Menu, Battle, Boss, Bonus
constexpr int kMaxVariants = 3;
constexpr int kVoices = 24;
constexpr int kBuffers = 4;
constexpr int kBlockFrames = 512;  // 4 x 512 frames is about 46 ms of latency
constexpr int kFadeFrames = kRate / 2;  // music cross-fade, 0.5 s
constexpr float kMusicGain = 0.30f;

using Mono = std::vector<float>;

// ---------------------------------------------------------------------------------
// 1. DSP toolkit
// ---------------------------------------------------------------------------------

// Tiny xorshift noise source; deterministic so renders are repeatable.
struct Rng {
    std::uint32_t s;
    explicit Rng(std::uint32_t seed) : s(seed ? seed : 1u) {}
    std::uint32_t next() {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }
    double white() { return static_cast<double>(next() >> 8) / 8388608.0 - 1.0; }    // -1..1
    double uniform() { return static_cast<double>(next() >> 8) / 16777216.0; }       // 0..1
};

// PolyBLEP correction: removes most aliasing from saw and square oscillators.
double blep(double t, double dt) {
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0;
    }
    if (t > 1.0 - dt) {
        t = (t - 1.0) / dt;
        return t * t + t + t + 1.0;
    }
    return 0.0;
}

enum class Wave { Sine, Tri, Square, Saw, Noise };

double oscillator(Wave w, double p, double dt) {
    switch (w) {
        case Wave::Saw: return 2.0 * p - 1.0 - blep(p, dt);
        case Wave::Square: {
            double v = p < 0.5 ? 1.0 : -1.0;
            v += blep(p, dt);
            v -= blep(std::fmod(p + 0.5, 1.0), dt);
            return v;
        }
        case Wave::Tri: return 4.0 * std::fabs(p - 0.5) - 1.0;
        default: return std::sin(kTwoPi * p);
    }
}

inline double lerp(double a, double b, double t) { return a + (b - a) * t; }
inline double semis(double s) { return std::pow(2.0, s / 12.0); }
inline double midiFreq(double m) { return 440.0 * semis(m - 69.0); }
inline double onePole(double fc) {
    return 1.0 - std::exp(-kTwoPi * std::min(fc, 18000.0) / kRate);
}

// ---------------------------------------------------------------------------------
// 2. Sound effects
// ---------------------------------------------------------------------------------

// One synthesised tone or noise burst, added into a buffer. Built with chained setters.
struct Tone {
    double t0, dur, f0, f1, amp;
    Wave wave;
    double atk = 0.003, decay = 2.0;     // attack (s), decay exponent of (1-u)^decay
    double vibHz = 0.0, vib = 0.0;       // vibrato rate and depth (fraction of pitch)
    double fmRatio = 0.0, fmIdx = 0.0;   // sine FM
    double lp0 = 0.0, lp1 = 0.0;         // low-pass cutoff sweep (0 = off)
    double hpf = 0.0;                    // high-pass cutoff
    Tone(double t0_, double dur_, double f0_, double f1_, double amp_, Wave w)
        : t0(t0_), dur(dur_), f0(f0_), f1(f1_ > 0.0 ? f1_ : f0_), amp(amp_), wave(w) {}
    Tone& env(double a, double d) { atk = a; decay = d; return *this; }
    Tone& vibrato(double hz, double depth) { vibHz = hz; vib = depth; return *this; }
    Tone& fm(double ratio, double idx) { fmRatio = ratio; fmIdx = idx; return *this; }
    Tone& lp(double a, double b = 0.0) { lp0 = a; lp1 = b > 0.0 ? b : a; return *this; }
    Tone& hp(double f) { hpf = f; return *this; }
};

void renderTone(Mono& b, const Tone& t, Rng& rng) {
    const long s0 = std::lround(t.t0 * kRate);
    const long n = std::lround(t.dur * kRate);
    const long size = static_cast<long>(b.size());
    const double atkN = std::max(1.0, t.atk * kRate);
    double ph = 0.0, pm = 0.0, lpY = 0.0, hpY = 0.0;
    const double hpA = t.hpf > 0.0 ? onePole(t.hpf) : 0.0;
    for (long i = 0; i < n; ++i) {
        const long idx = s0 + i;
        if (idx < 0 || idx >= size) continue;
        const double u = static_cast<double>(i) / static_cast<double>(n);
        double f = t.f0 * std::pow(t.f1 / t.f0, u);
        if (t.vib != 0.0) f *= 1.0 + t.vib * std::sin(kTwoPi * t.vibHz * static_cast<double>(i) / kRate);
        const double dt = f / kRate;
        ph += dt;
        ph -= std::floor(ph);
        const double e = std::min(1.0, static_cast<double>(i) / atkN) * std::pow(1.0 - u, t.decay);
        double x;
        if (t.wave == Wave::Noise) {
            x = rng.white();
        } else if (t.wave == Wave::Sine && t.fmIdx > 0.0) {
            pm += dt * t.fmRatio;
            pm -= std::floor(pm);
            x = std::sin(kTwoPi * ph + t.fmIdx * std::pow(1.0 - u, t.decay) * std::sin(kTwoPi * pm));
        } else {
            x = oscillator(t.wave, ph, dt);
        }
        x *= e * t.amp;
        if (t.lp0 > 0.0) {
            const double fc = t.lp0 * std::pow(t.lp1 / t.lp0, u);
            lpY += onePole(fc) * (x - lpY);
            x = lpY;
        }
        if (hpA > 0.0) {
            hpY += hpA * (x - hpY);
            x -= hpY;
        }
        b[static_cast<std::size_t>(idx)] += static_cast<float>(x);
    }
}

// Comic chicken voice: a buzzy source pushed through two moving "vowel" resonators,
// with a fast pitch wobble. style 0 = squawk, 1 = double cluck, 2 = long rattly bawk.
void renderSquawk(Mono& b, double t0, double dur, double base, int style, double amp,
                  double formScale, Rng& rng) {
    const long s0 = std::lround(t0 * kRate);
    const long n = std::lround(dur * kRate);
    const long size = static_cast<long>(b.size());
    double ph = 0.0, low1 = 0.0, band1 = 0.0, low2 = 0.0, band2 = 0.0;
    for (long i = 0; i < n; ++i) {
        const long idx = s0 + i;
        if (idx < 0 || idx >= size) continue;
        const double u = static_cast<double>(i) / static_cast<double>(n);
        const double t = static_cast<double>(i) / kRate;
        double pitch, gate = 1.0;
        if (style == 0) {
            pitch = base * (0.85 + 0.5 * std::sin(kPi * std::pow(u, 0.6))) * (1.0 - 0.3 * u);
            gate = std::pow(1.0 - u, 0.8);
        } else if (style == 1) {
            const double v = std::fmod(u * 2.0, 1.0);
            pitch = base * (1.35 - 0.55 * v);
            gate = v < 0.6 ? std::sin(kPi * v / 0.6) : 0.0;
        } else {
            pitch = base * (1.25 - 0.6 * u);
            gate = u < 0.7 ? 1.0 : (1.0 - u) / 0.3;
        }
        pitch *= 1.0 + (style == 2 ? 0.10 : 0.06) * std::sin(kTwoPi * (style == 2 ? 34.0 : 26.0) * t);
        const double dt = pitch / kRate;
        ph += dt;
        ph -= std::floor(ph);
        const double src = oscillator(Wave::Saw, ph, dt) + 0.12 * rng.white();
        const double f1c = lerp(750.0, 450.0, u) * formScale;
        const double f2c = lerp(1350.0, 1000.0, u) * formScale;
        const double g1 = 2.0 * std::sin(kPi * f1c / kRate);
        const double g2 = 2.0 * std::sin(kPi * f2c / kRate);
        low1 += g1 * band1;
        band1 += g1 * (src - low1 - 0.18 * band1);
        low2 += g2 * band2;
        band2 += g2 * (src - low2 - 0.18 * band2);
        const double a = std::min(1.0, t / 0.006);
        b[static_cast<std::size_t>(idx)] +=
            static_cast<float>((band1 + 0.8 * band2 + 0.1 * src) * gate * a * amp);
    }
}

// Cleans a finished effect: no DC, soft start, zero end, and a known peak level.
void finishSfx(Mono& b, double peak) {
    if (b.empty()) return;
    const double a = std::exp(-kTwoPi * 20.0 / kRate);
    double px = 0.0, py = 0.0;
    for (float& v : b) {
        const double x = v;
        py = a * (py + x - px);
        px = x;
        v = static_cast<float>(py);
    }
    const std::size_t fin = std::min<std::size_t>(22, b.size());
    for (std::size_t i = 0; i < fin; ++i) b[i] *= static_cast<float>(i) / static_cast<float>(fin);
    const std::size_t fout = std::min<std::size_t>(static_cast<std::size_t>(0.012 * kRate), b.size());
    for (std::size_t i = 0; i < fout; ++i) {
        const double g = 0.5 - 0.5 * std::cos(kPi * static_cast<double>(i) / static_cast<double>(fout));
        b[b.size() - 1 - i] *= static_cast<float>(g);
    }
    b.back() = 0.0f;
    double mx = 0.0;
    for (float v : b) mx = std::max(mx, static_cast<double>(std::fabs(v)));
    if (mx < 1e-9) return;
    const float k = static_cast<float>(peak / mx);
    for (float& v : b) v *= k;
}

int variantCount(Sound s) {
    switch (s) {
        case Sound::Shoot:
        case Sound::EnemyHit: return 2;
        case Sound::EnemyDown: return 3;
        default: return 1;
    }
}

// Brass-like fanfare note (two saws and a square an octave lower).
void brass(Mono& b, Rng& rng, double t0, double dur, double f, double amp) {
    renderTone(b, Tone(t0, dur, f, f, amp, Wave::Saw).env(0.012, 0.9).lp(f * 7.0, f * 2.5).vibrato(5.5, 0.004), rng);
    renderTone(b, Tone(t0, dur, f * 1.006, f * 1.006, amp * 0.6, Wave::Saw).env(0.012, 0.9).lp(f * 5.0, f * 2.0), rng);
    renderTone(b, Tone(t0, dur, f * 0.5, f * 0.5, amp * 0.4, Wave::Square).env(0.02, 0.9).lp(900.0), rng);
}

// Bright bell / coin ping: a sine plus an inharmonic FM partial.
void bell(Mono& b, Rng& rng, double t0, double dur, double f, double amp) {
    renderTone(b, Tone(t0, dur, f, f, amp, Wave::Sine).env(0.001, 3.0).fm(3.5, 1.2), rng);
    renderTone(b, Tone(t0, dur * 0.5, f * 2.0, f * 2.0, amp * 0.35, Wave::Sine).env(0.001, 4.0), rng);
}

void bite(Mono& b, Rng& rng, double t0) {
    renderTone(b, Tone(t0, 0.07, 1.0, 1.0, 0.9, Wave::Noise).env(0.001, 1.6).hp(500.0).lp(4500.0, 1200.0), rng);
    renderTone(b, Tone(t0, 0.06, 190.0, 90.0, 0.7, Wave::Sine).env(0.001, 2.5), rng);
    for (int k = 0; k < 6; ++k) {  // tiny crumbs
        renderTone(b, Tone(t0 + 0.01 + 0.07 * rng.uniform(), 0.008, 1.0, 1.0, 0.5, Wave::Noise).env(0.0005, 1.0).hp(1500.0), rng);
    }
}

Mono renderSfx(Sound s, int variant) {
    Rng rng(0x9E3779B9u + static_cast<std::uint32_t>(s) * 7919u + static_cast<std::uint32_t>(variant) * 104729u);
    Mono b;
    double peak = 0.7;
    auto len = [&b](double sec) { b.assign(static_cast<std::size_t>(sec * kRate), 0.0f); };
    switch (s) {
        case Sound::Shoot:
            len(0.12);
            peak = 0.38;
            if (variant == 0) {
                renderTone(b, Tone(0, 0.1, 1500, 520, 0.7, Wave::Square).env(0.001, 2.0).lp(4500), rng);
            } else {
                renderTone(b, Tone(0, 0.1, 1150, 420, 0.7, Wave::Saw).env(0.001, 2.0).lp(3500), rng);
            }
            break;
        case Sound::LaserBeam:
            len(0.55);
            peak = 0.6;
            renderTone(b, Tone(0, 0.5, 2000, 180, 0.6, Wave::Saw).env(0.002, 1.2).vibrato(42, 0.05).lp(6000, 1500), rng);
            renderTone(b, Tone(0, 0.5, 880, 700, 0.5, Wave::Sine).env(0.01, 1.0).fm(2.0, 3.0), rng);
            break;
        case Sound::ShieldUp:
            len(0.5);
            peak = 0.55;
            renderTone(b, Tone(0, 0.45, 300, 1200, 0.6, Wave::Sine).env(0.02, 1.0).vibrato(14, 0.03), rng);
            renderTone(b, Tone(0.05, 0.4, 600, 2400, 0.3, Wave::Tri).env(0.02, 1.2), rng);
            break;
        case Sound::ShieldHit:
            len(0.3);
            peak = 0.6;
            renderTone(b, Tone(0, 0.28, 700, 700, 0.7, Wave::Sine).env(0.001, 3.0).fm(1.41, 5.0), rng);
            renderTone(b, Tone(0, 0.03, 1, 1, 0.6, Wave::Noise).env(0.001, 1.0).hp(2000), rng);
            break;
        case Sound::MissileLaunch:
            len(0.8);
            peak = 0.7;
            renderTone(b, Tone(0, 0.75, 1, 1, 0.8, Wave::Noise).env(0.15, 1.0).lp(400, 3500), rng);
            renderTone(b, Tone(0, 0.75, 90, 220, 0.5, Wave::Saw).env(0.05, 1.0).lp(500), rng);
            break;
        case Sound::Explosion:
            len(1.0);
            peak = 0.95;
            renderTone(b, Tone(0, 0.95, 1, 1, 0.9, Wave::Noise).env(0.002, 2.2).lp(3500, 150), rng);
            renderTone(b, Tone(0, 0.6, 120, 35, 0.9, Wave::Sine).env(0.002, 1.5), rng);
            break;
        case Sound::EnemyHit:
            len(0.12);
            peak = 0.42;
            if (variant == 0) {
                renderTone(b, Tone(0, 0.09, 520, 290, 0.8, Wave::Sine).env(0.001, 2.0), rng);
            } else {
                renderTone(b, Tone(0, 0.09, 720, 400, 0.7, Wave::Tri).env(0.001, 2.0), rng);
            }
            renderTone(b, Tone(0, 0.015, 1, 1, 0.3, Wave::Noise).env(0.0005, 1.0).hp(1500), rng);
            break;
        case Sound::EnemyDown: {
            len(0.6);
            peak = 0.8;
            // The pop: a quick falling blip plus a click.
            renderTone(b, Tone(0, 0.09, 520, 60, 0.8, Wave::Sine).env(0.001, 2.0), rng);
            renderTone(b, Tone(0, 0.015, 1, 1, 0.4, Wave::Noise).env(0.0005, 1.0).hp(1000), rng);
            if (variant == 0) renderSquawk(b, 0.02, 0.32, 620.0, 0, 0.9, 1.0, rng);
            else if (variant == 1) renderSquawk(b, 0.02, 0.36, 700.0, 1, 0.9, 1.0, rng);
            else renderSquawk(b, 0.02, 0.4, 520.0, 2, 0.9, 1.0, rng);
            break;
        }
        case Sound::EnemyShoot:
            len(0.2);
            peak = 0.4;
            renderTone(b, Tone(0, 0.15, 300, 130, 0.8, Wave::Sine).env(0.004, 3.0), rng);
            renderTone(b, Tone(0, 0.06, 420, 600, 0.4, Wave::Sine).env(0.004, 2.0), rng);  // blup
            break;
        case Sound::BossDown: {
            len(3.6);
            peak = 1.0;
            renderTone(b, Tone(0, 3.4, 1, 1, 0.7, Wave::Noise).env(0.01, 1.2).lp(500, 60), rng);
            renderTone(b, Tone(0, 3.0, 70, 26, 0.8, Wave::Sine).env(0.01, 1.0), rng);
            const double blasts[] = {0.0, 0.25, 0.55, 0.9, 1.3};
            for (double t : blasts) {
                renderTone(b, Tone(t, 0.7, 1, 1, 0.8, Wave::Noise).env(0.002, 2.0).lp(4000, 200), rng);
                renderTone(b, Tone(t, 0.4, 110, 40, 0.6, Wave::Sine).env(0.002, 1.5), rng);
            }
            renderSquawk(b, 0.4, 1.9, 150.0, 2, 1.0, 0.55, rng);  // giant slowed squawk
            break;
        }
        case Sound::PlayerHit:
            len(0.35);
            peak = 0.8;
            renderTone(b, Tone(0, 0.3, 320, 80, 0.7, Wave::Saw).env(0.001, 1.5).lp(2500, 400), rng);
            renderTone(b, Tone(0, 0.25, 1, 1, 0.7, Wave::Noise).env(0.001, 2.0).lp(3000, 500), rng);
            break;
        case Sound::ShipLost: {
            len(1.4);
            peak = 0.8;
            renderTone(b, Tone(0, 0.9, 1, 1, 0.8, Wave::Noise).env(0.002, 2.0).lp(3000, 200), rng);
            const double notes[] = {392.0, 370.0, 349.0, 311.0};
            for (int i = 0; i < 4; ++i) {
                renderTone(b, Tone(0.15 + 0.2 * i, 0.19, notes[i], notes[i] * 0.95, 0.5, Wave::Saw).env(0.01, 0.7).lp(1400, 800), rng);
            }
            break;
        }
        case Sound::CoreHit:
            len(0.6);
            peak = 0.85;
            renderTone(b, Tone(0, 0.5, 110, 50, 0.9, Wave::Sine).env(0.002, 1.5), rng);
            renderTone(b, Tone(0, 0.14, 220, 220, 0.5, Wave::Square).env(0.002, 1.0).lp(1200), rng);
            renderTone(b, Tone(0.18, 0.14, 220, 220, 0.5, Wave::Square).env(0.002, 1.0).lp(1200), rng);
            renderTone(b, Tone(0, 0.2, 1, 1, 0.5, Wave::Noise).env(0.001, 2.0).lp(1500, 300), rng);
            break;
        case Sound::Pickup: {
            len(0.45);
            peak = 0.6;
            const double notes[] = {1046.5, 1318.5, 1568.0};
            for (int i = 0; i < 3; ++i) bell(b, rng, 0.07 * i, 0.3, notes[i], 0.7);
            break;
        }
        case Sound::Munch:
            len(0.5);
            peak = 0.65;
            bite(b, rng, 0.0);
            bite(b, rng, 0.13);
            bite(b, rng, 0.27);
            break;
        case Sound::Denied:
            len(0.3);
            peak = 0.5;
            renderTone(b, Tone(0, 0.11, 220, 215, 0.7, Wave::Square).env(0.002, 0.5).lp(1500), rng);
            renderTone(b, Tone(0.13, 0.15, 165, 160, 0.7, Wave::Square).env(0.002, 0.8).lp(1500), rng);
            break;
        case Sound::MenuMove:
            len(0.08);
            peak = 0.35;
            renderTone(b, Tone(0, 0.06, 880, 900, 0.8, Wave::Tri).env(0.001, 2.0), rng);
            break;
        case Sound::MenuSelect:
            len(0.22);
            peak = 0.5;
            renderTone(b, Tone(0, 0.07, 660, 660, 0.7, Wave::Square).env(0.001, 1.0).lp(3500), rng);
            renderTone(b, Tone(0.07, 0.13, 990, 990, 0.7, Wave::Square).env(0.001, 1.5).lp(3500), rng);
            break;
        case Sound::WaveStart: {
            len(1.1);
            peak = 0.7;
            brass(b, rng, 0.00, 0.12, 523.3, 0.7);
            brass(b, rng, 0.14, 0.12, 523.3, 0.7);
            brass(b, rng, 0.28, 0.12, 659.3, 0.7);
            brass(b, rng, 0.42, 0.6, 784.0, 0.8);
            break;
        }
        case Sound::WaveClear: {
            len(2.2);
            peak = 0.75;
            const double fq[] = {392.0, 523.3, 659.3, 784.0};
            for (int i = 0; i < 4; ++i) brass(b, rng, 0.13 * i, 0.12, fq[i], 0.6);
            brass(b, rng, 0.55, 0.25, 659.3, 0.6);
            brass(b, rng, 0.8, 0.25, 784.0, 0.6);
            brass(b, rng, 1.05, 1.0, 1046.5, 0.8);
            brass(b, rng, 1.05, 1.0, 784.0, 0.5);
            brass(b, rng, 1.05, 1.0, 659.3, 0.5);
            break;
        }
        case Sound::CoinPour:
            len(0.45);
            peak = 0.3;
            for (int i = 0; i < 12; ++i) {
                const double t = 0.3 * rng.uniform();
                const double f = 2400.0 + 2600.0 * rng.uniform();
                renderTone(b, Tone(t, 0.04, f, f, 0.4 + 0.4 * rng.uniform(), Wave::Sine).env(0.0008, 3.0).fm(2.7, 1.5), rng);
            }
            break;
        case Sound::CoinGood:
            len(0.3);
            peak = 0.45;
            bell(b, rng, 0.0, 0.26, 880.0, 0.8);
            break;
        case Sound::CoinBad:
            len(0.3);
            peak = 0.45;
            renderTone(b, Tone(0, 0.24, 330, 210, 0.7, Wave::Tri).env(0.002, 2.0), rng);
            renderTone(b, Tone(0, 0.24, 311, 198, 0.5, Wave::Tri).env(0.002, 2.0), rng);
            break;
        case Sound::CoinLand:
            len(0.14);
            peak = 0.3;
            renderTone(b, Tone(0, 0.1, 1800, 1800, 0.7, Wave::Sine).env(0.001, 4.0).fm(2.7, 1.0), rng);
            renderTone(b, Tone(0, 0.01, 1, 1, 0.3, Wave::Noise).env(0.0005, 1.0).hp(3000), rng);
            break;
        case Sound::Buy:
            len(0.8);
            peak = 0.65;
            renderTone(b, Tone(0, 0.06, 1, 1, 0.5, Wave::Noise).env(0.001, 1.5).hp(3000), rng);
            bell(b, rng, 0.07, 0.6, 1318.5, 0.8);
            bell(b, rng, 0.17, 0.6, 1760.0, 0.8);
            break;
        case Sound::BuyLegendary: {
            len(2.0);
            peak = 0.8;
            const double pent[] = {0, 2, 4, 7, 9, 12, 14, 16};
            for (int i = 0; i < 8; ++i) bell(b, rng, 0.07 * i, 0.5, 784.0 * semis(pent[i]), 0.5);
            const double chord[] = {1046.5, 1318.5, 1568.0, 2093.0};
            for (double f : chord) {
                renderTone(b, Tone(0.6, 1.3, f, f, 0.5, Wave::Sine).env(0.01, 1.5).fm(2.0, 0.8).vibrato(6, 0.004), rng);
            }
            for (int i = 0; i < 14; ++i) {  // sparkle
                const double f = 3000.0 + 3000.0 * rng.uniform();
                renderTone(b, Tone(0.4 + 1.2 * rng.uniform(), 0.08, f, f, 0.25, Wave::Sine).env(0.001, 3.0), rng);
            }
            break;
        }
        case Sound::GameOver: {
            len(3.0);
            peak = 0.75;
            const double notes[] = {392.0, 370.0, 349.0};
            for (int i = 0; i < 3; ++i) {
                renderTone(b, Tone(0.45 * i, 0.4, notes[i], notes[i] * 0.93, 0.6, Wave::Saw).env(0.02, 0.6).lp(1800, 700).vibrato(6, 0.01), rng);
            }
            renderTone(b, Tone(1.4, 1.5, 330, 150, 0.7, Wave::Saw).env(0.03, 0.5).lp(1800, 500).vibrato(5.5, 0.03), rng);
            break;
        }
        case Sound::Victory: {
            len(3.4);
            peak = 0.8;
            const double fq[] = {523.3, 523.3, 523.3, 659.3, 784.0};
            const double at[] = {0.0, 0.18, 0.36, 0.54, 0.9};
            for (int i = 0; i < 5; ++i) brass(b, rng, at[i], i == 4 ? 0.4 : 0.15, fq[i], 0.7);
            brass(b, rng, 1.4, 1.8, 1046.5, 0.8);
            brass(b, rng, 1.4, 1.8, 784.0, 0.5);
            brass(b, rng, 1.4, 1.8, 659.3, 0.5);
            const double pent[] = {0, 2, 4, 7, 9, 12, 14, 16, 19};
            for (int i = 0; i < 9; ++i) bell(b, rng, 1.4 + 0.08 * i, 0.5, 1046.5 * semis(pent[i]) * 0.5, 0.4);
            break;
        }
        default:
            len(0.05);
            break;
    }
    finishSfx(b, peak);
    return b;
}

// ---------------------------------------------------------------------------------
// 3. Music: a small step sequencer. A song is rendered once into a looping stereo
//    buffer; notes that run past the end wrap around to the start.
// ---------------------------------------------------------------------------------

struct Loop {
    std::vector<float> l, r;
};

struct Mix {
    double bpm, spb;  // beats per minute, samples per beat
    std::size_t len;
    std::vector<float> l, r;
    Mix(double bpm_, int bars)
        : bpm(bpm_), spb(60.0 * kRate / bpm_),
          len(static_cast<std::size_t>(std::llround(bars * 4 * 60.0 * kRate / bpm_))),
          l(len, 0.0f), r(len, 0.0f) {}
};

void put(Mix& m, long i, double v, double gl, double gr) {
    const std::size_t k = static_cast<std::size_t>(i) % m.len;
    m.l[k] += static_cast<float>(v * gl);
    m.r[k] += static_cast<float>(v * gr);
}

void panGains(double vel, double pan, double& gl, double& gr) {
    gl = vel * std::cos((pan + 1.0) * kPi / 4.0);
    gr = vel * std::sin((pan + 1.0) * kPi / 4.0);
}

// Melodic instrument description (see note()).
struct Inst {
    Wave wave;       // Sine means FM
    double detune;   // cents of the second oscillator (0 = single)
    double atk, rel;
    double tau;      // exponential decay time constant in seconds (0 = sustain)
    double mul0, mul1, lpT;  // low-pass cutoff as multiple of pitch, swept over lpT seconds (mul0 0 = off)
    double vib, trem, sub;   // vibrato depth, tremolo depth, sub-octave level
    double fmR, fmI;         // FM ratio and index (Sine wave only)
};

const Inst kBrass = {Wave::Saw, 7, 0.025, 0.10, 0, 2.0, 7.0, 0.12, 0.007, 0, 0.3, 0, 0};
const Inst kHorn = {Wave::Saw, 5, 0.12, 0.30, 0, 1.5, 4.5, 0.5, 0.006, 0, 0.4, 0, 0};
const Inst kBass = {Wave::Saw, 0, 0.004, 0.06, 0.45, 6.0, 2.0, 0.25, 0, 0, 0.6, 0, 0};
const Inst kSoftBass = {Wave::Tri, 0, 0.01, 0.20, 0.9, 0, 0, 0, 0, 0, 0.3, 0, 0};
const Inst kPluck = {Wave::Saw, 0, 0.003, 0.05, 0.22, 8.0, 2.0, 0.3, 0, 0, 0, 0, 0};
const Inst kBell = {Wave::Sine, 0, 0.002, 0.10, 0.55, 0, 0, 0, 0, 0, 0, 2.0, 2.2};
const Inst kPad = {Wave::Saw, 12, 0.35, 0.6, 0, 3.0, 3.0, 1.0, 0.003, 0, 0.2, 0, 0};
const Inst kStrings = {Wave::Saw, 9, 0.08, 0.15, 0, 3.5, 3.5, 1.0, 0.004, 0.25, 0.1, 0, 0};

// Plays one note at `beat` for `durB` beats.
void note(Mix& m, const Inst& in, double beat, double durB, double midi, double vel, double pan) {
    const double f = midiFreq(midi);
    const double dur = durB * 60.0 / m.bpm;
    const long s0 = std::lround(beat * m.spb);
    const long n = static_cast<long>((dur + in.rel) * kRate) + 1;
    double gl, gr;
    panGains(vel, pan, gl, gr);
    const double dt1 = f / kRate;
    const double dt2 = dt1 * std::pow(2.0, in.detune / 1200.0);
    double p1 = 0.0, p2 = 0.25, ps = 0.0, pm = 0.0;
    double lp1 = 0.0, lp2 = 0.0, a = 1.0;
    double ed = 1.0;
    const double dMul = in.tau > 0.0 ? std::exp(-1.0 / (in.tau * kRate)) : 1.0;
    for (long i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / kRate;
        double e = t < in.atk ? t / in.atk : 1.0;
        ed *= dMul;
        e *= ed;
        if (t > dur) e *= std::max(0.0, 1.0 - (t - dur) / in.rel);
        double vf = 1.0;
        if (in.vib > 0.0 && t > 0.15) vf += in.vib * std::sin(kTwoPi * 5.5 * t);
        p1 += dt1 * vf;
        p1 -= std::floor(p1);
        double x;
        if (in.wave == Wave::Sine) {
            pm += dt1 * in.fmR;
            pm -= std::floor(pm);
            x = std::sin(kTwoPi * p1 + in.fmI * ed * std::sin(kTwoPi * pm));
        } else {
            x = oscillator(in.wave, p1, dt1);
            if (in.detune > 0.0) {
                p2 += dt2 * vf;
                p2 -= std::floor(p2);
                x = 0.5 * (x + oscillator(in.wave, p2, dt2));
            }
            if (in.sub > 0.0) {
                ps += dt1 * 0.5;
                ps -= std::floor(ps);
                x += in.sub * oscillator(Wave::Square, ps, dt1 * 0.5);
            }
        }
        if (in.mul0 > 0.0) {
            if ((i & 31) == 0) {
                const double mul = lerp(in.mul0, in.mul1, std::min(1.0, t / std::max(in.lpT, 1e-3)));
                a = onePole(std::max(100.0, f * mul));
            }
            lp1 += a * (x - lp1);
            lp2 += a * (lp1 - lp2);
            x = lp2;
        }
        if (in.trem > 0.0) x *= 1.0 - in.trem * (0.5 + 0.5 * std::sin(kTwoPi * 9.0 * t));
        put(m, s0 + i, x * e * 0.35, gl, gr);
    }
}

void kick(Mix& m, double beat, double vel) {
    const long s0 = std::lround(beat * m.spb);
    double ph = 0.0;
    for (long i = 0; i < 13000; ++i) {
        const double t = static_cast<double>(i) / kRate;
        ph += (45.0 + 130.0 * std::exp(-t / 0.03)) / kRate;
        const double x = std::sin(kTwoPi * ph) * std::exp(-t / 0.11);
        put(m, s0 + i, x * 0.9 * std::min(1.0, t / 0.001), vel, vel);
    }
}

void snare(Mix& m, double beat, double vel, double pan = 0.0) {
    Rng rng(static_cast<std::uint32_t>(beat * 977.0) + 11u);
    const long s0 = std::lround(beat * m.spb);
    double gl, gr;
    panGains(vel, pan, gl, gr);
    double lpY = 0.0;
    for (long i = 0; i < 9000; ++i) {
        const double t = static_cast<double>(i) / kRate;
        const double w = rng.white();
        lpY += 0.12 * (w - lpY);
        const double x = (w - lpY) * std::exp(-t / 0.07) * 0.7 + std::sin(kTwoPi * 185.0 * t) * std::exp(-t / 0.045) * 0.5;
        put(m, s0 + i, x * 0.7 * std::min(1.0, t / 0.0008), gl, gr);
    }
}

void hat(Mix& m, double beat, double vel, bool open, double pan = 0.2) {
    Rng rng(static_cast<std::uint32_t>(beat * 1237.0) + 5u);
    const long s0 = std::lround(beat * m.spb);
    const double tau = open ? 0.08 : 0.018;
    const long n = static_cast<long>(tau * 6.0 * kRate);
    double gl, gr;
    panGains(vel, pan, gl, gr);
    double prev = 0.0;
    for (long i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / kRate;
        const double w = rng.white();
        const double x = (w - prev) * 0.5 * std::exp(-t / tau);
        prev = w;
        put(m, s0 + i, x * 0.35 * std::min(1.0, t / 0.0005), gl, gr);
    }
}

void timpani(Mix& m, double beat, double vel, double pitch) {
    const long s0 = std::lround(beat * m.spb);
    Rng rng(static_cast<std::uint32_t>(beat * 421.0) + 3u);
    double ph = 0.0;
    for (long i = 0; i < 40000; ++i) {
        const double t = static_cast<double>(i) / kRate;
        ph += (pitch + 0.6 * pitch * std::exp(-t / 0.04)) / kRate;
        double x = std::sin(kTwoPi * ph) * std::exp(-t / 0.35);
        x += 0.3 * std::sin(kTwoPi * ph * 1.5) * std::exp(-t / 0.15);
        x += 0.4 * rng.white() * std::exp(-t / 0.01);
        put(m, s0 + i, x * 0.8 * std::min(1.0, t / 0.001), vel, vel);
    }
}

// Snare roll in 16ths from `beat` for `beats` beats, getting louder.
void snareRoll(Mix& m, double beat, double beats, double v0, double v1) {
    const int steps = static_cast<int>(beats * 4.0);
    for (int i = 0; i < steps; ++i) {
        const double u = steps > 1 ? static_cast<double>(i) / (steps - 1) : 0.0;
        snare(m, beat + i * 0.25, lerp(v0, v1, u), (i & 1) ? 0.15 : -0.15);
    }
}

// Scale helpers. Degree 1 is the tonic; 8 is an octave up; negative degrees go below.
const int kMajor[7] = {0, 2, 4, 5, 7, 9, 11};
const int kHarmMinor[7] = {0, 2, 3, 5, 7, 8, 11};

double degMidi(int root, const int* sc, int d) {
    const int idx = d > 0 ? d - 1 : d;
    const int oct = idx >= 0 ? idx / 7 : -((-idx + 6) / 7);
    return root + 12 * oct + sc[idx - oct * 7];
}

// One bar of eighth notes: 0 = rest, 100 = hold previous note, else a scale degree.
void melodyBar(Mix& m, const Inst& in, int root, const int* sc, const int* row, int bar,
               double vel, double pan, double swing, double legato) {
    for (int s = 0; s < 8; ++s) {
        const int v = row[s];
        if (v == 0 || v == 100) continue;
        int e = s + 1;
        while (e < 8 && row[e] == 100) ++e;
        const double b = bar * 4.0 + s * 0.5 + ((s & 1) ? swing : 0.0);
        note(m, in, b, (e - s) * 0.5 * legato, degMidi(root, sc, v), vel, pan);
    }
}

void chordNotes(Mix& m, const Inst& in, int root, const int* sc, int chord, double beat, double dur,
                double vel, double pan) {
    for (int k = 0; k < 3; ++k) note(m, in, beat, dur, degMidi(root, sc, chord + 2 * k), vel, pan);
}

// Stereo ping-pong echo that is loop-safe (runs two passes so the tail wraps).
void echo(Mix& m, double delayBeats, double fb, double wet) {
    const std::size_t d = std::max<std::size_t>(1, static_cast<std::size_t>(delayBeats * m.spb));
    std::vector<float> dl(d, 0.0f), dr(d, 0.0f);
    const std::vector<float> dryL = m.l, dryR = m.r;
    std::size_t pos = 0;
    for (int pass = 0; pass < 2; ++pass) {
        for (std::size_t i = 0; i < m.len; ++i) {
            const float wl = dl[pos], wr = dr[pos];
            if (pass == 1) {
                m.l[i] = dryL[i] + static_cast<float>(wet) * wl;
                m.r[i] = dryR[i] + static_cast<float>(wet) * wr;
            }
            dl[pos] = dryL[i] + static_cast<float>(fb) * wr;
            dr[pos] = dryR[i] + static_cast<float>(fb) * wl;
            pos = (pos + 1) % d;
        }
    }
}

Loop finishMusic(Mix& m, double peak) {
    double ml = 0.0, mr = 0.0;
    for (std::size_t i = 0; i < m.len; ++i) {
        ml += m.l[i];
        mr += m.r[i];
    }
    ml /= static_cast<double>(m.len);
    mr /= static_cast<double>(m.len);
    double mx = 1e-9;
    for (std::size_t i = 0; i < m.len; ++i) {
        m.l[i] -= static_cast<float>(ml);
        m.r[i] -= static_cast<float>(mr);
        mx = std::max(mx, std::max(std::fabs(static_cast<double>(m.l[i])), std::fabs(static_cast<double>(m.r[i]))));
    }
    const float k = static_cast<float>(peak / mx);
    for (std::size_t i = 0; i < m.len; ++i) {
        m.l[i] *= k;
        m.r[i] *= k;
    }
    Loop out;
    out.l.swap(m.l);
    out.r.swap(m.r);
    return out;
}

// ---- Battle: bouncy march, 130 BPM, E-flat major, 16 bars -----------------------
Loop renderBattle(const std::atomic<bool>& quit) {
    static const int kProg[4][4] = {{1, 6, 4, 5}, {1, 4, 5, 1}, {6, 4, 1, 5}, {1, 4, 5, 5}};
    static const int kMel[4][4][8] = {
        {{5, 100, 5, 3, 5, 100, 8, 100}, {6, 100, 6, 5, 6, 100, 8, 100}, {4, 100, 4, 6, 8, 100, 6, 4}, {7, 100, 5, 100, 0, 0, 4, 5}},
        {{8, 100, 8, 7, 8, 100, 5, 100}, {6, 100, 6, 5, 6, 100, 4, 100}, {5, 6, 7, 9, 7, 6, 5, 0}, {8, 100, 100, 100, 0, 0, 0, 0}},
        {{6, 7, 8, 100, 9, 8, 7, 6}, {8, 100, 6, 4, 6, 100, 8, 100}, {10, 100, 8, 5, 3, 5, 8, 100}, {7, 100, 5, 100, 2, 4, 5, 7}},
        {{8, 100, 8, 10, 12, 100, 10, 8}, {11, 100, 9, 8, 6, 8, 9, 11}, {12, 100, 11, 9, 7, 9, 11, 12}, {9, 100, 100, 100, 7, 100, 5, 100}}};
    static const int kArp[8] = {0, 2, 4, 7, 4, 2, 4, 2};
    Mix m(130.0, 16);
    const int root = 63;
    for (int bar = 0; bar < 16 && !quit.load(); ++bar) {
        const int p = bar / 4, bb = bar % 4, c = kProg[p][bb];
        const double b0 = bar * 4.0;
        const double bassRoot = degMidi(root - 24, kMajor, c);
        for (int q = 0; q < 4; ++q) note(m, kBass, b0 + q, 0.45, bassRoot + ((q & 1) ? 7 : 0), 0.9, -0.1);
        kick(m, b0, 0.9);
        kick(m, b0 + 2.0, 0.85);
        if (p == 1 || p == 3) kick(m, b0 + 2.5, 0.6);
        const bool fill = bb == 3;
        const bool fullRoll = fill && p == 3;
        if (fullRoll) {
            snareRoll(m, b0, 4.0, 0.3, 1.0);
        } else {
            snare(m, b0 + 1.0, 0.8);
            if (fill) snareRoll(m, b0 + 3.0, 1.0, 0.4, 0.9);
            else snare(m, b0 + 3.0, 0.8);
        }
        for (int h = 0; h < 8; ++h) hat(m, b0 + h * 0.5, (h & 1) ? 0.35 : 0.55, false);
        if (p < 2) {
            for (int s = 1; s < 8; s += 2) chordNotes(m, kPluck, root - 12, kMajor, c, b0 + s * 0.5, 0.3, 0.45, 0.3);
        } else {
            chordNotes(m, kStrings, root - 12, kMajor, c, b0, 3.9, 0.35, 0.0);
            for (int s = 0; s < 8; ++s) note(m, kPluck, b0 + s * 0.5, 0.4, degMidi(root - 12, kMajor, c + kArp[s]), 0.45, -0.4);
        }
        melodyBar(m, kBrass, root, kMajor, kMel[p][bb], bar, 0.9, 0.1, 0.0, 0.92);
    }
    echo(m, 0.75, 0.3, 0.12);
    return finishMusic(m, 0.9);
}

// ---- Boss: tense minor, 152 BPM, A harmonic minor, 16 bars ----------------------
Loop renderBoss(const std::atomic<bool>& quit) {
    static const int kProg[4][4] = {{1, 6, 4, 5}, {1, 1, 6, 5}, {1, 4, 7, 5}, {6, 4, 5, 5}};
    static const int kMel[4][4][8] = {
        {{1, 0, 1, 3, 2, 1, -1, 0}, {6, 0, 6, 5, 6, 8, 5, 0}, {4, 0, 4, 6, 5, 4, 3, 0}, {5, 0, 7, 0, 9, 100, 8, 7}},
        {{1, 3, 5, 3, 1, 3, 5, 8}, {1, 3, 5, 3, 1, 3, 5, 8}, {6, 8, 10, 8, 6, 8, 10, 11}, {7, 8, 9, 8, 7, 100, 5, 7}},
        {{8, 100, 7, 6, 5, 3, 2, 1}, {4, 6, 8, 6, 4, 6, 8, 10}, {7, 0, 9, 0, 11, 0, 9, 7}, {5, 7, 9, 7, 5, 7, 9, 12}},
        {{10, 100, 10, 8, 6, 100, 8, 100}, {11, 100, 11, 10, 8, 100, 6, 100}, {9, 7, 9, 12, 9, 7, 5, 7}, {9, 100, 7, 100, 5, 100, 7, 100}}};
    static const int kOst[8] = {0, 0, 12, 0, 0, 0, 7, 12};
    Mix m(152.0, 16);
    const int root = 69;  // lead octave; bass and strings sit lower
    for (int bar = 0; bar < 16 && !quit.load(); ++bar) {
        const int p = bar / 4, bb = bar % 4, c = kProg[p][bb];
        const double b0 = bar * 4.0;
        const double bassRoot = degMidi(root - 36, kHarmMinor, c);
        for (int s = 0; s < 8; ++s) note(m, kBass, b0 + s * 0.5, 0.4, bassRoot + kOst[s], 0.85, -0.1);
        for (int q = 0; q < 4; ++q) kick(m, b0 + q, q == 0 ? 0.95 : 0.8);
        if (bb == 3 && (p == 1 || p == 3)) {
            snare(m, b0 + 1.0, 0.8);
            snareRoll(m, b0 + 2.0, 2.0, 0.35, 1.0);
        } else {
            snare(m, b0 + 1.0, 0.8);
            snare(m, b0 + 3.0, 0.8);
        }
        for (int h = 0; h < 16; ++h) hat(m, b0 + h * 0.25, (h & 3) == 2 ? 0.45 : 0.25, false);
        chordNotes(m, kStrings, root - 24, kHarmMinor, c, b0, 3.95, 0.45, 0.0);
        if (bb == 3) timpani(m, b0 + 3.5, 0.6, 70.0);
        melodyBar(m, kBrass, root, kHarmMinor, kMel[p][bb], bar, 0.85, 0.1, 0.0, 0.85);
        if (p >= 2) {  // a low brass echo of the melody for weight
            melodyBar(m, kHorn, root - 12, kHarmMinor, kMel[p][bb], bar, 0.4, -0.2, 0.0, 0.8);
        }
    }
    echo(m, 0.75, 0.3, 0.18);
    return finishMusic(m, 0.9);
}

// ---- Menu: slow, heroic and spacey, 72 BPM, C major, 16 bars --------------------
Loop renderMenu(const std::atomic<bool>& quit) {
    static const int kProg[4][4] = {{1, 5, 6, 3}, {4, 1, 2, 5}, {1, 5, 6, 4}, {4, 5, 6, 5}};
    static const int kMel[4][4][8] = {
        {{5, 100, 100, 100, 8, 100, 100, 100}, {7, 100, 100, 100, 5, 100, 100, 100}, {6, 100, 100, 100, 8, 100, 9, 100}, {10, 100, 100, 100, 7, 100, 100, 100}},
        {{8, 100, 100, 100, 6, 100, 4, 100}, {5, 100, 100, 100, 3, 100, 5, 100}, {9, 100, 100, 100, 6, 100, 4, 100}, {5, 100, 7, 100, 9, 100, 100, 100}},
        {{8, 100, 100, 100, 10, 100, 12, 100}, {12, 100, 100, 100, 9, 100, 7, 100}, {13, 100, 100, 100, 10, 100, 8, 100}, {11, 100, 100, 100, 13, 100, 12, 100}},
        {{13, 100, 100, 100, 11, 100, 8, 100}, {12, 100, 100, 100, 9, 100, 7, 100}, {10, 100, 100, 100, 8, 100, 6, 100}, {7, 100, 100, 100, 5, 100, 100, 100}}};
    static const int kArp[8] = {0, 2, 4, 7, 9, 7, 4, 2};
    Mix m(72.0, 16);
    const int root = 60;
    for (int bar = 0; bar < 16 && !quit.load(); ++bar) {
        const int p = bar / 4, bb = bar % 4, c = kProg[p][bb];
        const double b0 = bar * 4.0;
        chordNotes(m, kPad, root, kMajor, c, b0, 3.9, 0.5, 0.0);
        const double bassRoot = degMidi(root - 24, kMajor, c);
        note(m, kSoftBass, b0, 1.9, bassRoot, 0.8, 0.0);
        note(m, kSoftBass, b0 + 2.0, 1.9, bassRoot + (p >= 2 ? 7 : 0), 0.7, 0.0);
        for (int s = 0; s < 8; ++s) {
            note(m, kBell, b0 + s * 0.5, 1.0, degMidi(root + 12, kMajor, c + kArp[s]), 0.28, (s & 1) ? 0.5 : -0.5);
        }
        if (bb == 0) timpani(m, b0, 0.55, 65.0);
        if (bb == 3) {
            timpani(m, b0 + 3.0, 0.35, 65.0);
            timpani(m, b0 + 3.5, 0.45, 65.0);
        }
        if (p >= 2) {  // gentle march builds under the second half
            snare(m, b0 + 1.0, 0.25);
            snare(m, b0 + 3.0, 0.25);
            kick(m, b0, 0.35);
        }
        melodyBar(m, kHorn, root + 12, kMajor, kMel[p][bb], bar, 0.8, 0.05, 0.0, 0.97);
    }
    echo(m, 1.5, 0.45, 0.45);
    return finishMusic(m, 0.9);
}

// ---- Bonus: jolly casino / shop tune, 118 BPM, C major, swung, 16 bars ----------
Loop renderBonus(const std::atomic<bool>& quit) {
    static const int kProg[4][4] = {{1, 6, 2, 5}, {1, 4, 2, 5}, {4, 1, 2, 5}, {1, 6, 5, 1}};
    static const int kMel[4][4][8] = {
        {{5, 6, 8, 10, 8, 6, 5, 3}, {6, 8, 10, 13, 10, 8, 6, 0}, {4, 6, 9, 6, 4, 6, 9, 6}, {5, 7, 9, 7, 5, 4, 2, 0}},
        {{8, 100, 8, 10, 12, 10, 8, 5}, {8, 6, 4, 6, 8, 100, 6, 0}, {6, 9, 13, 9, 6, 9, 11, 9}, {12, 10, 9, 7, 5, 7, 9, 0}},
        {{11, 100, 13, 11, 8, 6, 8, 11}, {12, 10, 8, 10, 12, 100, 12, 0}, {9, 11, 13, 11, 9, 6, 9, 0}, {7, 9, 11, 12, 11, 9, 7, 5}},
        {{8, 10, 12, 10, 8, 5, 8, 100}, {10, 13, 10, 8, 6, 8, 10, 100}, {9, 7, 5, 7, 9, 11, 9, 7}, {8, 100, 5, 6, 8, 100, 100, 0}}};
    Mix m(118.0, 16);
    const int root = 60;
    const double swing = 0.09;
    for (int bar = 0; bar < 16 && !quit.load(); ++bar) {
        const int p = bar / 4, bb = bar % 4, c = kProg[p][bb];
        const double b0 = bar * 4.0;
        const double r = degMidi(root - 24, kMajor, c);
        // Stride piano: bass on 1 and 3, chord on 2 and 4.
        note(m, kPluck, b0, 0.8, r, 0.8, -0.2);
        note(m, kPluck, b0 + 2.0, 0.8, r + 7, 0.7, -0.2);
        chordNotes(m, kPluck, root - 12, kMajor, c, b0 + 1.0, 0.4, 0.45, 0.2);
        chordNotes(m, kPluck, root - 12, kMajor, c, b0 + 3.0, 0.4, 0.45, 0.2);
        // Walking bass in the fourth bar of each phrase.
        if (bb == 3) note(m, kBass, b0 + 3.5 + swing, 0.4, r + 9, 0.5, -0.2);
        kick(m, b0, 0.5);
        kick(m, b0 + 2.0, 0.45);
        snare(m, b0 + 1.0, 0.3);
        snare(m, b0 + 3.0, 0.3);
        for (int h = 0; h < 8; ++h) hat(m, b0 + h * 0.5 + ((h & 1) ? swing : 0.0), (h & 1) ? 0.3 : 0.45, false);
        melodyBar(m, kBell, root + 12, kMajor, kMel[p][bb], bar, 0.8, 0.0, swing, 0.8);
        if (p >= 2) {  // sparkle: chord tones a third above on the offbeats
            note(m, kBell, b0 + 1.5 + swing, 0.5, degMidi(root + 24, kMajor, c + 2), 0.22, 0.5);
            note(m, kBell, b0 + 3.5 + swing, 0.5, degMidi(root + 24, kMajor, c + 4), 0.22, -0.5);
        }
    }
    echo(m, 0.75, 0.25, 0.1);
    return finishMusic(m, 0.9);
}

Loop renderMusic(Music which, const std::atomic<bool>& quit) {
    switch (which) {
        case Music::Menu: return renderMenu(quit);
        case Music::Battle: return renderBattle(quit);
        case Music::Boss: return renderBoss(quit);
        case Music::Bonus: return renderBonus(quit);
        default: return Loop();
    }
}

// ---------------------------------------------------------------------------------
// 4. Mixer thread and public API
// ---------------------------------------------------------------------------------

struct Cmd {
    Sound sound;
    int variant;
    double rate;
    float pan;
};

struct Voice {
    const Mono* buf = nullptr;
    double pos = 0.0, rate = 1.0;
    float gl = 1.0f, gr = 1.0f;
    Sound sound = Sound::Shoot;
    std::uint64_t order = 0;
};

int maxCopies(Sound s) {
    switch (s) {
        case Sound::Shoot:
        case Sound::EnemyHit:
        case Sound::EnemyShoot:
        case Sound::CoinBad:
        case Sound::CoinLand: return 3;
        case Sound::CoinPour: return 2;
        case Sound::CoinGood: return 4;
        default: return 6;
    }
}

// Random pitch spread (+/- fraction of the playback rate) for the frequent sounds.
double pitchJitter(Sound s) {
    switch (s) {
        case Sound::Shoot: return 0.06;
        case Sound::EnemyHit: return 0.08;
        case Sound::EnemyShoot: return 0.06;
        case Sound::CoinPour:
        case Sound::CoinBad:
        case Sound::CoinLand: return 0.05;
        default: return 0.0;
    }
}

struct State {
    std::mutex life;  // start/stop
    std::mutex cmdMu; // play() -> mixer
    std::vector<Cmd> pending;
    std::atomic<bool> running{false}, quit{false}, muted{false};
    std::atomic<int> musicReq{0};
    std::thread mixer, loader;

    HWAVEOUT dev = nullptr;
    HANDLE evt = nullptr;
    WAVEHDR hdr[kBuffers];
    std::vector<short> pcm[kBuffers];

    Mono fx[kSoundCount][kMaxVariants];
    std::atomic<bool> fxReady[kSoundCount];
    Loop loops[kMusicCount];
    std::atomic<bool> loopReady[kMusicCount];

    // Mixer-thread-only state.
    Voice voices[kVoices];
    std::uint64_t counter = 0;
    int cur = 0, prev = 0;
    std::size_t curPos = 0, prevPos = 0;
    int fade = kFadeFrames;
    float masterGain = 0.0f;

    // play()-side state (guarded by cmdMu).
    Rng rng{0xC0FFEEu};
    int ladder = 0;
    std::chrono::steady_clock::time_point lastGood{};

    State() {
        for (auto& f : fxReady) f.store(false);
        for (auto& f : loopReady) f.store(false);
        for (auto& h : hdr) h = WAVEHDR();
    }
    ~State() { shutdown(); }

    bool begin();
    void shutdown();
    void renderAll();
    void fill(int k);
};

State& state() {
    static State s;
    return s;
}

void State::renderAll() {
    // Frequent, small sounds first so the game is playable almost immediately.
    static const Sound order[] = {
        Sound::MenuMove, Sound::MenuSelect, Sound::Shoot, Sound::EnemyHit, Sound::EnemyDown, Sound::EnemyShoot,
        Sound::CoinGood, Sound::CoinBad, Sound::CoinLand, Sound::CoinPour, Sound::Denied, Sound::Buy};
    auto renderOne = [this](Sound s) {
        const int i = static_cast<int>(s);
        if (fxReady[i].load(std::memory_order_acquire)) return;
        for (int v = 0; v < variantCount(s); ++v) fx[i][v] = renderSfx(s, v);
        fxReady[i].store(true, std::memory_order_release);
    };
    for (Sound s : order) {
        if (quit.load()) return;
        renderOne(s);
    }
    for (int i = 0; i < kSoundCount; ++i) {
        if (quit.load()) return;
        renderOne(static_cast<Sound>(i));
    }
    static const Music tracks[] = {Music::Menu, Music::Battle, Music::Bonus, Music::Boss};
    for (Music t : tracks) {
        if (quit.load()) return;
        const int i = static_cast<int>(t);
        if (loopReady[i].load(std::memory_order_acquire)) continue;
        Loop l = renderMusic(t, quit);
        if (quit.load()) return;
        loops[i] = std::move(l);
        loopReady[i].store(true, std::memory_order_release);
    }
}

// Mixes one block into pcm[k]. Runs on the mixer thread only.
void State::fill(int k) {
    std::vector<Cmd> cmds;
    {
        std::lock_guard<std::mutex> g(cmdMu);
        cmds.swap(pending);
    }
    for (const Cmd& c : cmds) {
        const int si = static_cast<int>(c.sound);
        if (!fxReady[si].load(std::memory_order_acquire)) continue;
        int count = 0, freeSlot = -1;
        for (int v = 0; v < kVoices; ++v) {
            if (voices[v].buf == nullptr) {
                if (freeSlot < 0) freeSlot = v;
            } else if (voices[v].sound == c.sound) {
                ++count;
            }
        }
        if (freeSlot < 0 || count >= maxCopies(c.sound)) continue;  // too many copies: drop
        Voice& vo = voices[freeSlot];
        vo.buf = &fx[si][c.variant % variantCount(c.sound)];
        vo.pos = 0.0;
        vo.rate = c.rate;
        vo.gl = 1.0f - 0.5f * std::max(0.0f, c.pan);
        vo.gr = 1.0f - 0.5f * std::max(0.0f, -c.pan);
        vo.sound = c.sound;
        vo.order = ++counter;
    }

    // Music requests: switch only once the loop has been rendered.
    const int req = musicReq.load();
    if (req != cur && (req == 0 || loopReady[req].load(std::memory_order_acquire))) {
        prev = cur;
        prevPos = curPos;
        cur = req;
        curPos = 0;
        fade = 0;
    }
    const float target = muted.load() ? 0.0f : 1.0f;
    std::vector<short>& out = pcm[k];
    for (int i = 0; i < kBlockFrames; ++i) {
        float l = 0.0f, r = 0.0f;
        for (Voice& vo : voices) {
            if (vo.buf == nullptr) continue;
            const std::size_t ip = static_cast<std::size_t>(vo.pos);
            if (ip + 1 >= vo.buf->size()) {
                vo = Voice();
                continue;
            }
            const float fr = static_cast<float>(vo.pos - static_cast<double>(ip));
            const float s = (*vo.buf)[ip] * (1.0f - fr) + (*vo.buf)[ip + 1] * fr;
            l += s * vo.gl;
            r += s * vo.gr;
            vo.pos += vo.rate;
        }
        const float gCur = fade >= kFadeFrames ? 1.0f : static_cast<float>(fade) / static_cast<float>(kFadeFrames);
        if (cur != 0) {
            const Loop& lp = loops[cur];
            l += lp.l[curPos] * kMusicGain * gCur;
            r += lp.r[curPos] * kMusicGain * gCur;
            if (++curPos >= lp.l.size()) curPos = 0;
        }
        if (prev != 0) {
            if (fade >= kFadeFrames) {
                prev = 0;
            } else {
                const Loop& lp = loops[prev];
                l += lp.l[prevPos] * kMusicGain * (1.0f - gCur);
                r += lp.r[prevPos] * kMusicGain * (1.0f - gCur);
                if (++prevPos >= lp.l.size()) prevPos = 0;
            }
        }
        if (fade < kFadeFrames) ++fade;
        masterGain += (target - masterGain) * 0.003f;  // click-free mute
        const float ol = std::tanh(l * masterGain);    // soft limiter
        const float orr = std::tanh(r * masterGain);
        out[static_cast<std::size_t>(2 * i)] = static_cast<short>(ol * 30000.0f);
        out[static_cast<std::size_t>(2 * i + 1)] = static_cast<short>(orr * 30000.0f);
    }
}

bool State::begin() {
    if (waveOutGetNumDevs() == 0) return false;
    WAVEFORMATEX fmt = WAVEFORMATEX();
    fmt.wFormatTag = WAVE_FORMAT_PCM;
    fmt.nChannels = 2;
    fmt.nSamplesPerSec = kRate;
    fmt.wBitsPerSample = 16;
    fmt.nBlockAlign = static_cast<WORD>(fmt.nChannels * fmt.wBitsPerSample / 8);
    fmt.nAvgBytesPerSec = fmt.nSamplesPerSec * fmt.nBlockAlign;
    evt = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (evt == nullptr) return false;
    if (waveOutOpen(&dev, WAVE_MAPPER, &fmt, reinterpret_cast<DWORD_PTR>(evt), 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
        CloseHandle(evt);
        evt = nullptr;
        dev = nullptr;
        return false;
    }
    int prepared = 0;
    bool ok = true;
    for (int k = 0; k < kBuffers && ok; ++k) {
        pcm[k].assign(static_cast<std::size_t>(kBlockFrames) * 2, 0);
        hdr[k] = WAVEHDR();
        hdr[k].lpData = reinterpret_cast<LPSTR>(pcm[k].data());
        hdr[k].dwBufferLength = static_cast<DWORD>(pcm[k].size() * sizeof(short));
        ok = waveOutPrepareHeader(dev, &hdr[k], sizeof(WAVEHDR)) == MMSYSERR_NOERROR;
        if (ok) ++prepared;
    }
    quit.store(false);
    if (ok) {
        for (int k = 0; k < kBuffers; ++k) fill(k);
        for (int k = 0; k < kBuffers && ok; ++k) {
            ok = waveOutWrite(dev, &hdr[k], sizeof(WAVEHDR)) == MMSYSERR_NOERROR;
        }
    }
    if (!ok) {
        waveOutReset(dev);
        for (int k = 0; k < prepared; ++k) waveOutUnprepareHeader(dev, &hdr[k], sizeof(WAVEHDR));
        waveOutClose(dev);
        CloseHandle(evt);
        dev = nullptr;
        evt = nullptr;
        return false;
    }
    running.store(true);
    mixer = std::thread([this]() {
        while (!quit.load()) {
            WaitForSingleObject(evt, 40);  // woken by the driver when a buffer finishes
            if (quit.load()) break;
            for (int k = 0; k < kBuffers; ++k) {
                if (hdr[k].dwFlags & WHDR_DONE) {
                    fill(k);
                    waveOutWrite(dev, &hdr[k], sizeof(WAVEHDR));
                }
            }
        }
    });
    loader = std::thread([this]() { renderAll(); });
    return true;
}

void State::shutdown() {
    std::lock_guard<std::mutex> g(life);
    if (!running.load()) return;
    quit.store(true);
    if (evt != nullptr) SetEvent(evt);
    if (mixer.joinable()) mixer.join();
    if (loader.joinable()) loader.join();
    waveOutReset(dev);
    for (int k = 0; k < kBuffers; ++k) waveOutUnprepareHeader(dev, &hdr[k], sizeof(WAVEHDR));
    waveOutClose(dev);
    CloseHandle(evt);
    dev = nullptr;
    evt = nullptr;
    running.store(false);
    // Forget any in-flight voices so a later start() begins clean.
    for (Voice& v : voices) v = Voice();
    cur = prev = 0;
    musicReq.store(0);
    fade = kFadeFrames;
    masterGain = 0.0f;
    std::lock_guard<std::mutex> g2(cmdMu);
    pending.clear();
}

}  // namespace

bool start() {
    State& st = state();
    {
        std::lock_guard<std::mutex> g(st.life);
        if (st.running.load()) return true;
    }
    return st.begin();
}

void stop() { state().shutdown(); }

void play(Sound sound) {
    State& st = state();
    if (!st.running.load() || st.muted.load()) return;
    const int si = static_cast<int>(sound);
    if (si < 0 || si >= kSoundCount) return;
    std::lock_guard<std::mutex> g(st.cmdMu);
    if (st.pending.size() >= 64) return;
    Cmd c;
    c.sound = sound;
    c.variant = static_cast<int>(st.rng.next() % static_cast<std::uint32_t>(variantCount(sound)));
    const double j = pitchJitter(sound);
    c.rate = 1.0 + j * (st.rng.uniform() * 2.0 - 1.0);
    c.pan = static_cast<float>(st.rng.uniform() * 0.5 - 0.25);
    if (sound == Sound::CoinGood) {
        // Climb a pentatonic scale while coins keep coming; reset after ~0.5 s of quiet.
        static const int kPent[8] = {0, 2, 4, 7, 9, 12, 14, 16};
        const auto now = std::chrono::steady_clock::now();
        if (now - st.lastGood > std::chrono::milliseconds(500)) st.ladder = 0;
        st.lastGood = now;
        c.rate = semis(kPent[st.ladder]);
        st.ladder = std::min(st.ladder + 1, 7);
    }
    st.pending.push_back(c);
}

void setMusic(Music music) {
    State& st = state();
    if (!st.running.load()) return;
    st.musicReq.store(static_cast<int>(music));
}

void setMuted(bool muted) { state().muted.store(muted); }

}  // namespace audio
}  // namespace raster
