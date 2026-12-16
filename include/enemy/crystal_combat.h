#pragma once
#include "game/gameplay_types.h"
#include <glm/glm.hpp>
#include <array>

namespace silic2::crystalCombat {
constexpr float bodyScale(EnemyType type) {
    return type==EnemyType::VeilRay ? 2.5f : type==EnemyType::HangingCenser ? 3.5f : 1.f;
}
constexpr glm::vec3 HoundSize{1.1f,1.35f,2.8f};
constexpr glm::vec3 RaySize=glm::vec3(3.5f,.65f,1.9f)*bodyScale(EnemyType::VeilRay);
constexpr glm::vec3 CenserSize=glm::vec3(1.6f,2.4f,1.6f)*bodyScale(EnemyType::HangingCenser);
constexpr glm::vec3 CenserMouth{0,.88f,.52f};
constexpr glm::vec3 CenserMouthOffset=CenserMouth*bodyScale(EnemyType::HangingCenser);
// The generated Crystal floor is wider than its low mineral rim (inner face at ~100 m).
constexpr float CrystalFlightRadius=99.f;
constexpr float HeavySpacing=1.5f;
constexpr int HeavyLimit=2;
constexpr int HoundHp=9, RayHp=14, CenserHp=24;
// Ascension. All ground warnings are measured to the player's feet in XZ.
// A harrier only deals damage on landing, never along its visible flight path.
constexpr glm::vec3 SpawnerSize{2.2f,3.4f,2.2f}, AnchorSize{2.5f,2.8f,2.5f};
constexpr glm::vec3 HarrierSize{2.2f,1.25f,1.7f}, HatchlingSize{.8f,.83f,.8f};
constexpr glm::vec3 SpawnerCore{0,2.35f,.68f}, SpawnerCoreRadii{.58f,.64f,.37f};
constexpr int SpawnerHp=16, AnchorHp=12, HarrierHp=7, HatchlingHp=2;
constexpr unsigned SpawnerCap=1, AnchorCap=2, HarrierCap=3, HatchlingCap=6;
constexpr float SpawnerWindup=1.5f, SpawnerPeriod=5.f, SpawnClearance=4.f;
constexpr float BroodSpeed=3.8f, BroodOffset=2.25f;
constexpr float AnchorWindup=1.35f, AnchorRadius=3.7f, AnchorRecovery=4.15f, AnchorDamage=14.f;
constexpr float HarrierAltitude=2.8f, HarrierWindup=.85f, HarrierDiveTime=.4f;
constexpr float HarrierRadius=1.85f, HarrierRecovery=1.75f, HarrierDamage=13.f;
constexpr float HatchlingWindup=.4f, HatchlingRadius=1.45f, HatchlingRecovery=1.3f, HatchlingDamage=5.f;
constexpr int SpawnerCoreHits=3, HarrierInterruptHits=2;
constexpr float AscensionStagger=1.5f;
// Only new arrivals gain endurance in the 135s and 180s stages. A full late
// pack needs two extra hits per hound and four per ray. Existing actors never
// heal or change health, and the censer's interrupt window is unchanged.
constexpr int reinforcementHp(EnemyType type, unsigned stage) {
    const int steps=stage>=4 ? 2 : stage>=3 ? 1 : 0;
    return type==EnemyType::ForkHound ? steps : type==EnemyType::VeilRay ? 2*steps : 0;
}
constexpr float HoundMinRange=6, HoundMaxRange=12, RayAltitude=5, CenserAltitude=6;
constexpr float CenserMinRange=15, CenserMaxRange=28, RayCruise=16, CenserCruise=12;
constexpr float HoundApproach=11, HoundWindup=.7f, HoundTracking=.3f;
constexpr float DashSpeed=22, DashLength=14, DashDamage=18, DashRecovery=1;
constexpr float SweepLength=14, SweepWidth=2.4f, SweepTime=1, RayWindup=.85f;
constexpr int SweepSegments=7;
constexpr float SweepDamage=12, RayRecovery=3;
constexpr float CenserWindup=1.2f, CenserRecovery=3, InterruptTime=1.2f;
constexpr float RayLockLead=1.35f, RayStagingDistance=9, RayBankSpeed=5;
constexpr float CenserDrift=5, FlightRise=7;
constexpr float CenserOrbitSpeed=1.35f, CenserLiftSpeed=.75f;
constexpr float CenserBobHeight=.18f, CenserBobRate=1.65f;
constexpr float CenserDropDistance=1, CenserDropSpeed=4;
constexpr int GlandHitLimit=3;
constexpr float VolleyTime=1, BurstRadius=2, OrbDamage=10, VolleyDamageLimit=15;
constexpr unsigned InterceptInterval=4;
constexpr float InterceptSpacing=2.5f;
inline bool isCrystalEnemy(EnemyType t) {
    return t==EnemyType::ForkHound || t==EnemyType::VeilRay || t==EnemyType::HangingCenser;
}
inline std::array<glm::vec3,3> volleyTargets(glm::vec3 center) {
    return {{center+glm::vec3(0,0,1.45f),center+glm::vec3(1.255f,0,-.725f),center+glm::vec3(-1.255f,0,-.725f)}};
}
}
