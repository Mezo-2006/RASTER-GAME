#pragma once
// Upgrades.h - the catalogue of shop upgrades and the set owned in this run.

#include <array>
#include <random>
#include <vector>

namespace raster {

enum class Rarity { Common, Rare, Epic, Legendary };

enum class UpgradeId {
    // Common
    RapidLoader, HullPlating, PowerCells, QuickCharge, Thrusters, CorePatch,
    // Rare
    HeavyRounds, WideBeam, HardenedRing, BigPayload, LeanRaster, CoinMagnet,
    // Epic
    TwinCannon, PiercingRounds, PrismLaser, MirrorShield, ClusterCurve, SpareShip,
    // Legendary
    BulletTime, SupernovaLine, TwinCurve, PhoenixCore,
    Count
};
constexpr int kUpgradeCount = static_cast<int>(UpgradeId::Count);

enum class UpgradeKind { Cannon, Laser, Shield, Missile, Ship, Energy, Core, Coin };

struct UpgradeInfo {
    UpgradeId id;
    const char* name;
    const char* line1;
    const char* line2;
    Rarity rarity;
    UpgradeKind kind;
    int maxLevel;  // 0 = can be bought any number of times
};

const UpgradeInfo& infoFor(UpgradeId id);
const char* rarityName(Rarity rarity);
int priceOf(Rarity rarity);

class Upgrades {
public:
    int level(UpgradeId id) const { return levels_[static_cast<size_t>(id)]; }
    bool has(UpgradeId id) const { return level(id) > 0; }
    bool canTake(UpgradeId id) const {
        const int limit = infoFor(id).maxLevel;
        return limit == 0 || level(id) < limit;
    }
    void add(UpgradeId id) { ++levels_[static_cast<size_t>(id)]; }

private:
    std::array<int, kUpgradeCount> levels_{};
};

struct Offer {
    UpgradeId id = UpgradeId::RapidLoader;
    bool sold = false;
};

class Shop {
public:
    static constexpr int kOffers = 4;
    static constexpr int kFirstReroll = 6;

    // Opens the shop. Later waves are luckier; a boss wave guarantees a legendary.
    void open(int wave, bool bossCleared, const Upgrades& owned, std::mt19937& rng);
    void reroll(const Upgrades& owned, std::mt19937& rng);

    const std::vector<Offer>& offers() const { return offers_; }
    std::vector<Offer>& offers() { return offers_; }
    int rerollPrice() const { return rerollPrice_; }

private:
    void fill(const Upgrades& owned, std::mt19937& rng, bool guaranteeLegendary);

    std::vector<Offer> offers_;
    int wave_ = 1;
    int rerollPrice_ = kFirstReroll;
};

}  // namespace raster
