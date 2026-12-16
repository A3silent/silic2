#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include <glm/glm.hpp>

namespace silic2 {

struct AscensionView;
struct RiftspineView;

// Top-left GLFW window coordinates, in logical pixels. A gap is not a choice.
std::optional<int> hudDraftHit(float x,float y,int width,int height);
std::optional<int> hudLoadoutHit(float x,float y,int width,int height);

enum class HudPhase { Ready, Playing, Paused, Won, Dead };
enum class HudAudioStatus { Available, Muted, Unavailable };

struct HudEnemy {
    glm::vec2 worldXZ{0.0f};
    // Normalized top-left screen coordinates, projected by the gameplay adapter.
    glm::vec2 healthAnchor{0.5f};
    float hp = 0.0f;
    float maxHp = 1.0f;
    float secondsSinceDamage = 1000.0f;
    bool alive = true;
    bool inView = false;
    bool unobstructed = false;
    bool sentry = false;
};

struct HudTerrain { glm::vec2 minXZ{0.0f}, maxXZ{0.0f}; };
struct HudRift { glm::vec2 worldXZ{0.0f}; bool warning = false; };

// Read-only snapshot. Gameplay owns all time, visibility, statistics and input.
// Build this from the same measurement snapshot used by JSONL logging.
struct HudViewModel {
    HudPhase phase = HudPhase::Ready;
    // READY has a separate presentation clock. It never advances combat time.
    float readySeconds = 0.0f;
    float hp = 100.0f, maxHp = 100.0f;
    bool rolling = false;
    float rollCooldownRemaining = 0.0f, rollCooldownDuration = 1.0f;
    float combatSeconds = 0.0f;
    int generationSeconds = 90;
    bool endlessSurvival = false;
    bool ascensionMode = false;
    bool selectableMode = false;
    const AscensionView* ascension = nullptr; // Borrowed for this render only.
    const RiftspineView* riftspine = nullptr;
    bool riftCoreVisible = false;
    float riftFeetY = 0.f;
    bool focused = true;
    int hoveredCard = -1;
    float pickAge = 1000.f; // Simulation seconds since the latest confirmed choice.
    float pickupAge = 99.f; // Simulation seconds since the latest shard recovery.
    bool slidePickup = false; // Slide or roll at the instant of that recovery.
    unsigned pressureStage = 0;
    int nextSurgeSeconds = 0; // Zero while the final horde is sustained.
    float crosshairOpacity = 1.0f; // ADS fades ordinary reticle only; hit feedback remains.
    bool fisheyeEnabled = true;
    float fisheyeHipStrength = .33f;
    bool showFisheyeFeedback = false;
    bool cleanup = false;
    bool arenaSurvival = true;
    bool exploration=false, observationAvailable=false, calibrated=false;
    float observationProgress=0;
    std::string zoneName, objective;
    std::string mapName = "HOLLOW ORBIT";
    bool hasTransformation = true;
    float transformationStart = 45.0f, transformationDuration = 4.0f;
    int livingEnemies = 0;
    float resultLockRemaining = 0.0f;
    int kills = 0, shotsFired = 0, shotsHit = 0;
    float actualHpLoss = 0.0f;
    std::string lastDamageSource = "unknown";
    std::string fatalSource = "UNKNOWN";
    uint64_t seed = 42;
    HudAudioStatus audioStatus = HudAudioStatus::Available;
    // Ages use simulation time, stop on pause and reset on restart. No event = 1000.
    float hitAge = 1000.0f, killAge = 1000.0f, damageAge = 1000.0f;
    // Radians: 0 = forward/top, +pi/2 = right, pi = behind/bottom.
    float damageDirectionRadians = 0.0f;
    glm::vec2 playerXZ{0.0f}, playerForwardXZ{0.0f, -1.0f};
    glm::vec2 mapMinXZ{-18.0f}, mapMaxXZ{18.0f};
    std::vector<HudTerrain> terrain;
    std::vector<HudRift> rifts;
    std::vector<HudEnemy> enemies;
};

std::string hudPhaseLabel(const HudViewModel& model);
std::string hudObjectiveLabel(const HudViewModel& model);
std::string hudReadyObjective(const HudViewModel& model);

bool hudEnemyVisible(const HudEnemy& enemy);
bool hudEnemyBarVisible(const HudEnemy& enemy);
std::string hudClock(float seconds);
std::string hudAccuracy(int hits, int shots);
std::string hudHpLoss(float amount);
std::string hudFatalSource(const std::string& source);

} // namespace silic2
