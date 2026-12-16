#include "engine/app_options.h"
#include "engine/camera.h"
#include "engine/input_buffer.h"
#include "engine/map.h"
#include "game/seed_service.h"
#include "hud/hud_view_model.h"
#include "player/player.h"
#include "test_support.h"
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <utility>
#include <vector>

using namespace silic2;
using silic2::test::require;

namespace {
void crystalCameraRetry() {
    Map map;
    require(map.loadFromFile(CrystalMap),"load Crystal for seeded input playback");
    Player player;
    auto replay=[&](uint64_t seed,bool disturb) {
        constexpr float dt=1.f/30;
        player.respawn({34,.015f,24},SeedService::deriveSeed(seed,"crystal.camera"));
        Camera camera(player.getEyePosition());
        std::vector<std::pair<glm::vec3,glm::vec3>> frames;
        bool sprint=false,slide=false;
        for (int i=0;i<90;++i) {
            if (disturb) (void)std::rand();
            // Aim from the previous eye, so a shake difference affects steering.
            camera.setDirection(glm::vec3(30,1.4f,-20)-camera.getPosition());
            PlayerInput keys;
            keys.forward=keys.sprint=true;
            keys.crouch=i==30;
            player.processInput(keys,&camera,dt);
            player.update(dt,&map);
            camera.setPosition(player.getEyePosition()+player.getCameraOffset());
            sprint|=player.getState()==PlayerState::RUNNING;
            slide|=player.getState()==PlayerState::SLIDING;
            frames.emplace_back(player.getPosition(),player.getCameraOffset());
        }
        require(sprint && slide,"replay exercises both random camera effects");
        return frames;
    };
    const auto first=replay(42,false);
    require(first==replay(42,true),"retry restores Crystal camera and steering despite external rand calls");
    require(first!=replay(43,false),"Crystal camera shake depends on the run seed");
    require(first==replay(42,false),"other runs cannot leak camera state into the next retry");
}

void cardPressSnapshot() {
    // Logical points in a compact window. Moving over another card on
    // release must not change a choice or turn a press in the gap into one.
    constexpr int width=728,height=486;
    for (bool draft:{false,true}) {
        const auto hit=draft ? hudDraftHit : hudLoadoutHit;
        const float y=draft ? 135.f : 300.f;
        for (int slot:{0,1,2,-1}) {
            const float x=slot<0 ? 250.f : 120.f+226.f*slot;
            const auto press=hit(x,y,width,height);
            const auto hover=hit(slot==0 ? 346.f : 120.f,y,width,height);
            require(hover && *hover!=slot,"release must be over a different card");
            InputBuffer input;
            input.queue(Control::Fire,true,press.value_or(-1));
            input.queue(Control::Fire,false,*hover);
            require(input.nextPress()==Control::Fire && input.selectedCard()==slot,
                    "loadout and draft choices use only the pressed card");
            require(input.nextPress()==Control::Count,"release cannot select a second card");
        }
    }
}

void ascensionMovement() {
    Map map;
    require(map.loadFromFile(CrystalMap),"load the real spire for mobility tests");
    Player player;
    Camera camera;
    constexpr float step=1.f/60;
    const glm::vec3 start{25,.015f,0};
    player.respawn(start);
    player.update(step,&map);
    require(player.heal(8)==0 && player.takeDamage(3)==3 && player.heal(8)==3,
            "healing reports only the actual restored amount");
    PlayerInput forward;
    forward.forward=true;
    auto distance=[&](float scale) {
        player.respawn(start);
        player.update(step,&map);
        for (int i=0;i<30;++i) {
            player.processInput(forward,&camera,step,{},scale);
            player.update(step,&map);
        }
        return glm::length(player.getPosition()-start);
    };
    const float uncharged=distance(1.f);
    require(uncharged>1 && std::abs(distance(.85f)/uncharged-.85f)<.001f,
            "winding a rail scales ordinary movement");
    PlayerInput jump;
    jump.jump=true;
    player.processInput(jump,&camera,step);
    for (int i=0;i<30;++i) player.update(step,&map);
    require(!player.isOnGround() && player.getVelocity().y<0,"airborne test reaches descent");
    player.airJump();
    const auto velocity=player.getVelocity();
    const auto before=player.getPosition();
    player.applyImpulse({5,8,0},&map);
    require(velocity.y>0 && player.getVelocity()==velocity &&
            glm::distance(player.getPosition(),before+glm::vec3(5,0,0))<.001f,
            "mobility displacement keeps jump velocity and ignores vertical displacement");
    player.respawn({0,.015f,10});
    player.update(step,&map);
    player.applyImpulse({0,0,-18},&map);
    require(player.getPosition().z>0 && player.getPosition().z<10 && player.getPosition().y>=0,
            "a large ability displacement cannot cross the Crystal spire");
    player.takeDamage(player.getMaxHp());
    require(player.heal(25)==0 && player.isDead(),"healing cannot undo a fatal hit");
}
}

