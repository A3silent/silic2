#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace silic2 {

enum class Loadout : uint8_t { Needler, ScatterCannon, RailLance, Count };
enum class Augment : uint8_t {
    Ricochet, SplitCore, HeavyChamber, Aftershock, SlideLoader, AirborneCircuit,
    Redline, ColdStart, BloodPickup, LastChamber, VoidMark, Eclipse, Count
};
enum class Rarity : uint8_t { Common, Rare, Epic };
enum class Tag : uint8_t { Projectile, Impact, Movement, Heat, Risk, Void, Count };
constexpr int AugmentCount = int(Augment::Count);
constexpr int MaxPicks = 6;
constexpr const char* AscensionPath = "res/gameplay/crystal_ascension.json";
using BuildLevels = std::array<int, AugmentCount>;
using Offers = std::array<Augment, 3>;
const char* toString(Loadout value);
const char* toString(Augment value);
const char* toString(Rarity value);
const char* toString(Tag value);

struct Emission {
    int damage = 0, count = 0, pierce = 0;
    float speed = 0, spread = 0, push = 0, windup = 0, cooldown = 0;
};

struct EmitterDefinition {
    std::string name, primaryText, specialText;
    int tags = 0, cost = 0, cycle = 0;
    float impulse = 0;
    Emission primary, special;
};

struct AugmentDefinition {
    std::string name;
    std::array<std::string, 3> description;
    Rarity rarity = Rarity::Common;
    int tags = 0, requiresAny = 0, conflicts = 0;
    int maxLevel = 1, weight = 0;
    bool core = false;
};

struct AscensionRules {
    std::array<EmitterDefinition, int(Loadout::Count)> emitters;
    std::array<AugmentDefinition, AugmentCount> cards;
    std::array<int, MaxPicks> xp, seconds;
    int killXp = 0, shardXp = 0, startCharge = 0, maxCharge = 0;
    float shardLife = 0, pickupRadius = 0, slideRadius = 0;
    float flowPerShard = 0, flowGrace = 0, flowDecay = 0, flowHaste = 0;
    float heavyDamage = 0, heavyPush = 0, heavyRate = 0, splitDamage = 0;
    float shockRadius = 0, shockWindow = 0, jumpWindow = 0;
    int shockThreshold = 0, shockDamage = 0, loaderCount = 0;
    float heatTime = 0, warningTime = 0, redlineRate = 0, redlineSpread = 0;
    float burnDamage = 0, coldTime = 0, coldPush = 0;
    float bloodRadius = 0, heal = 0, lastHp = 0;
    int bloodCount = 0;
    float markTime = 0, pullRadius = 0, pullDistance = 0;
    float eclipseRadius = 0, eclipseDamage = 0;

    const AugmentDefinition& card(Augment id) const { return cards.at(int(id)); }
    const EmitterDefinition& emitter(Loadout id) const { return emitters.at(int(id)); }
    bool eligible(Loadout weapon, const BuildLevels& levels, Augment card) const;
};

AscensionRules parseAscensionRules(const std::string& json, const std::string& path);
AscensionRules loadAscensionRules(const std::string& path = AscensionPath);
// An independent stream for each choice and redraw. No dependency on firing or enemies.
Offers draftOffers(const AscensionRules&, Loadout, const BuildLevels&, uint64_t seed,
                   int pick, const Offers* exclude = nullptr);

} // namespace silic2
