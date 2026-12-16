#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include "engine/app.h"
#include "engine/app_ascension_routes.h"
#include "audio/audio_system.h"
#include "enemy/enemy_manager.h"
#include "enemy/enemy_projectile_system.h"
#include "engine/camera.h"
#include "game/encounter_director.h"
#include "game/run_controller.h"
#include "hud/hud_view_model.h"
#include "player/player.h"
#include "player/weapon.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace silic2 {
namespace {
bool validOffers(const AscensionView& v) {
    const auto& cards=v.offers;
    return cards[0]!=cards[1] && cards[0]!=cards[2] && cards[1]!=cards[2] &&
           std::all_of(cards.begin(),cards.end(),[&](Augment a){
               return v.rules->eligible(v.loadout,v.levels,a);
           });
}

int pickCard(const AscensionView& v,bool alternate) {
    // Choose among the actual offers. The comparison route keeps all the same
    // navigation, aim, trigger and pickup rules, but favors mobility and sustain.
    using A=Augment;
    const auto score=[&](A card) {
        switch (card) {
            case A::Aftershock: return alternate ? 5 : (v.loadout==Loadout::ScatterCannon ? 18 : 14);
            case A::SplitCore: return alternate ? 4 : (v.loadout==Loadout::Needler ? 18 : 13);
            case A::HeavyChamber: return alternate ? 7 : (v.loadout==Loadout::RailLance ? 18 : 12);
            case A::Eclipse: return alternate ? 2 : 16;
            case A::VoidMark: return alternate ? 10 : (v.level(A::SplitCore) ? 17 : 11);
            case A::Ricochet: return alternate ? 3 : 9;
            case A::BloodPickup: return alternate ? 19 : (v.lowHp ? 19 : 8);
            case A::SlideLoader: return alternate ? 17 : 7;
            case A::AirborneCircuit: return alternate ? 15 : 6;
            case A::ColdStart: return alternate ? 13 : 5;
            case A::LastChamber: return alternate ? 9 : (v.lowHp ? 13 : 3);
            default: return 0;
        }
    };
    return int(std::max_element(v.offers.begin(),v.offers.end(),[&](A a,A b) {
        return score(a)<score(b);
    })-v.offers.begin());
}
}

void App::replayHold(int key,bool pressed) {
    keyCallback(window,key,0,pressed ? GLFW_PRESS : GLFW_RELEASE,0);
}

void App::replayMouse(int button,bool pressed) {
    mouseButtonCallback(window,button,pressed ? GLFW_PRESS : GLFW_RELEASE,0);
}

void App::replayTap(int key) {
    keyCallback(window,key,0,GLFW_PRESS,0);
    keyCallback(window,key,0,GLFW_RELEASE,0);
}

void App::replayClickCard(int index) {
    // Probe in logical coordinates so a split layout, Retina framebuffer or
    // resized window all exercise the same hit testing as a physical click.
    int width,height;
    glfwGetWindowSize(window,&width,&height);
    const auto hit=gameState==GameState::READY ? hudLoadoutHit : hudDraftHit;
    glm::vec2 center(0);
    int count=0;
    for (int y=2;y<height;y+=std::max(4,height/80))
        for (int x=2;x<width;x+=std::max(4,width/96))
            if (hit(float(x),float(y),width,height)==index) {
                center+=glm::vec2(x,y);
                ++count;
            }
    if (!count) throw std::runtime_error("No clickable area for Ascension card");
    ascReplay->cursor=center/float(count);
    if (cardAtCursor()!=index) throw std::runtime_error("Card center failed Ascension hit test");
    mouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
    mouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE,0);
    ascReplay->cursor={-1,-1};
}

void App::updateAscensionReplay() {
    auto& r=*ascReplay;
    if (++r.frame>60*360) throw std::runtime_error("Ascension replay did not complete");
    if (options.acceptance=="ascension-flow") updateAscensionFlow();
    else if (isRiftRoute(options.acceptance)) updateRiftReplay();
    else updateAscensionRoute();
}

