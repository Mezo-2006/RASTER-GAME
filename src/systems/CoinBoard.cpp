#include "systems/CoinBoard.h"

#include <algorithm>
#include <cmath>

namespace raster {

namespace {
constexpr float kGravity = 720.0f;
constexpr float kBounce = 0.45f;
constexpr float kStep = 1.0f / 120.0f;
constexpr float kPourInterval = 0.06f;
constexpr int kMaxPoured = 60;        // bigger hauls use more valuable coins
constexpr float kMaxCoinAge = 14.0f;  // nothing can stay on the board forever
constexpr float kGateGap = 20.0f;
constexpr float kSlide = 72.0f;
constexpr float kRowY[CoinBoard::kRows] = {505.0f, 382.0f, 259.0f};
constexpr int kBinHalves[CoinBoard::kBins] = {6, 1, 2, 4, 2, 1, 6};  // x3 .5 1 2 1 .5 x3
}  // namespace

float CoinBoard::random(float lo, float hi) {
    return std::uniform_real_distribution<float>(lo, hi)(rng_);
}

void CoinBoard::start(int totalCoins, std::mt19937& rng) {
    *this = CoinBoard{};
    rng_.seed(rng());
    startCoins_ = cupValue_ = std::max(1, totalCoins);
    coinValue_ = (startCoins_ + kMaxPoured - 1) / kMaxPoured;

    // Add and Remove gates scale with the haul: 15 to 30 percent of it.
    auto charged = [this](GateOp op) {
        const int n = std::max(4, startCoins_ * static_cast<int>(15 + rng_() % 16) / 100);
        return Gate{op, n, n, 0.0f};
    };
    const Gate halve{GateOp::Halve, 2, 0, 0.0f};

    for (int r = 0; r < kRows; ++r) {
        GateRow& row = rows_[static_cast<size_t>(r)];
        row.y = kRowY[r];
        row.phase = random(0.0f, 2.0f * kPi);
        row.speed = random(0.7f, 1.2f) * (r % 2 == 0 ? 1.0f : -1.0f);

        // Every row has a multiplier, a trap and one wild card.
        row.gates[0] = Gate{GateOp::Multiply, rng_() % 4 == 0 ? 3 : 2, 0, 0.0f};
        row.gates[1] = rng_() % 2 == 0 ? halve : charged(GateOp::Remove);
        switch (rng_() % 4) {
            case 0: row.gates[2] = halve; break;
            case 1: row.gates[2] = charged(GateOp::Remove); break;
            default: row.gates[2] = charged(GateOp::Add); break;
        }
        std::shuffle(row.gates.begin(), row.gates.end(), rng_);

        // Two staggered lines of pegs below each row.
        for (int line = 0; line < 2; ++line) {
            const int count = line == 0 ? 9 : 10;
            for (int i = 0; i < count; ++i) {
                pegs_.push_back({kLeft + (line == 0 ? 60.0f : 30.0f) + 60.0f * static_cast<float>(i),
                                 row.y - 42.0f - 36.0f * static_cast<float>(line)});
            }
        }
    }
    for (int i = 0; i < kBins; ++i) bins_[static_cast<size_t>(i)].halves = kBinHalves[i];
}

void CoinBoard::moveCup(float x) { cupX_ = clampf(x, kLeft + 40.0f, kRight - 40.0f); }

float CoinBoard::gateLeft(const GateRow& row, int index) const {
    constexpr float kTotal = 3.0f * kGateWidth + 2.0f * kGateGap;
    const float first = (kLeft + kRight - kTotal) * 0.5f + kSlide * std::sin(time_ * row.speed + row.phase);
    return first + static_cast<float>(index) * (kGateWidth + kGateGap);
}

void CoinBoard::update(float dt) {
    for (GateRow& row : rows_) {
        for (Gate& g : row.gates) g.flash = std::max(0.0f, g.flash - dt * 5.0f);
    }
    for (Bin& b : bins_) b.flash = std::max(0.0f, b.flash - dt * 4.0f);

    pourTimer_ -= dt;
    if (pouring_ && cupValue_ > 0 && pourTimer_ <= 0.0f) {
        pourOne();
        pourTimer_ = kPourInterval;
    }
    // Short sub-steps: a coin moves less than its own size per step.
    const int steps = std::max(1, static_cast<int>(std::ceil(dt / kStep)));
    for (int i = 0; i < steps; ++i) step(dt / static_cast<float>(steps));
}

void CoinBoard::pourOne() {
    Coin c;
    c.position = {cupX_ + random(-9.0f, 9.0f), kCupY - 22.0f};
    c.velocity = {random(-25.0f, 25.0f), -60.0f};
    c.value = std::min(coinValue_, cupValue_);
    cupValue_ -= c.value;
    coins_.push_back(c);
    sounds.push(Sound::CoinPour);
}

void CoinBoard::passGate(Coin& coin, Gate& gate, std::vector<Coin>& created) {
    if (gate.spent()) return;
    gate.flash = 1.0f;
    sounds.push(gate.good() ? Sound::CoinGood : Sound::CoinBad);
    auto copy = [&](int value) {
        Coin c = coin;
        c.value = value;
        c.age = 0.0f;
        c.position.x = clampf(c.position.x + random(-8.0f, 8.0f), kLeft + kCoinRadius, kRight - kCoinRadius);
        c.velocity.x += random(-70.0f, 70.0f);
        created.push_back(c);
    };
    const bool full = coins_.size() + created.size() >= kMaxCoins;

    switch (gate.op) {
        case GateOp::Multiply:
            if (full) {
                coin.value *= gate.amount;
            } else {
                for (int i = 1; i < gate.amount; ++i) copy(coin.value);
            }
            break;
        case GateOp::Add: {  // the first coin triggers the whole bonus
            const int pieces = std::min(gate.remaining, 10);
            for (int i = 0; i < pieces; ++i) {
                copy(gate.remaining / pieces + (i < gate.remaining % pieces ? 1 : 0));
            }
            gate.remaining = 0;
            break;
        }
        case GateOp::Remove: {
            const int taken = std::min(gate.remaining, coin.value);
            gate.remaining -= taken;
            coin.value -= taken;
            break;
        }
        case GateOp::Halve:  // odd values round up and down alternately
            if (coin.value % 2 != 0) {
                halveToggle_ = !halveToggle_;
                coin.value += halveToggle_ ? -1 : 1;
            }
            coin.value /= 2;
            break;
    }
}

void CoinBoard::land(const Coin& coin) {
    const float width = (kRight - kLeft) / static_cast<float>(kBins);
    const int index = std::clamp(static_cast<int>((coin.position.x - kLeft) / width), 0, kBins - 1);
    Bin& bin = bins_[static_cast<size_t>(index)];
    bin.coins += coin.value;
    bin.flash = 1.0f;
    bankedHalves_ += coin.value * bin.halves;
    sounds.push(Sound::CoinLand);
}

void CoinBoard::step(float dt) {
    time_ += dt;
    std::vector<Coin> created;
    for (Coin& c : coins_) {
        const float previousY = c.position.y;
        c.age += dt;
        c.velocity.y -= kGravity * dt;
        c.position += c.velocity * dt;

        if (c.position.x < kLeft + kCoinRadius) {
            c.position.x = kLeft + kCoinRadius;
            c.velocity.x = std::fabs(c.velocity.x) * kBounce;
        } else if (c.position.x > kRight - kCoinRadius) {
            c.position.x = kRight - kCoinRadius;
            c.velocity.x = -std::fabs(c.velocity.x) * kBounce;
        }

        if (c.nextRow < kRows) {
            GateRow& row = rows_[static_cast<size_t>(c.nextRow)];
            if (previousY >= row.y && c.position.y < row.y) {
                ++c.nextRow;  // before copying, so copies do not trigger this row again
                for (int g = 0; g < 3; ++g) {
                    const float left = gateLeft(row, g);
                    if (c.position.x >= left && c.position.x <= left + kGateWidth) {
                        passGate(c, row.gates[static_cast<size_t>(g)], created);
                        break;
                    }
                }
            }
        }

        for (const Vec2& peg : pegs_) {  // reflect about the contact normal
            const Vec2 away = c.position - peg;
            constexpr float kReach = kCoinRadius + kPegRadius;
            if (lengthSquared(away) >= kReach * kReach) continue;
            const Vec2 normal = normalized(away);
            c.position = peg + normal * kReach;
            const float speed = dot(c.velocity, normal);
            if (speed < 0.0f) {
                c.velocity -= normal * (speed * (1.0f + kBounce));
                c.velocity.x += random(-22.0f, 22.0f);  // never balance on a peg
            }
        }
    }
    coins_.insert(coins_.end(), created.begin(), created.end());

    for (Coin& c : coins_) {
        if (c.value > 0 && (c.position.y <= kBinBottom + 14.0f || c.age > kMaxCoinAge)) {
            land(c);
            c.value = 0;
        }
    }
    coins_.erase(std::remove_if(coins_.begin(), coins_.end(), [](const Coin& c) { return c.value <= 0; }),
                 coins_.end());
}

}  // namespace raster
