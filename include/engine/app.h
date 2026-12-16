#pragma once
#include <memory>
#include <fstream>
#include <map>
#include <set>
#include <vector>
#include <string>
#include <glm/glm.hpp>
#include "engine/app_options.h"
#include "engine/input_buffer.h"
#include "engine/run_state.h"
#include "engine/aim_state.h"
#include "engine/view_lens.h"
#include "game/gameplay_types.h"
#include "game/ascension.h"
#include "game/riftspine.h"
struct GLFWwindow;
namespace silic2 {
class Map; class MapRenderer; class PixelRenderer; class Camera; class Player;
class Weapon; class GroundParticleSystem; class EnemyManager; class EnemyProjectileSystem;
class HudRenderer; class RunController; class EncounterDirector; class AudioSystem;
class CharacterPresentation; class Shader; class ExplorationController;
struct HudViewModel;
struct EnemyAction;
struct WeaponUpdateResult;
struct AscensionReplay;
class App {
public:
    explicit App(uint64_t runSeed);
    explicit App(const AppOptions& options);
    ~App();
    void run();
    bool loadMap(const std::string& mapFile);
private:
    AppOptions options;
    FisheyeSettings fisheye;
    std::filesystem::path generalConfigFile;
    float fisheyeFeedbackSeconds = 0.f;
    AimState aim;
    bool aimHeld=false;
    float adsFrozenBlend=0;
    GLFWwindow* window = nullptr;
    std::unique_ptr<Map> currentMap;
    std::unique_ptr<MapRenderer> mapRenderer;
    std::unique_ptr<PixelRenderer> pixelRenderer;
    std::unique_ptr<Camera> camera;
    std::unique_ptr<Player> player;
    std::unique_ptr<Weapon> weapon;
    std::unique_ptr<GroundParticleSystem> groundParticles;
    std::unique_ptr<EnemyManager> enemyManager;
    std::unique_ptr<EnemyProjectileSystem> hostileProjectiles;
    std::unique_ptr<HudRenderer> hudRenderer;
    std::unique_ptr<RunController> runController;
    std::unique_ptr<EncounterDirector> director;
    std::unique_ptr<ExplorationController> exploration;
    std::unique_ptr<AudioSystem> audio;
    std::unique_ptr<CharacterPresentation> characters;
    std::unique_ptr<Shader> projectileShader;
    unsigned int projectileVAO=0, projectileVBO=0;
    std::ofstream runLog, acceptanceLog, combatLog, ascensionLog, riftLog;
    // Only a Crystal title or explicit Ascension replay can opt into progression.
    bool selectableMode=false, ascensionMode=false, captureStarted=false, draftFocusGuard=false;
    Loadout selectedLoadout=Loadout::Needler;
    uint64_t selectedSeed=42, lastAscensionCue=0;
    Ascension ascension;
    Riftspine riftspine;
    void updateRiftspine(float dt, glm::vec3 from, const RiftspineView& previous);
    void updateRiftReplay();
    void captureRiftPose();
    AscensionInput ascensionInput;
    std::unique_ptr<AscensionReplay> ascReplay;
    void updateAscensionReplay();
    void updateAscensionFlow();
    void updateAscensionRoute();
    void driveAscension();
    void captureAscensionPose();
    void replayHold(int key,bool pressed);
    void replayMouse(int button,bool pressed);
    void replayTap(int key);
    void replayClickCard(int index);
    int cardAtCursor() const;
    void sampleCrystalPressure(bool observer);
    void startSelectedRun();
    bool handleAscensionPress(Control button);
    bool openDraft();
    bool chooseAugment(int index);
    void consumeAscensionCues(const Offers* previous=nullptr);
    WeaponUpdateResult updateAscensionWeapon(float dt);
    std::string formatRunResult() const;
    bool cleanAscension() const;
    void logProgressState();
    void selectBenchmarkAugment();
    std::map<uint32_t,float> awaitingFirstThreat;
    // Director requests and enemy instances advance independently in endless runs.
    static uint32_t actorAudioSource(uint32_t id) { return id | 0x80000000u; }
    void handleEnemyAction(const EnemyAction& action);
    void logCombat(const char* event, EnemyType type, uint32_t id, float value = 0.f);
    void updateCrystalAcceptance(float dt);
    std::set<EnemyType> witnessedTypes;
    std::set<std::string> crystalPoseCaptures;
    unsigned censerInterrupts = 0;
    size_t crystalPeakLive=0, crystalFinalPeak=0;
    float crystalNextSample=0.f;
    float crystalOuterSeconds = 0, crystalSprintSeconds = 0;
    bool crystalPaused = false, crystalRestarted = false;
    float crystalPauseClock = 0;
    std::vector<glm::vec4> crystalPauseSnapshot;
    bool isCrystalRoute() const;
    std::string currentMapFile;
    bool crystalSurvival=false;
    bool arena=false;
    GameState gameState=GameState::READY;
    float stateTimer=0, deltaTime=0;
    InputBuffer input;
    bool focused=true;
    // Older maps retain their polled controls, including held buttons on resume.
    bool escWasPressed=false, rWasPressed=false, leftMouseWasPressed=false, enterWasPressed=false;
    bool contactDamageActive=false, transformationPlayed=false, wasSliding=false, wasRolling=false;
    float chaserCueCooldown=0;
    bool refocused=false;
    float pickAge=1000, pickupAge=99.f;
    bool slidePickup=false;
    float hitAge=1000,killAge=1000,damageAge=1000,damageDirection=0;
    glm::vec3 previousPlayerPosition{0};
    int acceptanceRuns=0, acceptanceFrames=0, screenshotStage=0;
    double modeStarted=0, frameStarted=0, flowPlaybackSeconds=0;
    std::vector<double> frameTimes;
    size_t stressUpdatedFrames=0, stressRenderedFrames=0, stressExtraChasers=0;
    bool acceptanceFailed=false;
    size_t journeyNode=0;
    float journeyHold=0;
    int journeyPhase=-1;
    int combatLap=0;
    float noVisibleSeconds=0,longestNoVisible=0,firstFireSeconds=-1;
    int combatLastShots=0;
    bool combatShiftBefore=false,combatShiftAfter=false,combatLowerCaptured=false;
    float generationGap=0,longestGenerationGap=0,cleanupGap=0,longestCleanupGap=0,cleanupRefresh=0;
    glm::vec3 cleanupWaypoint{0};
    std::string pendingScreenshot;
    bool frameCaptured=false;
    int flowStep=0;
    float flowFrozenTime=0;
    float leanFrozenRoll=0;
    uint64_t flowAudioFrames=0;
    glm::vec3 flowFrozenPosition{0};
    FisheyeSettings flowInitialLens;
    static uint64_t residentBytes();
    bool initWindow();
    void cleanup();
    void processInput();
    void processLegacyInput();
    void handlePress(Control button);
    void updateLensSetting(Control button);
    void returnToReady();
    void processMousePosition(double x,double y);
    void update(float dt);
    void updatePlaying(float dt);
    void updateFirstPerson(float dt);
    void updateAdsAcceptance(float dt);
    void render();
    void setState(GameState next);
    void finishCurrentRun(RoomResult result, RunEndReason reason);
    void restartCurrentRun();
    void resetRuntimeState();
    glm::vec3 getPlayerStartPosition() const;
    HudViewModel makeHud(const glm::mat4& view, const glm::mat4& projection,
                         const ViewLens& lens = {}) const;
    bool visible(const glm::vec3& from,const glm::vec3& to) const;
    float applyDamage(float amount,DamageSource source,const glm::vec3& origin,bool newEvent=true);
    void firePrimary();
    void updateAcceptance(float dt);
    void updateRcFlow();
    void populateStressEnemies();
    void fillStressProjectiles();
    void checkCrystalStressLoad(size_t chasers,size_t sentries,bool rendered);
    void updateExplorationAcceptance(float dt);
    void updateSpatialCombatAcceptance(float dt);
    void recordPerformance();
    void captureScreenshot(const std::string& name,int width=0,int height=0);
    void logReset();
    void renderProjectiles(const glm::mat4& view,const glm::mat4& projection);
    static void framebufferSizeCallback(GLFWwindow*,int,int);
    static void keyCallback(GLFWwindow*,int,int,int,int);
    static void mouseCallback(GLFWwindow*,double,double);
    static void mouseButtonCallback(GLFWwindow*,int,int,int);
    static void scrollCallback(GLFWwindow*,double,double);
    static void focusCallback(GLFWwindow*,int);
};
}