// Drive normal controls. Only the horde observer has damage protection. No route
// edits a player's location, a target's HP, an offer, or the pickup ledger.
void App::driveAscension() {
    auto& r=*ascReplay;
    const auto& v=ascension.view();
    const auto feet=player->getPosition();
    const auto eye=camera->getPosition();
    const bool observer=options.acceptance=="ascension-horde";
    const float radius=v.loadout==Loadout::RailLance ? 36.f : v.loadout==Loadout::ScatterCannon ? 14.f : 22.f;
    const float angle=std::atan2(feet.x,feet.z)+.24f;
    glm::vec3 waypoint(radius*std::sin(angle),feet.y,radius*std::cos(angle));
    float nearest=24.f;
    for (const auto& shard:v.shards) {
        const float d=glm::distance(shard.landing,feet);
        if (d<nearest && d>.25f && d<shard.ttl*8 && visible(eye,shard.landing+glm::vec3(0,1,0))) {
            waypoint=shard.landing;
            waypoint.y=feet.y;
            nearest=d;
        }
    }
    const auto targetDelta=waypoint-feet;
    const glm::vec3 travel=glm::length(targetDelta)>.05f ? glm::normalize(targetDelta) : glm::vec3(1,0,0);
    const Enemy* target=nullptr;
    const Enemy* observe=nullptr;
    float priority=-1e9f;
    for (const auto& enemy:enemyManager->getEnemies()) {
        if (enemy.isDead()) continue;
        const auto center=enemy.getAABB().getCenter();
        const auto type=enemy.getType();
        const auto phase=enemy.getAttackPhase();
        float score=-glm::distance(eye,center);
        if (type==EnemyType::Spawner) score+=7;
        if (phase==AttackPhase::Windup) score+=3;
        const bool pose=observer && phase==AttackPhase::Windup && enemy.getPhaseProgress()>.25f &&
            !crystalPoseCaptures.count(toString(type));
        if ((!pose && score<=priority) || !visible(eye,center)) continue;
        if (pose) observe=&enemy;
        if (score>priority) { target=&enemy;priority=score; }
    }
    if (observe && pendingScreenshot.empty()) {
        const std::string type=toString(observe->getType());
        pendingScreenshot="asc-"+type+"-windup";
        crystalPoseCaptures.insert(type);
        target=observe;
    }
    camera->setDirection(target ? target->getAABB().getCenter()-eye : travel);
    const auto right=camera->getRight();
    const auto forward=glm::cross(glm::vec3(0,1,0),right);
    const float stride=glm::dot(forward,travel), strafe=glm::dot(right,travel);
    replayHold(GLFW_KEY_W,stride>.35f);
    replayHold(GLFW_KEY_S,stride<-.35f);
    replayHold(GLFW_KEY_D,strafe>.35f);
    replayHold(GLFW_KEY_A,strafe<-.35f);
    replayHold(GLFW_KEY_LEFT_SHIFT,!observer || v.elapsed<50);
    if (player->isOnGround() && nearest<6.f && v.elapsed>=r.nextSlide && player->isSprinting()) {
        replayTap(GLFW_KEY_LEFT_CONTROL);
        r.nextSlide=v.elapsed+3.f;
    } else if (v.airJump && !player->isOnGround()) replayTap(GLFW_KEY_SPACE);
    else if (v.level(Augment::AirborneCircuit) && player->isOnGround() && v.elapsed>=r.nextRoll) {
        replayTap(GLFW_KEY_SPACE);
        r.nextRoll=v.elapsed+3.f;
    } else if (!observer && v.elapsed>=r.nextRoll && priority>-3) {
        replayTap(GLFW_KEY_C);
        r.nextRoll=v.elapsed+3.f;
    }

    // The observer lets the later formations complete their windups and attacks.
    const bool attack=target && (!observer || v.elapsed<55 || std::fmod(v.elapsed,8.f)<1.2f);
    replayMouse(GLFW_MOUSE_BUTTON_LEFT,attack && v.heat<.91f);
    replayMouse(GLFW_MOUSE_BUTTON_RIGHT,attack && v.loadout==Loadout::RailLance && priority<-12);
    if (attack && !v.specialWindup && v.specialCooldown<=0 && v.charge>=v.rules->emitter(v.loadout).cost &&
        v.elapsed>=r.nextAbility) {
        replayTap(GLFW_KEY_F);
        r.nextAbility=v.elapsed+1.f;
    }
}

