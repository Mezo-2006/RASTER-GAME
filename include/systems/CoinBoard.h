#pragma once
// CoinBoard.h - the bonus round between waves. Coins earned in the wave are poured
// from a movable cup, fall through sliding gates (x2, +N, -N, HALF), bounce on pegs
// and land in multiplier bins. Simulation only; drawing is in BonusScreens.cpp.

#include <array>
#include <random>
#include <vector>

#include "audio/SoundEvents.h"
#include "math/Vec2.h"

namespace raster {

enum class GateOp { Multiply, Add, Remove, Halve };

struct Gate {
    GateOp op = GateOp::Multiply;
    int amount = 2;     // factor, or coins added / removed
    int remaining = 0;  // Add and Remove gates burn out when this reaches 0
    float flash = 0.0f;  // 1 when a coin passes, fades to 0
    bool spent() const { return (op == GateOp::Add || op == GateOp::Remove) && remaining <= 0; }
    bool good() const { return op == GateOp::Multiply || op == GateOp::Add; }
};

struct GateRow {
    float y = 0.0f;
    float phase = 0.0f;
    float speed = 1.0f;
    std::array<Gate, 3> gates{};
};

struct Coin {
    Vec2 position;
    Vec2 velocity;
    int value = 1;
    int nextRow = 0;  // each row affects a coin once, even if it bounces back up
    float age = 0.0f;
};

struct Bin {
    int halves = 2;  // multiplier in halves: 1 = x0.5, 2 = x1, 4 = x2 ...
    int coins = 0;
    float flash = 0.0f;
};

class CoinBoard {
public:
    static constexpr float kLeft = 340.0f;
    static constexpr float kRight = 940.0f;
    static constexpr float kCupY = 600.0f;
    static constexpr float kBinTop = 152.0f;
    static constexpr float kBinBottom = 88.0f;
    static constexpr float kCoinRadius = 6.0f;
    static constexpr float kPegRadius = 6.0f;
    static constexpr float kGateWidth = 136.0f;
    static constexpr int kRows = 3;
    static constexpr int kBins = 7;
    static constexpr size_t kMaxCoins = 240;  // beyond this, coins gain value instead of copies

    void start(int totalCoins, std::mt19937& rng);
    void update(float dt);
    void setPouring(bool pouring) { pouring_ = pouring; }
    void moveCup(float x);

    int startCoins() const { return startCoins_; }
    int coinsInCup() const { return cupValue_; }
    int banked() const { return bankedHalves_ / 2; }
    bool finished() const { return cupValue_ == 0 && coins_.empty(); }

    float cupX() const { return cupX_; }
    float gateLeft(const GateRow& row, int index) const;
    const std::array<GateRow, kRows>& rows() const { return rows_; }
    const std::array<Bin, kBins>& bins() const { return bins_; }
    const std::vector<Coin>& coins() const { return coins_; }
    const std::vector<Vec2>& pegs() const { return pegs_; }

    SoundQueue sounds;

private:
    void step(float dt);
    void pourOne();
    void passGate(Coin& coin, Gate& gate, std::vector<Coin>& created);
    void land(const Coin& coin);
    float random(float lo, float hi);

    std::array<GateRow, kRows> rows_{};
    std::array<Bin, kBins> bins_{};
    std::vector<Coin> coins_;
    std::vector<Vec2> pegs_;
    std::mt19937 rng_{7};
    float cupX_ = 640.0f;
    float time_ = 0.0f;
    float pourTimer_ = 0.0f;
    int startCoins_ = 0;
    int cupValue_ = 0;
    int coinValue_ = 1;
    int bankedHalves_ = 0;
    bool pouring_ = false;
    bool halveToggle_ = false;
};

}  // namespace raster
