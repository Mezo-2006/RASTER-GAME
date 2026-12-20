#include "systems/Upgrades.h"

#include <algorithm>

namespace raster {

namespace {
using U = UpgradeId;
using R = Rarity;
using K = UpgradeKind;

constexpr UpgradeInfo kCatalogue[] = {
    {U::RapidLoader, "RAPID LOADER", "Cannon fires", "15% faster", R::Common, K::Cannon, 4},
    {U::HullPlating, "HULL PLATING", "+25 maximum hull", "and repairs 25", R::Common, K::Ship, 4},
    {U::PowerCells, "POWER CELLS", "+20 maximum", "energy", R::Common, K::Energy, 3},
    {U::QuickCharge, "QUICK CHARGE", "Energy refills", "25% faster", R::Common, K::Energy, 4},
    {U::Thrusters, "THRUSTERS", "Ship moves", "12% faster", R::Common, K::Ship, 3},
    {U::CorePatch, "CORE PATCH", "Repairs the core", "by 30 right now", R::Common, K::Core, 0},

    {U::HeavyRounds, "HEAVY ROUNDS", "+1 cannon", "damage", R::Rare, K::Cannon, 3},
    {U::WideBeam, "WIDE BEAM", "Laser +2 damage", "and a wider line", R::Rare, K::Laser, 3},
    {U::HardenedRing, "HARDENED RING", "Shields take +4 hits", "and last 3s longer", R::Rare, K::Shield, 3},
    {U::BigPayload, "BIG PAYLOAD", "Missile +2 damage", "25% bigger blast", R::Rare, K::Missile, 3},
    {U::LeanRaster, "LEAN RASTER", "All drawings cost", "12% less energy", R::Rare, K::Energy, 3},
    {U::CoinMagnet, "COIN MAGNET", "+25% coins to drop", "after every wave", R::Rare, K::Coin, 2},

    {U::TwinCannon, "EXTRA BARREL", "Cannon fires one", "more bullet", R::Epic, K::Cannon, 2},
    {U::PiercingRounds, "PIERCING ROUNDS", "Bullets pass through", "two more enemies", R::Epic, K::Cannon, 1},
    {U::PrismLaser, "PRISM LASER", "Every laser splits", "into three beams", R::Epic, K::Laser, 1},
    {U::MirrorShield, "MIRROR SHIELD", "Blocked eggs fly back", "at the enemy", R::Epic, K::Shield, 1},
    {U::ClusterCurve, "CLUSTER CURVE", "Missiles burst into", "ten bullets", R::Epic, K::Missile, 1},
    {U::SpareShip, "SPARE SHIP", "+1 life", "", R::Epic, K::Ship, 2},

    {U::BulletTime, "BULLET TIME", "The battle slows down", "while you draw", R::Legendary, K::Energy, 1},
    {U::SupernovaLine, "SUPERNOVA LINE", "Enemies killed by the", "laser explode", R::Legendary, K::Laser, 1},
    {U::TwinCurve, "MIRROR CURVE", "Each missile launches", "a free mirrored twin", R::Legendary, K::Missile, 1},
    {U::PhoenixCore, "PHOENIX CORE", "Once: a destroyed core", "returns with 50 health", R::Legendary, K::Core, 1},
};
static_assert(sizeof(kCatalogue) / sizeof(kCatalogue[0]) == kUpgradeCount, "one entry per UpgradeId");

Rarity rollRarity(int wave, std::mt19937& rng) {
    const int luck = std::min(wave - 1, 8);
    const int legendary = 3 + luck * 2;  // percent
    const int epic = 12 + luck * 3;
    const int rare = 30 + luck;
    const int roll = static_cast<int>(rng() % 100);
    if (roll < legendary) return Rarity::Legendary;
    if (roll < legendary + epic) return Rarity::Epic;
    if (roll < legendary + epic + rare) return Rarity::Rare;
    return Rarity::Common;
}
}  // namespace

const UpgradeInfo& infoFor(UpgradeId id) { return kCatalogue[static_cast<size_t>(id)]; }

const char* rarityName(Rarity rarity) {
    switch (rarity) {
        case Rarity::Common: return "COMMON";
        case Rarity::Rare: return "RARE";
        case Rarity::Epic: return "EPIC";
        case Rarity::Legendary: return "LEGENDARY";
    }
    return "?";
}

int priceOf(Rarity rarity) {
    switch (rarity) {
        case Rarity::Common: return 15;
        case Rarity::Rare: return 35;
        case Rarity::Epic: return 70;
        case Rarity::Legendary: return 130;
    }
    return 0;
}

void Shop::open(int wave, bool bossCleared, const Upgrades& owned, std::mt19937& rng) {
    wave_ = wave;
    rerollPrice_ = kFirstReroll;
    fill(owned, rng, bossCleared);
}

void Shop::reroll(const Upgrades& owned, std::mt19937& rng) {
    rerollPrice_ += 4;
    fill(owned, rng, false);
}

void Shop::fill(const Upgrades& owned, std::mt19937& rng, bool guaranteeLegendary) {
    offers_.clear();
    auto pick = [&](Rarity wanted) {
        // Anything still available and not already on the shelf, of that rarity.
        std::vector<UpgradeId> pool;
        for (const UpgradeInfo& u : kCatalogue) {
            const bool shown = std::any_of(offers_.begin(), offers_.end(),
                                           [&u](const Offer& o) { return o.id == u.id; });
            if (u.rarity == wanted && owned.canTake(u.id) && !shown) pool.push_back(u.id);
        }
        if (!pool.empty()) offers_.push_back({pool[rng() % pool.size()], false});
    };
    if (guaranteeLegendary) pick(Rarity::Legendary);
    // A sold-out rarity simply rolls again; the attempt limit covers a full collection.
    for (int tries = 0; tries < 400 && static_cast<int>(offers_.size()) < kOffers; ++tries) {
        pick(rollRarity(wave_, rng));
    }
    // Cheapest first, so the shelf reads from common to legendary.
    std::stable_sort(offers_.begin(), offers_.end(), [](const Offer& a, const Offer& b) {
        return infoFor(a.id).rarity < infoFor(b.id).rarity;
    });
}

}  // namespace raster
