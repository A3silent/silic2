#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include "engine/app.h"
#include "engine/app_ascension_routes.h"
#include "audio/audio_system.h"
#include "engine/camera.h"
#include "engine/map.h"
#include "game/run_controller.h"
#include "player/player.h"
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace silic2 {
namespace {
void vectorField(std::ostream& out, const char* name, glm::vec3 p) {
    out<<",\""<<name<<"\":["<<p.x<<','<<p.y<<','<<p.z<<']';
}
}

void App::updateRiftspine(float dt,glm::vec3 from,const RiftspineView& previous) {
    const auto feet=player->getPosition();
    const auto attempted=riftspine.advance(dt,from,feet,camera->getFront(),
        currentMap->getSpatialWorld().get(),currentMap->getArenaLayout().floorY);
    const auto& v=riftspine.view();
    if (!previous.active && !v.active) return;
    audio->consumeRiftspine(v,previous);
    // Damage points back along the particular arm that reached the player,
    // even when they sprinted far from the centre of the original seam.
    const float actual=attempted>0 ? applyDamage(attempted,DamageSource::RiftspineWake,
        feet-v.travel*5.f) : 0.f;
    const auto& s=runController->stats().snapshot();
    auto event=[&](const char* name,float damage=0.f) {
        const auto& r=v.active ? v : previous;
        riftLog<<std::setprecision(8)<<"{\"event\":\""<<name<<"\",\"seed\":"<<s.seed
               <<",\"run_index\":"<<s.runIndex<<",\"pass\":"<<r.passId<<",\"seconds\":"<<s.runTime
               <<",\"age\":"<<r.age<<",\"mode\":\""<<options.acceptance<<"\",\"damage\":"<<damage
               <<",\"hp\":"<<player->getHp()<<",\"core_hp\":"<<r.coreHp
               <<",\"speed\":"<<r.speed<<",\"height\":"<<r.height<<",\"half_depth\":"<<r.halfDepth
               <<",\"half_width\":"<<r.halfWidth<<",\"gap\":"<<r.gap<<",\"gap_half_width\":"<<r.gapHalfWidth
               <<",\"launch_at\":"<<r.launchAt<<",\"finish_at\":"<<r.finishAt
               <<",\"emerge_at\":"<<r.emergeAt<<",\"dive_at\":"<<r.diveAt
               <<",\"core_hits\":"<<riftspine.stats().coreHits
               <<",\"core_damage\":"<<riftspine.stats().coreDamage;
        vectorField(riftLog,"origin",r.origin);
        vectorField(riftLog,"travel",r.travel);
        vectorField(riftLog,"side",r.side);
        vectorField(riftLog,"front",r.front);
        vectorField(riftLog,"head",r.spine.front());
        vectorField(riftLog,"core",r.core);
        vectorField(riftLog,"feet",feet);
        riftLog<<"}\n";
    };
    if (!v.active) { event("withdraw");return; }
    if (!previous.active) event("warning");
    if (previous.age<v.emergeAt && v.age>=v.emergeAt) event("emerge");
    if (previous.exposed && previous.coreHp>v.coreHp) event("core_hit");
    if (!previous.broken && v.broken) event("interrupted");
    if (!v.broken && previous.age<v.launchAt && v.age>=v.launchAt) event("launch");
    if (previous.age<v.diveAt && v.age>=v.diveAt) event("dive");
    if (previous.wave && v.wave && glm::dot(from-previous.front,v.travel)>=0 &&
        glm::dot(feet-v.front,v.travel)<0) event("crossing");
    if (attempted>0) event("strike",actual);
    else if (previous.wave && !v.wave) event(toString(riftspine.outcome()));
}

// Short first-person comparisons. All three start from the map's own spawn,
// use normal simulation and HP, and play the same opening mouse movement.
void App::updateRiftReplay() {
    auto& r=*ascReplay;
    if (!r.started) {
        const char* burst=std::getenv("SILIC2_RIFT_BURST");
        r.riftBurst=burst && std::string_view(burst)=="1";
        replayTap(GLFW_KEY_ENTER);
        r.started=true;
        return;
    }
    const int frame=r.frame-1; // completed 30 Hz simulation frames
    const auto& s=runController->stats().snapshot();
    const bool shoot=options.acceptance=="ascension-break";
    const bool jump=options.acceptance=="ascension-jump";
    if (frame>=390 || gameState!=GameState::PLAYING) {
        const auto& count=riftspine.stats();
        const auto target=shoot ? RiftOutcome::Interrupted : jump ? RiftOutcome::Jump : RiftOutcome::Strike;
        const float damage=s.damageBySource[size_t(DamageSource::RiftspineWake)];
        const bool pass=gameState==GameState::PLAYING && !player->isDead() && !player->isGodMode() &&
            !riftspine.view().active && count.warnings==1 && count.interruptions==int(shoot) &&
            count.waves==int(!shoot) && riftspine.outcome()==target &&
            damage==(!shoot && !jump ? 8.f : 0.f) && (!shoot || (s.shotsHit && count.coreDamage==4));
        acceptanceLog<<"{\"event\":\"rift_end\",\"passed\":"<<(pass?"true":"false")
            <<",\"seed\":"<<s.seed<<",\"seconds\":"<<s.runTime<<",\"frames\":"<<frame
            <<",\"outcome\":\""<<toString(riftspine.outcome())<<"\",\"hp\":"<<player->getHp()
            <<",\"damage\":"<<damage<<",\"core_hits\":"<<count.coreHits<<",\"core_damage\":"<<count.coreDamage
            <<",\"shots\":"<<s.shotsFired<<",\"hits\":"<<s.shotsHit
            <<",\"burst\":"<<(r.riftBurst?"true":"false")<<"}\n";
        acceptanceFailed|=!pass;
        r.complete=true;
        glfwSetWindowShouldClose(window,GL_TRUE);
        return;
    }
    // The first cutter breaks right before turning in. Follow that sidestep,
    // fire during the brief plant, and return to the original sightline.
    // Fixed mouse samples, independent of enemy state or hit results.
    if (frame==51) processMousePosition(640,360);
    if ((frame>=52 && frame<=78) || (frame>=94 && frame<=112)) {
        const float t=frame<=78 ? (frame-51)/27.f : (112-frame)/18.f;
        const float k=t*t*(3.f-2.f*t);
        processMousePosition(640.+680.*k,360.+84.*k);
    }
    if (frame==79) replayMouse(GLFW_MOUSE_BUTTON_LEFT,true);
    if (frame==89) replayMouse(GLFW_MOUSE_BUTTON_LEFT,false);
    if (shoot) {
        // A fixed 400-pixel swipe. No actor lookup, homing or camera cut.
        if (frame==198) processMousePosition(640,360);
        if (frame>=198 && frame<210) processMousePosition(640.-400.*(frame-197)/12.,360);
        if (frame==211) replayMouse(GLFW_MOUSE_BUTTON_LEFT,true);
        if (frame==219) replayMouse(GLFW_MOUSE_BUTTON_LEFT,false);
    }
    if (jump && frame==279) replayTap(GLFW_KEY_SPACE);
}

void App::captureRiftPose() {
    const auto& replay=*ascReplay;
    const int frame=replay.frame;
    const auto& v=riftspine.view();
    const char* pose=nullptr;
    switch (frame) {
        case 150: pose="rift-tell";break;
        case 181: pose="rift-rise";break;
        case 200: pose="rift-hero";break;
        case 212: pose="rift-crest";break;
        case 237: pose="rift-arc";break;
        case 251: pose=v.broken ? "rift-quiet" : "rift-wave";break;
        case 255: pose="rift-dive";break;
        case 265: pose="rift-reentry";break;
        case 277: if (v.wave) pose="rift-near";break;
        case 288: if (options.acceptance=="ascension-jump") pose="rift-jump";break;
        case 292: if (v.struck) pose="rift-strike";break;
        case 313: pose="rift-tail";break;
        case 369: pose="rift-gone";break;
    }
    if (v.broken && v.breakAge<.12f && crystalPoseCaptures.insert("rift-break").second)
        pose="rift-break";
    if (replay.riftBurst && frame>=120 && frame<390) {
        std::ostringstream name;
        name<<"rift-"<<std::setfill('0')<<std::setw(4)<<frame-120;
        pendingScreenshot=name.str();
    } else if (pose && !options.captureAudioSeconds) pendingScreenshot=pose;
    if (!pose) return;
    acceptanceLog<<"{\"event\":\"rift_pose\",\"pose\":\""<<pose<<"\",\"name\":\""<<pendingScreenshot
        <<"\",\"frame\":"<<frame<<",\"seconds\":"<<runController->stats().snapshot().runTime
        <<",\"age\":"<<v.age<<",\"hp\":"<<player->getHp()<<",\"core_hp\":"<<v.coreHp;
    vectorField(acceptanceLog,"eye",camera->getPosition());
    vectorField(acceptanceLog,"look",camera->getFront());
    vectorField(acceptanceLog,"feet",player->getPosition());
    vectorField(acceptanceLog,"head",v.spine.front());
    vectorField(acceptanceLog,"front",v.front);
    acceptanceLog<<"}\n";
}
} // namespace silic2