// Trigger at most one readback per pose per replay. Only use events emitted
// during this update. No camera cuts or simulated casts are needed for FX shots.
void App::captureAscensionPose() {
    auto& r=*ascReplay;
    const auto& v=ascension.view();
    if (v.eclipse && r.eclipseSince<0) r.eclipseSince=v.elapsed;
    if (!v.eclipse) r.eclipseSince=-1;
    if (!pendingScreenshot.empty()) return;
    auto capture=[&](const std::string& name) {
        if (!crystalPoseCaptures.insert(name).second) return false;
        pendingScreenshot=name;
        acceptanceLog<<"{\"event\":\"ascension_pose\",\"name\":\""<<name<<"\",\"seconds\":"<<v.elapsed
                     <<",\"frame\":"<<r.frame<<",\"run\":"<<runController->state().runIndex<<"}\n";
        return true;
    };
    if (v.eclipse && v.elapsed-r.eclipseSince>=2.f && capture("asc-eclipse-active")) return;
    const auto eye=camera->getPosition();
    auto inFront=[&](const glm::vec3& pos,float maxDistance) {
        const auto delta=pos-eye;
        const float distance=glm::length(delta);
        return distance>1.6f && distance<maxDistance && glm::dot(camera->getFront(),delta)>.86f*distance;
    };
    for (const auto& cue:v.cues) {
        using K=AscensionCueKind;
        switch (cue.kind) {
            case K::Bounce: case K::Split: case K::Shock: case K::Mark: case K::Pull:
                if (!inFront(cue.position,28.f)) continue;
                break;
            case K::Special: case K::Pickup: case K::SlidePickup: case K::Heal: case K::AirJump:
            case K::EclipseIn: case K::EclipseOut: case K::Reload: case K::Last:
                break;
            case K::Warning:
                if (capture("asc-heat")) return;
                continue;
            case K::Burn:
                if (capture("asc-burn")) return;
                continue;
            default: continue;
        }
        if (capture(std::string("asc-")+toString(cue.kind))) {
            if (cue.kind==K::Pickup) r.pickupFollow=v.elapsed+.16f;
            if (cue.kind==K::SlidePickup) r.slideFollow=v.elapsed+.16f;
            return;
        }
    }
    if (v.windup>.7f && capture("asc-windup")) return;
    if (!crystalPoseCaptures.count("asc-shards")) {
        for (const auto& shard:v.shards) {
            if (inFront(shard.position,12.f) && visible(eye,shard.position) && capture("asc-shards")) {
                r.shardsFollow=v.elapsed+.25f;
                return;
            }
        }
    }
    // Secondary shots never supersede a first-frame event or move the camera.
    auto follow=[&](float& when,const char* name) {
        if (when<0 || v.elapsed<when) return false;
        when=-1;
        return capture(name);
    };
    if (follow(r.pickupFollow,"asc-pickup-follow")) return;
    if (follow(r.slideFollow,"asc-slide_pickup-follow")) return;
    if (follow(r.shardsFollow,"asc-shards-follow")) return;

    // Observe the normal movement and aim. Only retain a pose with a visible
    // stretch of the animal, and let every existing action shot go first.
    const auto& pass=riftspine.view();
    if (options.acceptance!="ascension-needler" || !pass.active ||
        pass.age<pass.emergeAt+.8f || pass.age>pass.diveAt+1.f) return;
    const bool opening=pass.passId==1;
    const char* name=opening ? "asc-rift-crossing" : "asc-rift-combat";
    if (crystalPoseCaptures.count(name) || (!opening && !ascensionInput.primary)) return;
    const float aspect=float(options.width)/options.height;
    const auto vp=camera->getProjectionMatrix(aspect,aim.fov(player->getCurrentFov()))*camera->getViewMatrix();
    int seen=0;
    for (size_t i=0;i<pass.spine.size();i+=3) {
        const auto p=pass.spine[i];
        if (p.y<pass.origin.y+1.f) continue;
        const auto q=vp*glm::vec4(p,1);
        if (q.w>0 && std::abs(q.x)<q.w && std::abs(q.y)<q.w && visible(eye,p) && ++seen>=5) {
            capture(name);
            return;
        }
    }
}

