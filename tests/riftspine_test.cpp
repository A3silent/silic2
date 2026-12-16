#include "engine/app_options.h"
#include "engine/camera.h"
#include "engine/map.h"
#include "enemy/enemy_manager.h"
#include "game/ascension.h"
#include "game/riftspine.h"
#include "game/run_stats.h"
#include "player/player.h"
#include "player/weapon.h"
#include "test_support.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <vector>

using namespace silic2;
using silic2::test::require;
using silic2::test::requireNear;

namespace {
using V=glm::vec3;
constexpr V Start{0,0,60}, Ahead{0,0,-1}, Eye{0,1.6f,0};

float tick(Riftspine& r,const Map& map,float dt,V before=Start,V after=Start,V look=Ahead) {
    return r.advance(dt,before,after,look,map.getSpatialWorld().get(),map.getArenaLayout().floorY);
}

void firstPass(const Map& map,int hz,RiftOutcome answer) {
    Riftspine r;
    r.reset(42);
    Player player;
    player.respawn(map.getPlayerStart()->position);
    Camera camera(player.getEyePosition());
    const auto world=map.getSpatialWorld();
    RiftspineView locked;
    int contacts=0;
    bool jump=false, sawArch=false, emerged=false, dived=false;
    double time=0;
    const float steps[]={.05f,.004f,.027f,.011f,.022f};
    for (int i=0; time<13; ++i) {
        const float dt=hz ? 1.f/hz : steps[i%5];
        PlayerInput keys;
        if (answer==RiftOutcome::Jump && !jump && time>=9.3) keys.jump=jump=true;
        if (answer==RiftOutcome::Gap) keys.right=time>=5 && time<6.2;
        if (answer==RiftOutcome::Flank) keys.right=time>=4.8 && time<9.2;
        if (answer==RiftOutcome::Clear) keys.backward=time>=5 && time<8.5;
        const auto before=player.getPosition();
        player.processInput(keys,&camera,dt);
        player.update(dt,&map);
        time+=dt;
        const auto feet=player.getPosition();
        const float damage=tick(r,map,dt,before,feet);
        const auto& v=r.view();
        if (damage>0) {
            ++contacts;
            require(time>9.61 && time<9.68 && damage==8 && v.struck && !v.wave,
                    "one eight-HP contact at the leading edge, never the fossil");
        }
        if (!v.active) continue;
        if (!locked.active) {
            locked=v;
            require(time>=4.5 && time<4.56 && v.warning && v.exposed && !v.wave &&
                    !world->raycast(Start+Eye,v.core).hit,"clear opening warning and grounded exposed target");
            require(std::abs(v.core.x)>v.coreRadius && v.core.y>v.coreRadius,
                    "the player has to deliberately aim for a visible core");
            require(v.front==v.origin && v.emerge.y==0 && v.dive.y==0 && v.launchAt>3,
                    "stationary seam leaves time to read both endpoints");
        }
        require(v.origin==locked.origin && v.side==locked.side && v.travel==locked.travel &&
                v.gap==locked.gap && v.core==locked.core,"no movement, aim or jump retargets a warning");
        if (v.warning) require(!v.wave && v.front==v.origin && v.exposed,"standing warning only");
        if (v.wave) require(!v.warning && !v.exposed && v.age>=v.launchAt,"release closes the core");
        if (!emerged && v.spine.front().y>0) {
            require(time>=5.59 && time<5.66,"opening emergence time");
            emerged=true;
        }
        if (emerged && !dived && v.spine.front().y<0) {
            require(time>=8.59 && time<8.66 && v.spine.back().y<0,"plunge with a continuous arch");
            dived=true;
        }
        if (!sawArch && v.age>=v.diveAt-.02f) {
            int visible=0;
            for (size_t i=1;i<v.spine.size();++i) {
                const V p=v.spine[i];
                requireNear(glm::distance(p,v.spine[i-1]),1,.016f,"uniform arclength, including below ground");
                if (p.y<=0) continue;
                const auto delta=p-Start-Eye;
                const float h=-delta.z*std::tan(glm::radians(22.5f));
                if (std::abs(delta.y)<h && std::abs(delta.x)<h*16/9 &&
                    !world->raycast(Start+Eye,p).hit) ++visible;
            }
            require(visible>=46,"full opening arch fits the normal horizontal camera in front of the spire");
            sawArch=true;
        }
    }
    require(locked.active && emerged && dived && sawArch && !r.view().active && r.outcome()==answer,
            std::string("opening response: ")+toString(answer));
    require(contacts==int(answer==RiftOutcome::Strike) && r.stats().warnings==1 &&
            r.stats().waves==1 && r.stats().strikes==contacts,"one wake per pass");
}

void weaponResponse(const Map& map,Loadout loadout,int hz) {
    Riftspine r;
    r.reset(42);
    Ascension run;
    run.reset(42,loadout);
    Weapon weapon;
    EnemyManager enemies;
    Camera eye(Start+Eye);
    int shots=0,hits=0;
    const float dt=1.f/hz;
    for (int frame=0;frame<12*hz;++frame) {
        const float t=frame*dt;
        AscensionInput controls;
        controls.feet=Start;
        if (r.view().exposed && t>6.7f) eye.setDirection(r.view().core-eye.getPosition());
        controls.primary=t>7 && r.view().exposed;
        const auto result=weapon.updateAscension(dt,&map,&enemies,run,eye,controls,&r);
        shots+=result.shots;
        hits+=result.hits;
        require(tick(r,map,dt)==0,"an interrupted pass never hits, even under the falling tail");
        if (r.view().broken) {
            require(!r.view().wave && !r.view().warning && !r.view().exposed && r.hitCore(1)==0,
                    "shattered core cannot absorb more pellets or emit a front");
        }
    }
    const auto& a=run.view();
    require(shots>=hits && hits>0 && hits==a.stats.hits && a.stats.shots==shots &&
            a.stats.kills==0 && a.xp==0 && a.shards.empty(),"real salvo accuracy, no kill, XP or loot");
    require(r.stats().interruptions==1 && r.stats().waves==0 && r.stats().coreDamage==4 &&
            r.outcome()==RiftOutcome::Interrupted,"all three direct firing paths sever the core");
}

void wallsAndPriority(const Map& map) {
    // Place a real player sightline on the opposite side of the central spire
    // after the path locks. Shooting a wall or a nearer body must not hit a core.
    for (int trial=0;trial<4;++trial) {
        Riftspine r;
        r.reset(42);
        tick(r,map,5);
        const auto target=r.view().core;
        const V from=trial==0 ? V(0,1.6f,-36) : Start+Eye;
        Ascension run;
        run.reset(42,Loadout::Needler);
        Weapon weapon;
        EnemyManager enemies;
        Camera eye(from);
        eye.setDirection(target-from);
        const V along=eye.getFront();
        if (trial==0) require(map.getSpatialWorld()->raycast(from,target).hit,"test actually crosses spire");
        if (trial==1 || trial==2) {
            V p=target+along*(trial==1 ? -4.f : 4.f);
            p.y=.01f;
            require(enemies.spawn(EnemyType::Chaser,p),"test body in front of or behind core");
        }
        if (trial==3) eye.setDirection(Ahead);
        for (int i=0;i<60;++i) {
            AscensionInput controls;
            controls.feet=from-Eye;
            controls.primary=i==0;
            controls.aimed=true;
            weapon.updateAscension(.01f,&map,&enemies,run,eye,controls,&r);
            tick(r,map,.01f);
        }
        require(run.view().stats.shots==1,"one direct shot");
        require(r.stats().coreDamage==int(trial==2),"nearest wall, enemy, core or ordinary miss in sweep order");
        if (trial==1 || trial==2) require(enemies.getEnemies().front().getHp()==(trial==1 ? 5 : 6),
                                         "a non-piercing shot cannot credit both impacts");
    }
}

void edgesAndReset(const Map& map) {
    Riftspine r;
    r.reset(42);
    tick(r,map,5.f);
    const auto locked=r.view();
    require(locked.exposed && locked.age==.5f,"start relative to simulation clock");
    const V a=locked.core+locked.travel*4.f, b=locked.core-locked.travel*4.f;
    requireNear(r.coreFraction(a,b,0,.01f),.35f,.0001f,"swept direct core intersection");
    require(r.coreFraction(a,b,3.05f,.01f)>1,"a late projectile cannot retroactively cancel the wake");
    for (float dt:{0.f,-1.f,std::numeric_limits<float>::quiet_NaN()}) {
        tick(r,map,dt);
        require(r.view().age==locked.age && r.view().spine==locked.spine,
                "stopped and invalid time cannot move a warning");
    }
    tick(r,map,4.6f);
    require(r.view().wave && !r.view().exposed && r.hitCore(4)==0,"no shooting through the release");
    require(tick(r,map,.05f,Start,Start+V(0,0,-5))==8 && tick(r,map,.05f)==0,
            "a fast displacement cannot tunnel, or double-hit");
    r.reset(42);
    require(!r.view().active && !r.stats().warnings && r.outcome()==RiftOutcome::None,
            "reset drops all visual, damage and schedule state");
    tick(r,map,5.f);
    require(r.view().spine==locked.spine && r.view().origin==locked.origin && r.view().exposed,
            "same-seed retry reproduces the opening");
    require(r.hitCore(2)==2 && r.view().hitFlash>0 && r.view().coreHp==2,"visible partial damage");
    r.reset(42);
    require(!r.stats().coreHits && !r.stats().coreDamage && !r.view().hitFlash,"reset clears a half-hit core");
}

void approachCover(const Map& map) {
    constexpr float dt=1.f/60;
    for (bool sprint:{false,true}) {
        Player player;
        player.respawn(map.getPlayerStart()->position);
        Camera camera(player.getEyePosition());
        Riftspine r;
        r.reset(42);
        int visibleHead=0, visibleCore=0;
        for (int frame=1;frame<=9*60;++frame) {
            const auto from=player.getPosition();
            PlayerInput keys;
            keys.forward=true;
            keys.sprint=sprint;
            player.processInput(keys,&camera,dt);
            player.update(dt,&map);
            camera.setPosition(player.getEyePosition()+player.getCameraOffset());
            tick(r,map,dt,from,player.getPosition(),camera.getFront());
            const auto& v=r.view();
            if (sprint) {
                require(!v.active && !r.stats().warnings,"sprint into tower defers the first seam");
                continue;
            }
            if (!v.active) continue;
            const auto vp=camera.getProjectionMatrix(16.f/9.f,45.f)*camera.getViewMatrix();
            const auto visible=[&](V p) {
                const auto q=vp*glm::vec4(p,1);
                return p.y>0 && q.w>0 && std::abs(q.x)<q.w && std::abs(q.y)<q.w &&
                       !map.getSpatialWorld()->raycast(camera.getPosition(),p).hit;
            };
            if (v.exposed && visible(v.core)) ++visibleCore;
            if (visible(v.spine.front())) ++visibleHead;
        }
        if (sprint) {
            const auto feet=player.getPosition();
            for (int i=0;i<30;++i) tick(r,map,dt,feet,feet,-Ahead);
            require(r.view().exposed && glm::dot(r.view().travel,Ahead)>.9f,
                    "turning away from the tower opens a new forward warning");
        } else {
            require(visibleCore>=200 && visibleHead>=75,
                    "walking toward the tower leaves a long sightline to the core and emerging head");
        }
    }
    Riftspine outer;
    outer.reset(42);
    const V rim{0,0,96};
    for (int i=0;i<38*60;++i) tick(outer,map,dt,rim,rim,-Ahead);
    require(!outer.stats().warnings,"outward-facing rim does not spawn a blind first attack");
    for (int i=0;i<14*60-1;++i) tick(outer,map,dt,rim,rim,Ahead);
    require(!outer.stats().warnings,"delayed warning respects the transformation");
    for (int i=0;i<30;++i) tick(outer,map,dt,rim,rim,Ahead);
    require(outer.view().exposed,"retry when sightline and transformation allow it");
}

void movingCue(const Map& map) {
    Riftspine r;
    r.reset(42);
    tick(r,map,6.f);
    const auto locked=r.view();
    require(locked.closingSpeed()==locked.speed,"stationary arrival time is unchanged");
    V p=Start;
    for (int i=0;i<135;++i) {
        const V next=p+locked.travel*(8.f/60);
        tick(r,map,1.f/60,p,next);
        p=next;
    }
    auto v=r.view();
    require(v.wave && v.travel==locked.travel && v.speed==locked.speed && v.origin==locked.origin,
            "cue motion does not move the locked trajectory");
    requireNear(v.closingSpeed(),v.speed-8,.005f,"cue accounts for sustained retreat");
    v.playerVelocity=-v.travel*8.f;
    requireNear(v.closingSpeed(),v.speed+8,.001f,"cue reacts earlier when moving into the wave");
    v.playerVelocity=v.travel*400.f;
    requireNear(v.closingSpeed(),v.speed-10,.001f,"impulse capped at sprint speed");
    v.playerVelocity=V(std::numeric_limits<float>::quiet_NaN());
    require(v.closingSpeed()==v.speed,"invalid cue velocities fall back to stationary");

    // Running head-on at 5 m/s leaves only 6.2 m at release. Prompt before
    // then, but don't prompt a player already escaping through the seam.
    RiftspineView cue;
    cue.active=cue.warning=true;
    cue.age=cue.launchAt-.3f;
    const V feet{0,0,7.7f};
    requireNear(cue.incomingAt(feet).value(),.784f,.001f,"stationary tell timing");
    cue.playerVelocity=cue.travel*5.f;
    requireNear(cue.incomingAt(feet).value(),1.176f,.001f,"retreat continues before release");
    cue.playerVelocity=-cue.travel*5.f;
    requireNear(cue.incomingAt(feet).value(),.588f,.001f,"head-on jump cue precedes launch");
    require(!cue.incomingAt({0,0,1}) && !cue.incomingAt({6,0,7}) && !cue.incomingAt({20,0,7}),
            "crossed seam, gap and flank are safe");
    cue.playerVelocity=cue.side*5.f;
    require(!cue.incomingAt({3,0,7}),"moving into the gap before launch is safe");
    cue.playerVelocity=-cue.travel*5.f;
    cue.warning=false;
    cue.wave=true;
    cue.age=cue.launchAt;
    requireNear(cue.incomingAt({0,0,6.2f}).value(),.288f,.001f,"same intercept at launch");
    cue.clearance[cue.clearance.size()/2]=3.f;
    require(!cue.incomingAt({0,0,6.2f}),"cover cuts off an approaching wave");
}

void cadence(const Map& map) {
    auto orbit=[&](uint64_t seed) {
        Riftspine r;
        r.reset(seed);
        std::vector<int> times;
        constexpr float radius=50, speed=10, dt=1.f/30;
        V before{0,0,radius};
        for (int frame=1;frame<=30*210;++frame) {
            const float angle=frame*dt*speed/radius;
            const V p=V(std::sin(angle),0,std::cos(angle))*radius;
            const bool active=r.view().active;
            tick(r,map,dt,before,p,-p);
            const auto& v=r.view();
            if (!active && v.active) {
                times.push_back(frame);
                require(glm::dot(glm::normalize(v.core-p),glm::normalize(-p))>.78f,
                        "inward-facing orbit can see the exposed core");
            }
            if (frame>=42*30 && frame<52*30) require(!v.active,"leave the transformation clear");
            before=p;
        }
        require(times.size()>=7 && r.stats().strikes>=2 && r.stats().strikes<=r.stats().waves,
                "the scheduled crossings interrupt a habitual full-speed circle");
        require(times[1]-times[0]!=times[2]-times[1],"avoid a metronomic warning");
        return times;
    };
    const auto a=orbit(42);
    require(orbit(42)==a && orbit(867)!=a,"seeded schedule is repeatable and varies");
}

void attribution() {
    RunStats stats;
    stats.beginRun(42,1);
    stats.setAscension(true);
    Player player;
    player.takeDamage(97);
    const auto actual=player.takeDamage(8);
    stats.recordDamage(actual,DamageSource::RiftspineWake);
    stats.recordFatalSource(DamageSource::RiftspineWake);
    const auto row=stats.formatRunResult();
    require(player.isDead() && actual==3 && row.find("\"riftspine_wake\":3.000")!=std::string::npos &&
            row.find("\"fatal_source\":\"riftspine_wake\"")!=std::string::npos,
            "real clamped HP loss and distinct fatal attribution");
    RunStats classic;
    require(classic.formatRunResult().find("riftspine")==std::string::npos,"legacy damage schema unchanged");
}
} // namespace

void runRiftspineTests() {
    Map map;
    require(map.loadFromFile(CrystalMap),"load actual Crystal arena");
    for (int hz:{30,60,144,0})
        for (auto answer:{RiftOutcome::Strike,RiftOutcome::Jump,RiftOutcome::Gap,
                          RiftOutcome::Flank,RiftOutcome::Clear}) firstPass(map,hz,answer);
    for (int hz:{30,60,144})
        for (auto gun:{Loadout::Needler,Loadout::ScatterCannon,Loadout::RailLance}) weaponResponse(map,gun,hz);
    wallsAndPriority(map);
    edgesAndReset(map);
    approachCover(map);
    movingCue(map);
    cadence(map);
    attribution();
    std::cout<<"Riftspine opening, 4 step schedules, 5 responses, 3 loadouts, cover and repeatability passed.\n";
}