void runAppInputTests() {
    crystalCameraRetry();
    cardPressSnapshot();
    ascensionMovement();
    InputBuffer input;
    input.queue(Control::Enter, true);
    input.queue(Control::Enter, false);
    input.queue(Control::Roll, true);
    input.queue(Control::Roll, false);
    require(input.nextPress()==Control::Enter, "start tap delivered before the roll");
    input.changeState();
    require(input.nextPress()==Control::Roll && input.nextPress()==Control::Count,
            "press and release in one poll still deliver a roll");
    require(input.down(Control::Roll), "short roll tap remains active for a simulation step");
    input.endFrame();
    require(!input.down(Control::Roll), "short taps do not stick");
    input.queue(Control::Fire,true);
    require(input.nextPress()==Control::Fire,"fresh fire edge");
    input.changeState();
    input.queue(Control::Fire,true);
    require(input.nextPress()==Control::Count && !input.down(Control::Fire),
            "held or repeated fire cannot cross a state boundary");
    input.queue(Control::Fire,false);
    input.queue(Control::Fire,true);
    require(input.nextPress()==Control::Fire && input.down(Control::Fire),
            "releasing and pressing in the same frame rearms fire");
    input.queue(Control::Escape,true);
    input.loseFocus();
    require(!input.down(Control::Fire) && input.nextPress()==Control::Count,
            "focus loss clears active input and pending commands");

    input.queue(Control::Retry,true);
    input.queue(Control::Fire,true);
    require(input.nextPress()==Control::Retry && input.nextPress()==Control::Fire,
            "simultaneous result inputs are delivered once and in order");
    input.changeState();
    input.queue(Control::Retry,true);
    input.queue(Control::Fire,true);
    require(input.nextPress()==Control::Count && !input.down(Control::Retry) &&
            !input.down(Control::Fire), "held result shortcuts cannot start a second run");
    input.queue(Control::Retry,false);
    input.queue(Control::Retry,true);
    require(input.nextPress()==Control::Retry && !input.down(Control::Fire),
            "new retry edge is independent of held fire");
    input.loseFocus();
    input.queue(Control::Forward,true);
    input.queue(Control::Draft,true);
    input.queue(Control::One,true);
    input.queue(Control::Fire,true,1);
    require(input.nextPress()==Control::Forward && input.nextPress()==Control::Draft,"draft command ordering");
    input.consumePending();
    require(input.nextPress()==Control::Count && !input.down(Control::Fire) && !input.down(Control::One),
            "opening a draft consumes clicks and choices queued before the cards were visible");
    input.queue(Control::Fire,true,0);
    require(input.nextPress()==Control::Count,"held fire does not choose a card");
    input.queue(Control::Fire,false);
    input.queue(Control::Fire,true,2);
    input.queue(Control::Fire,false);
    input.queue(Control::Fire,true,1);
    require(input.nextPress()==Control::Fire && input.selectedCard()==2,"card hit captured at first press");
    input.consumePending();
    input.resumeMovement();
    require(input.nextPress()==Control::Count && input.down(Control::Forward) && !input.down(Control::Fire),
            "a double click commits once and resumes held movement without firing");
    input.loseFocus();
    input.resumeMovement();
    require(!input.down(Control::Forward),"focus loss does not restore stale movement");

    // Exercise path policy without creating any files or touching a real configuration.
    namespace fs = std::filesystem;
    const auto launch=fs::current_path();
    const auto bundle=launch/"Local Candidate.app"/"Contents";
    const auto exe=bundle/"MacOS"/"Silic2";
    // Use the native absolute root, including its drive or share on Windows.
    const auto home=launch.root_path()/"Isolated Home";
    const auto support=home/"Library"/"Application Support"/"Silic2";
    AppOptions packaged;
    require(resolveLaunchPaths(packaged,false,false,exe,home)==bundle/"Resources",
            "macOS package loads assets from Contents/Resources");
    require(packaged.configDirectory==support && fs::path(packaged.outputDirectory)==support/"runs"
            && packaged.mapFile==CrystalMap && packaged.crystalBundle,
            "package opens Crystal and stores settings and logs outside Resources");
    bool rejectedRelativeHome=false;
    try {
        AppOptions invalid;
        resolveLaunchPaths(invalid,false,false,exe,"relative-home");
    } catch (const std::runtime_error&) {
        rejectedRelativeHome=true;
    }
    require(rejectedRelativeHome,"a package must not store preferences under a relative HOME");
    AppOptions explicitPaths;
    explicitPaths.mapFile="my arena.json";
    explicitPaths.outputDirectory="my logs";
    resolveLaunchPaths(explicitPaths,true,true,exe,home);
    require(fs::path(explicitPaths.mapFile)==launch/"my arena.json" &&
            fs::path(explicitPaths.outputDirectory)==launch/"my logs" &&
            explicitPaths.configDirectory==support,"explicit paths use the caller's directory");
    AppOptions acceptance;
    acceptance.acceptance="rc-flow";
    resolveLaunchPaths(acceptance,false,false,exe,home);
    require(acceptance.configDirectory==support/"acceptance"/"rc-flow" &&
            fs::path(acceptance.outputDirectory)==acceptance.configDirectory,
            "acceptance never reads ordinary bundle preferences");
    acceptance.outputDirectory="QA";
    resolveLaunchPaths(acceptance,false,true,exe,{});
    require(acceptance.configDirectory==launch/"QA" && fs::path(acceptance.outputDirectory)==launch/"QA",
            "explicit acceptance output needs no user HOME");
    AppOptions loose;
    require(resolveLaunchPaths(loose,false,false,launch/"silic2",home).empty() &&
            loose.configDirectory.empty() && fs::path(loose.outputDirectory)==fs::path("artifacts")/"runs" &&
            loose.mapFile==HollowMap && !loose.crystalBundle,
            "loose executable keeps the existing working directory convention");
    loose.acceptance="flow";
    resolveLaunchPaths(loose,false,false,launch/"silic2",home);
    require(loose.configDirectory==fs::path("artifacts")/"acceptance"/"flow" &&
            fs::path(loose.outputDirectory)==loose.configDirectory,
            "loose acceptance also isolates its settings");
    loose.acceptance="rc-flow";
    resolveLaunchPaths(loose,false,false,launch/"silic2",home);
    require(loose.mapFile==CrystalMap && !loose.crystalBundle &&
            loose.configDirectory==fs::path("artifacts")/"acceptance"/"rc-flow" &&
            fs::path(loose.outputDirectory)==loose.configDirectory,
            "Crystal-only acceptance uses the correct arena even outside a bundle");
    for (auto mode:{"ascension-flow","ascension-needler","ascension-scatter","ascension-rail","ascension-horde",
                    "ascension-wake","ascension-break","ascension-jump"}) {
        AppOptions route;
        route.acceptance=mode;
        resolveLaunchPaths(route,false,false,launch/"silic2",home);
        require(route.mapFile==CrystalMap && route.configDirectory==fs::path("artifacts")/"acceptance"/mode,
                "Ascension routes load Crystal and keep isolated settings");
    }
    for (auto mode:{"performance","restarts","stress"}) {
        AppOptions probe;
        probe.acceptance=mode;
        resolveLaunchPaths(probe,false,false,launch/"silic2",home);
        require(probe.mapFile==HollowMap && !probe.offscreenBenchmark,
                "unmodified engineering commands keep the previous default");
        probe.ascensionRequested=true;
        resolveLaunchPaths(probe,false,false,launch/"silic2",home);
        require(probe.mapFile==CrystalMap,"Ascension engineering commands target Crystal");
        for (bool ascension:{false,true}) {
            AppOptions bench;
            bench.offscreenBenchmark=true;
            bench.ascensionRequested=ascension;
            bench.acceptance=mode;
            const auto suffix=fs::path("acceptance")/"offscreen"/
                              (ascension ? "ascension-"+bench.acceptance : bench.acceptance);
            resolveLaunchPaths(bench,false,false,launch/"silic2",home);
            require(bench.mapFile==CrystalMap && bench.configDirectory==fs::path("artifacts")/suffix,
                    "hidden timing routes use isolated Crystal evidence");
            bench.mapFile=fs::absolute(CrystalMap).string();
            resolveLaunchPaths(bench,true,true,launch/"silic2",home);
            require(resolveLaunchPaths(bench,false,false,exe,home)==bundle/"Resources" &&
                    bench.mapFile==CrystalMap && bench.configDirectory==support/suffix,
                    "packaged hidden timing routes keep their own evidence");
        }
    }
    for (auto mode:{"","flow","rc-flow","crystal-horde","ascension-flow","ascension-horde","screenshots","performance"}) {
        AppOptions invalid;
        invalid.acceptance=mode;
        invalid.offscreenBenchmark=true;
        bool blocked=false;
        try { resolveLaunchPaths(invalid,invalid.acceptance=="performance",false,launch/"silic2",home); }
        catch (const std::invalid_argument&) { blocked=true; }
        require(blocked,"hidden timing cannot launch normal play, other replays or explicit Hollow");
    }
    for (auto mode:{"ascension-needler","ascension-scatter","ascension-rail"}) {
        AppOptions comparison;
        comparison.acceptance=mode;
        comparison.alternateBuild=true;
        resolveLaunchPaths(comparison,false,false,launch/"silic2",home);
        require(comparison.mapFile==CrystalMap,"comparison changes only upgrades");
    }
    AppOptions invalidComparison;
    invalidComparison.alternateBuild=true;
    for (auto mode:{"","crystal-center","performance","ascension-flow","ascension-horde"}) {
        invalidComparison.acceptance=mode;
        bool blocked=false;
        try { resolveLaunchPaths(invalidComparison,false,false,launch/"silic2",home); }
        catch (const std::invalid_argument&) { blocked=true; }
        require(blocked,"comparison choices must stay within loadout replays");
    }
    AppOptions incompatible;
    incompatible.ascensionRequested=true;
    incompatible.acceptance="crystal-outer";
    bool rejected=false;
    try { resolveLaunchPaths(incompatible,false,false,exe,home); }
    catch (const std::invalid_argument&) { rejected=true; }
    require(rejected,"an old baseline cannot silently change progression rules");
}