void App::updateAscensionRoute() {
    auto& r=*ascReplay;
    const auto& v=ascension.view();
    const auto& s=runController->stats().snapshot();
    const bool observer=options.acceptance=="ascension-horde";
    if (!r.started) {
        const int index=options.acceptance=="ascension-rail" ? 2 : options.acceptance=="ascension-scatter" ? 1 : 0;
        replayTap(GLFW_KEY_1+index);
        replayTap(GLFW_KEY_ENTER);
        r.started=true;
        pendingScreenshot="asc-start";
        return;
    }
    if (gameState==GameState::PAUSED && v.drafting) {
        if (!validOffers(v)) throw std::runtime_error("Invalid Ascension offer");
        if (++r.draftFrames==1) pendingScreenshot="asc-draft-"+std::to_string(v.picks+1);
        if (r.draftFrames>=10) {
            replayTap(GLFW_KEY_1+pickCard(v,options.alternateBuild));
            r.draftFrames=0;
        }
        return;
    }
    const bool dead=gameState==GameState::PLAYER_DEAD;
    if (!dead && gameState!=GameState::PLAYING) throw std::runtime_error("Unexpected Ascension state");
    crystalPeakLive=std::max(crystalPeakLive,enemyManager->getLiveCount());
    sampleCrystalPressure(observer);
    const bool survived=!dead && s.runTime>=(observer?240.f:210.f) && player->getHp()>0;
    if (dead || survived) {
        const bool naturalDeath=dead && player->isDead() && s.fatalSource!=DamageSource::Unknown;
        const auto& a=v.stats;
        int live=0;
        for (const auto& shard:v.shards) live+=shard.count;
        const bool balanced=a.dropped==a.collected+a.expired+live && a.shots==s.shotsFired &&
            a.hits==s.shotsHit && a.kills==s.kills && std::abs(a.healed-s.healingReceived)<.01f;
        bool observedAll=true;
        for (auto type:{EnemyType::ForkHound,EnemyType::VeilRay,EnemyType::HangingCenser,
                        EnemyType::Spawner,EnemyType::Anchor,EnemyType::Harrier,EnemyType::Hatchling})
            observedAll &= r.windups[static_cast<size_t>(type)]>0;
        const bool passed=balanced && a.hits>0 && a.kills>0 && a.specials>0 && v.picks>0 && a.collected>0 &&
            s.distanceTravelled>50 && (observer ? survived && observedAll : survived || naturalDeath);
        acceptanceLog<<"{\"event\":\"ascension_route_end\",\"passed\":"<<(passed?"true":"false")
                     <<",\"observer\":"<<(observer?"true":"false")<<",\"natural_death\":"<<(naturalDeath?"true":"false")
                     <<",\"survived_window\":"<<(survived?"true":"false")<<",\"seconds\":"<<s.runTime
                     <<",\"alternate_build\":"<<(options.alternateBuild?"true":"false")<<",\"seed\":"<<s.seed
                     <<",\"loadout\":\""<<toString(v.loadout)<<"\",\"kills\":"<<s.kills<<",\"shots\":"<<s.shotsFired
                     <<",\"damage\":"<<s.damageTaken<<",\"distance\":"<<s.distanceTravelled
                     <<",\"specials\":"<<a.specials<<",\"picks\":"<<v.picks<<",\"collected\":"<<a.collected
                     <<",\"peak_living\":"<<crystalPeakLive<<",\"fatal_source\":\""<<toString(s.fatalSource)
                     <<"\",\"balanced\":"<<(balanced?"true":"false")<<",\"windups\":{";
        for (int i=int(EnemyType::ForkHound);i<int(EnemyType::Count);++i)
            acceptanceLog<<(i==int(EnemyType::ForkHound)?"":",")<<'"'<<toString(EnemyType(i))<<"\":"<<r.windups[i];
        acceptanceLog<<"}}\n";
        pendingScreenshot=dead?"asc-result":"asc-window";
        acceptanceFailed|=!passed;
        r.complete=true;
        glfwSetWindowShouldClose(window,GL_TRUE);
        return;
    }
    if (v.pending>0) {
        // A selection consumes the currently held trigger until a fresh press.
        // Release it before entering the draft, like a player reaching for E.
        replayMouse(GLFW_MOUSE_BUTTON_LEFT,false);
        replayMouse(GLFW_MOUSE_BUTTON_RIGHT,false);
        replayHold(GLFW_KEY_LEFT_SHIFT,false);
        replayTap(GLFW_KEY_E);
    }
    else {
        if (s.runTime>=2 && crystalPoseCaptures.insert("asc-combat").second) pendingScreenshot="asc-combat";
        if (s.runTime>=60 && crystalPoseCaptures.insert("asc-pressure").second) pendingScreenshot="asc-pressure";
        if (s.runTime>=180 && crystalPoseCaptures.insert("asc-late").second) pendingScreenshot="asc-late";
        driveAscension();
    }
}

