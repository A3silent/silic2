#pragma once

#include "game/augment.h"
#include "game/gameplay_types.h"
#include <glm/glm.hpp>
#include <memory>
#include <vector>

namespace silic2 {

class SpatialWorld;

struct AscensionInput {
    glm::vec3 feet{0};
    float hp = 100, maxHp = 100, strafe = 0;
    bool airborne = false, sliding = false, rolling = false;
    bool primary = false, special = false, aimed = false;
};

enum class AscensionCueKind : uint8_t {
    Primary, Windup, Special, Empty, Impact, Bounce, Split, Shock, Mark, Pull,
    Drop, Fading, Pickup, SlidePickup, Reload, Heal, AirReady, AirJump,
    Warning, Burn, Cold, Last, EclipseIn, EclipseOut, Reward, Open, Bank, Reroll, Pick
};
const char* toString(AscensionCueKind kind);
struct AscensionCue {
    uint64_t id = 0;
    AscensionCueKind kind{};
    glm::vec3 position{0}, direction{0};
    float value = 0; // count, damage, duration or area radius in world units
    uint32_t enemyId = 0;
    Augment augment = Augment::Count;
};

struct ShardView {
    uint64_t id = 0;
    glm::vec3 position{0}, landing{0};
    float ttl = 0, fallSpeed = 0;
    int count = 0;
};
struct MarkView { uint32_t enemyId; float ttl; };
struct EffectStats { int triggers = 0, damage = 0, kills = 0; };
struct AscensionStats {
    int shots = 0, hits = 0, kills = 0, damage = 0, specials = 0;
    int dropped = 0, collected = 0, expired = 0, slideCollected = 0;
    int derived = 0, suppressed = 0, rerolls = 0;
    float healed = 0, selfDamage = 0;
    std::array<EffectStats, AugmentCount> effects{};
    std::array<Augment, MaxPicks> choices{}; // first picks entries only
    std::array<float, MaxPicks> earnedAt{};
};

struct AscensionView {
    const AscensionRules* rules = nullptr; // owned by Ascension for the entire run
    Loadout loadout = Loadout::Needler;
    int pending = 0, picks = 0, rerolls = 1, xp = 0, nextXp = 0;
    float elapsed = 0, nextAt = 0;
    bool drafting = false;
    Offers offers{};
    BuildLevels levels{};
    int level(Augment id) const { return levels.at(int(id)); }

    int charge = 0, loaderProgress = 0, bloodProgress = 0;
    float flow = 0, specialCooldown = 0, movementScale = 1;
    float heat = 0, windup = 0; // 0..1
    bool specialWindup = false, airJump = false, eclipse = false;
    bool overheated = false, coldReady = false, lowHp = false;
    std::vector<ShardView> shards;
    std::vector<MarkView> marks;
    std::vector<AscensionCue> cues; // current action only, monotonic IDs within a run
    AscensionStats stats;
};

// Immutable emission parameters sampled when the attack actually leaves the player.
struct AscensionShot {
    uint64_t id = 0, pattern = 0;
    Emission emission;
    bool special = false, cold = false, last = false, eclipse = false;
    BuildLevels levels{};
    // Keep fractional bonuses across shots and attribute only actual HP lost.
    std::array<int, 15> heavyBonus{}, eclipseBonus{};
    float lag = 0; // seconds left in this step after emission
};
struct AscensionStep {
    std::vector<AscensionShot> shots;
    float heal = 0, selfDamage = 0;
    float recoil = 0, sidestep = 0;
};

class Ascension {
public:
    void load(const std::string& path = AscensionPath);
    void reset(uint64_t seed, Loadout weapon);
    void clear();
    const AscensionView& view() const { return state; }
    const AscensionRules& rules() const { return *config; }

    bool openDraft();
    bool bankDraft();
    bool reroll();
    bool choose(int slot);
    void cancelFire();
    bool consumeAirJump();
    void recordVitals(float actualHeal, float actualSelfDamage);

    AscensionStep advance(float dt, const AscensionInput& input, const SpatialWorld* world = nullptr);
    void onKill(EnemyType type, glm::vec3 center, bool airborne,
                const SpatialWorld* world = nullptr, float floorY = 0);

private:
    friend class AscensionCombat; // applies hits from the real swept collision path
    std::shared_ptr<const AscensionRules> config;
    AscensionView state;
    uint64_t seed = 0, nextCue = 1, nextShard = 1, nextShot = 1;
    double elapsed = 0;
    bool haveDraft = false, usedAirJump = false, jumped = false;
    float pickupAge = 0, airTime = 0, idle = 0, burnTime = 0;
    float primaryDelay = 0, specialTime = 0;
    std::array<double, 2> heavyCarry{}, eclipseCarry{}; // separate primary and special
    int cycle = 0;
    struct Streak { uint32_t target; int damage; float ttl; };
    std::vector<Streak> streaks;

    void updateRewards();
    void updateShards(float dt, const AscensionInput&, const SpatialWorld*, AscensionStep&);
    void updateEmitter(float dt, const AscensionInput&, AscensionStep&);
    void cue(AscensionCueKind, glm::vec3 position = {}, float value = 0,
             Augment effect = Augment::Count, uint32_t enemyId = 0, glm::vec3 direction = {});
    void trigger(Augment effect);
    bool aftershock(uint32_t target, int damage);
    bool mark(uint32_t target, glm::vec3 center, bool killed, bool apply);
};

} // namespace silic2
