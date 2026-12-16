#pragma once

#include <cstdint>

namespace silic2 {

enum class EnemyType : uint8_t {
    Unknown,
    Chaser,
    Sentry,
    ForkHound, VeilRay, HangingCenser,
    Spawner, Anchor, Harrier, Hatchling,
    Count
};

constexpr bool isAscensionEnemy(EnemyType type) {
    return type==EnemyType::Spawner || type==EnemyType::Anchor ||
           type==EnemyType::Harrier || type==EnemyType::Hatchling;
}

enum class AttackPhase : uint8_t { Idle, Approach, Windup, Attack, Recovery, Interrupted };

enum class DamageSource : uint8_t {
    EnemyContact,
    EnemyProjectile,
    Environment,
    SelfDamage,
    Unknown,
    HoundDash, RaySweep, CenserBurst,
    AnchorPulse, HarrierDive, HatchlingBite,
    RiftspineWake,
    Count
};

constexpr DamageSource damageSourceForStrike(EnemyType type) {
    switch (type) {
        case EnemyType::ForkHound: return DamageSource::HoundDash;
        case EnemyType::VeilRay: return DamageSource::RaySweep;
        case EnemyType::Anchor: return DamageSource::AnchorPulse;
        case EnemyType::Harrier: return DamageSource::HarrierDive;
        case EnemyType::Hatchling: return DamageSource::HatchlingBite;
        default: return DamageSource::Unknown;
    }
}

enum class RoomResult : uint8_t {
    Cleared,
    PlayerDied,
    Abandoned
};

enum class RunEndReason : uint8_t {
    Completed,
    PlayerDied,
    Restarted,
    Quit
};

enum class MovementState : uint8_t {
    Other,
    Sliding
};

const char* toString(EnemyType type);
const char* toString(DamageSource source);
const char* toString(RoomResult result);
const char* toString(RunEndReason reason);

} // namespace silic2