void App::updateAscensionFlow() {
    using Step=AscensionReplay::Step;
    auto& r=*ascReplay;
    const auto& v=ascension.view();
    const auto& s=runController->stats().snapshot();
    const auto& run=runController->state();
    const int age=r.frame-r.entered;
    const bool playing=gameState==GameState::PLAYING;
    const bool draft=gameState==GameState::PAUSED && v.drafting;
    const bool dead=gameState==GameState::PLAYER_DEAD;
    auto go=[&](Step step){r.step=step;r.entered=r.frame;};
    auto check=[&](const char* name,bool ok) {
        acceptanceLog<<"{\"event\":\"ascension_flow_check\",\"check\":\""<<name<<"\",\"passed\":"<<(ok?"true":"false")
                     <<",\"seconds\":"<<s.runTime<<",\"frame\":"<<r.frame<<",\"run\":"<<run.runIndex
                     <<",\"seed\":"<<selectedSeed<<",\"loadout\":\""<<toString(selectedLoadout)<<"\"}\n";
        if (!ok) throw std::runtime_error(std::string("Ascension flow check failed: ")+name);
    };
    auto cleanStart=[&](unsigned index) {
        return playing && run.active && run.runIndex==index && run.seed==selectedSeed &&
               v.loadout==Loadout::Needler && cleanAscension() && s.runTime<.05f && s.shotsFired==0 &&
               s.kills==0 && s.damageTaken==0 && s.fatalSource==DamageSource::Unknown &&
               enemyManager->getLiveCount()==0 && hostileProjectiles->size()==0 &&
               weapon->getActiveBulletCount()==0 && player->getHp()==player->getMaxHp();
    };
    auto freeze=[&] {
        r.frozenSeconds=s.runTime;
        r.frozenProgress=v.elapsed;
        r.frozenShots=s.shotsFired;
        r.frozenEnemies=int(enemyManager->getLiveCount());
        r.frozenHp=player->getHp();
        r.frozenFeet=player->getPosition();
        r.frozenAudio=audio->diagnostics().renderedFrames;
        r.frozenTtl=v.shards.empty() ? 0.f : v.shards.front().ttl;
    };
    auto frozen=[&] {
        return gameState==GameState::PAUSED && s.runTime==r.frozenSeconds && v.elapsed==r.frozenProgress &&
               s.shotsFired==r.frozenShots && int(enemyManager->getLiveCount())==r.frozenEnemies &&
               player->getHp()==r.frozenHp && player->getPosition()==r.frozenFeet &&
               audio->diagnostics().renderedFrames==r.frozenAudio &&
               (v.shards.empty() ? 0.f : v.shards.front().ttl)==r.frozenTtl;
    };
    auto mouse=[&](int action){mouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,action,0);};
    switch (r.step) {
        case Step::Ready:
            if (age==1) {
                check("default_ascension",gameState==GameState::READY && selectableMode && ascensionMode &&
                      !run.active && run.runIndex==0 && selectedSeed==options.seed &&
                      v.loadout==Loadout::Needler && cleanAscension());
                pendingScreenshot="asc-ready";
            }
            if (age>=12) {
                replayTap(GLFW_KEY_2);go(Step::Scatter);
                pendingScreenshot="asc-ready-scatter";
            }
            break;
        case Step::Scatter:
            check("loadout_scatter",v.loadout==Loadout::ScatterCannon && cleanAscension());
            replayTap(GLFW_KEY_3);go(Step::Rail);pendingScreenshot="asc-ready-rail";
            break;
        case Step::Rail:
            check("loadout_rail",v.loadout==Loadout::RailLance && cleanAscension());
            replayTap(GLFW_KEY_1);go(Step::Needler);
            break;
        case Step::Needler:
            check("loadout_needler",v.loadout==Loadout::Needler && cleanAscension());
            replayTap(GLFW_KEY_TAB);go(Step::Endless);
            pendingScreenshot="asc-ready-endless";
            break;
        case Step::Endless:
            check("tab_endless",!ascensionMode && !v.rules && !run.active && run.runIndex==0);
            replayTap(GLFW_KEY_TAB);go(Step::Ascension);
            break;
        case Step::Ascension:
            check("tab_ascension",ascensionMode && cleanAscension() && run.runIndex==0);
            replayTap(GLFW_KEY_ENTER);replayTap(GLFW_KEY_E);go(Step::Start);
            pendingScreenshot="asc-start";
            break;
        case Step::Start:
            check("enter_without_unearned_draft",cleanStart(1) && run.seed==options.seed);
            go(Step::Earn);
            break;
        case Step::Earn:
        case Step::Reearn:
            if (!playing || s.runTime>45) check("earned_draft_in_time",false);
            if (v.pending && s.kills && v.stats.specials && v.stats.collected) {
                check("earned_by_play",s.shotsFired>0 && s.shotsHit>0 && v.xp>0 && s.distanceTravelled>0);
                mouse(GLFW_PRESS);
                replayTap(GLFW_KEY_E);
                // Both the press and this queued choice belong to combat.
                replayTap(GLFW_KEY_3);
                go(r.step==Step::Earn ? Step::Open : Step::Keyboard);
                pendingScreenshot=r.step==Step::Open ? "asc-offers" : "asc-offers-retry";
            } else {
                driveAscension();
                if (s.runTime>2 && crystalPoseCaptures.insert("asc-combat").second)
                    pendingScreenshot="asc-combat";
            }
            break;
        case Step::Open:
            if (age==1) {
                check("e_pauses_with_three_offers",draft && !v.picks && v.pending>0 && validOffers(v) &&
                      glfwGetInputMode(window,GLFW_CURSOR)==GLFW_CURSOR_NORMAL);
                r.first=v.offers;
                freeze();
            }
            if (age>=15) {
                check("draft_freezes_combat",frozen() && v.offers==r.first);
                replayTap(GLFW_KEY_R);replayTap(GLFW_KEY_1);
                pendingScreenshot="asc-reroll";go(Step::Redraw);
            }
            break;
        case Step::Redraw:
            check("reroll_replaces_three",draft && !v.rerolls && v.stats.rerolls==1 && validOffers(v) &&
                  std::none_of(v.offers.begin(),v.offers.end(),[&](Augment card){
                      return std::find(r.first.begin(),r.first.end(),card)!=r.first.end();
                  }));
            r.redrawn=v.offers;
            replayTap(GLFW_KEY_R);go(Step::Exhausted);
            break;
        case Step::Exhausted:
            check("second_reroll_blocked",draft && v.offers==r.redrawn && v.stats.rerolls==1);
            focusCallback(window,0);replayTap(GLFW_KEY_1);mouse(GLFW_PRESS);
            pendingScreenshot="asc-unfocused";go(Step::LostFocus);
            break;
        case Step::LostFocus:
            if (age>=15) {
                check("unfocused_draft_frozen",!focused && draft && frozen() && v.offers==r.redrawn);
                focusCallback(window,1);
                replayClickCard(0);replayTap(GLFW_KEY_1);
                go(Step::Refocus);
            }
            break;
        case Step::Refocus:
            check("refocus_click_ignored",focused && draft && frozen() && v.offers==r.redrawn && !v.picks);
            replayTap(GLFW_KEY_ESCAPE);go(Step::Bank);pendingScreenshot="asc-banked";
            break;
        case Step::Bank:
            check("escape_banks",playing && !v.drafting && !v.picks && v.pending>0 &&
                  s.shotsFired==r.frozenShots && v.offers==r.redrawn);
            replayTap(GLFW_KEY_E);go(Step::Reopen);pendingScreenshot="asc-offers-return";
            break;
        case Step::Reopen:
            check("reopen_same_offers",draft && validOffers(v) && v.offers==r.redrawn);
            replayClickCard(1);mouse(GLFW_PRESS);
            go(Step::Click);pendingScreenshot="asc-picked";
            break;
        case Step::Click:
            if (age==1) check("mouse_picks_once",playing && !v.drafting && v.picks==1 &&
                             v.stats.choices[0]==r.redrawn[1] && v.level(r.redrawn[1])==1);
            if (age>=8) {
                check("selection_does_not_fire",s.shotsFired==r.frozenShots);
                mouse(GLFW_RELEASE);replayTap(GLFW_KEY_ESCAPE);go(Step::Pause);pendingScreenshot="asc-paused";
            }
            break;
        case Step::Pause:
            if (age==1) { check("pause_outside_draft",gameState==GameState::PAUSED && !v.drafting);freeze(); }
            if (age>=15) {
                check("pause_after_pick_frozen",frozen());
                replayTap(GLFW_KEY_ESCAPE);go(Step::Resume);
            }
            break;
        case Step::Resume:
            check("resume_keeps_pick",playing && v.picks==1 && v.elapsed>r.frozenProgress);
            go(Step::Die);
            break;
        case Step::Die:
            if (dead) {
                check("natural_death",player->isDead() && s.damageTaken>0 && s.fatalSource!=DamageSource::Unknown);
                pendingScreenshot="asc-dead";
                keyCallback(window,GLFW_KEY_R,0,GLFW_PRESS,0);mouse(GLFW_PRESS);
                go(Step::Locked);
            } else if (player->getHp()<=30 && crystalPoseCaptures.insert("asc-low-hp").second)
                pendingScreenshot="asc-low-hp";
            break;
        case Step::Locked:
            if (age>=72) {
                check("held_retry_blocked",dead && stateTimer>=1 && run.runIndex==1);
                keyCallback(window,GLFW_KEY_R,0,GLFW_RELEASE,0);mouse(GLFW_RELEASE);
                replayTap(GLFW_KEY_R);go(Step::Retry);pendingScreenshot="asc-retry";
            }
            break;
        case Step::Retry:
            check("retry_clean_same_seed",cleanStart(2) && run.seed==options.seed);
            go(Step::Reearn);
            break;
        case Step::Keyboard:
            check("retry_repeats_offers",draft && v.offers==r.first && v.rerolls==1);
            mouse(GLFW_RELEASE);
            if (options.seed==42) {
                // In the canonical run, the second copy of this redraw offers
                // Redline in slot 1. Other seeds can deal an entirely different hand.
                replayTap(GLFW_KEY_R);go(Step::RetryRedraw);
            } else {
                replayTap(GLFW_KEY_2);replayTap(GLFW_KEY_3);go(Step::Picked);
            }
            break;
        case Step::RetryRedraw:
            check("retry_repeats_reroll",draft && v.offers==r.redrawn && !v.rerolls &&
                  v.offers[0]==Augment::Redline && v.stats.rerolls==1);
            replayTap(GLFW_KEY_1);replayTap(GLFW_KEY_3);go(Step::Picked);
            break;
        case Step::Picked:
            check("keyboard_picks_once",playing && v.picks==1 &&
                  v.stats.choices[0]==(options.seed==42 ? Augment::Redline : r.first[1]));
            focusCallback(window,0);focusCallback(window,1);
            go(Step::RefocusCombat);
            break;
        case Step::RefocusCombat:
            check("focus_loss_in_combat_pauses",gameState==GameState::PAUSED && !v.drafting);
            replayTap(GLFW_KEY_ESCAPE);
            go(options.seed==42 ? Step::HoldFire : Step::DieAgain);
            break;
        case Step::HoldFire:
            r.heldSince=s.runTime;
            r.shotsBeforeHeat=s.shotsFired;
            mouse(GLFW_PRESS);go(Step::Overheat);
            break;
        case Step::Overheat:
            if (v.overheated || !playing || s.runTime-r.heldSince>v.rules->heatTime+.05f) {
                r.warnedAt=s.runTime;
                check("redline_warning",playing && v.overheated && v.heat==1 && v.stats.selfDamage==0 &&
                      s.shotsFired>r.shotsBeforeHeat && std::abs(r.warnedAt-r.heldSince-v.rules->heatTime)<=.02f);
                go(Step::Burn);
            }
            r.hpBeforeBurn=player->getHp();
            break;
        case Step::Burn:
            if (v.stats.selfDamage>0 || !playing || s.runTime-r.warnedAt>v.rules->warningTime+.05f) {
                r.burnedAt=s.runTime;
                r.shotsAtBurn=s.shotsFired;
                check("redline_burn",playing && v.overheated &&
                      std::abs(r.burnedAt-r.warnedAt-v.rules->warningTime)<=.02f &&
                      v.stats.selfDamage==v.rules->burnDamage &&
                      s.damageBySource[static_cast<size_t>(DamageSource::SelfDamage)]==v.stats.selfDamage &&
                      r.hpBeforeBurn-player->getHp()>=v.stats.selfDamage-.001f);
                mouse(GLFW_RELEASE);go(Step::Cool);
            }
            r.hpBeforeBurn=player->getHp();
            break;
        case Step::Cool:
            if (!playing || s.runTime-r.burnedAt>=v.rules->heatTime*.5f+.05f) {
                const bool stopped=playing && !v.overheated && v.heat==0 && v.stats.selfDamage==v.rules->burnDamage &&
                    r.shotsAtBurn==s.shotsFired;
                acceptanceLog<<"{\"event\":\"ascension_redline\",\"run\":"<<run.runIndex<<",\"seed\":"<<run.seed
                             <<",\"seconds\":"<<s.runTime<<",\"started\":"<<r.heldSince
                             <<",\"warning_after\":"<<r.warnedAt-r.heldSince
                             <<",\"burn_after\":"<<r.burnedAt-r.heldSince<<",\"released_for\":"<<s.runTime-r.burnedAt
                             <<",\"self_damage\":"<<v.stats.selfDamage<<",\"heat\":"<<v.heat
                             <<",\"passed\":"<<(stopped?"true":"false")<<"}\n";
                check("redline_release",stopped);
                go(Step::DieAgain);
            }
            break;
        case Step::DieAgain:
            if (dead && stateTimer>=1.1f) {
                r.previousSeed=run.seed;
                replayTap(GLFW_KEY_N);go(Step::NewSeed);
            }
            break;
        case Step::NewSeed:
            check("result_new_seed",cleanStart(3) && run.seed!=r.previousSeed);
            r.previousSeed=run.seed;
            go(Step::DieForClick);
            break;
        case Step::DieForClick:
            if (dead && stateTimer>=1.1f) {
                mouse(GLFW_PRESS);mouse(GLFW_RELEASE);
                go(Step::ClickRetry);
            }
            break;
        case Step::ClickRetry:
            check("fresh_click_retry",cleanStart(4) && run.seed==r.previousSeed);
            replayTap(GLFW_KEY_ESCAPE);go(Step::PauseMenu);
            break;
        case Step::PauseMenu:
            check("pause_before_menu",gameState==GameState::PAUSED);
            replayTap(GLFW_KEY_M);go(Step::Menu);pendingScreenshot="asc-menu";
            break;
        case Step::Menu:
            check("m_resets_to_title",gameState==GameState::READY && cleanAscension() &&
                  !run.active && run.runIndex==4 && selectedSeed==r.previousSeed);
            replayTap(GLFW_KEY_N);go(Step::ReadySeed);
            break;
        case Step::ReadySeed:
            check("ready_new_seed_without_run",gameState==GameState::READY && selectedSeed!=r.previousSeed &&
                  run.runIndex==4 && !run.active && cleanAscension());
            replayClickCard(2);go(Step::Exit);
            break;
        case Step::Exit:
            check("mouse_loadout",gameState==GameState::READY && v.loadout==Loadout::RailLance && run.runIndex==4);
            replayTap(GLFW_KEY_ESCAPE);
            r.complete=true;
            break;
    }
}
} // namespace silic2
