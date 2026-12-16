#include "enemy/enemy.h"
#include "enemy/enemy_manager.h"
#include "enemy/crystal_combat.h"
#include "enemy/enemy_projectile_system.h"
#include "engine/camera.h"
#include "engine/map.h"
#include "game/arena_definition.h"
#include "game/ascension.h"
#include "game/encounter_director.h"
#include "game/run_stats.h"
#include "player/player.h"
#include "test_support.h"
#include <cmath>

using namespace silic2;
using silic2::test::require;
using silic2::test::requireNear;
namespace {
Brush box(glm::vec3 low,glm::vec3 high) {
    static uint32_t nextId=1;
    Brush result; result.id=nextId++;
    result.vertices={low,{high.x,low.y,low.z},{high.x,high.y,low.z},{low.x,high.y,low.z},
                     {low.x,low.y,high.z},{high.x,low.y,high.z},high,{low.x,high.y,high.z}};
    result.faces={0,2,1,0,3,2,4,5,6,4,6,7,0,4,7,0,7,3,1,2,6,1,6,5,3,7,6,3,6,2,0,1,5,0,5,4};
    return result;
}
Map floorMap() {
    Map map; require(map.addBrush(box({-30,-1,-30},{30,0,30})), "valid collision fixture: "+map.getLastError()); return map;
}
int countActions(const Enemy& enemy,EnemyAction::Kind kind) {
    int result=0; for(const auto& action:enemy.actions()) if(action.kind==kind) ++result;
    return result;
}
void sentryTiming() {
    auto map=floorMap();
    Enemy sentry({0,0.05f,0},12,EnemyType::Sentry); sentry.setId(7);
    sentry.update(.3f,{0,0,10},&map);
    require(sentry.isCharging() && countActions(sentry,EnemyAction::Kind::Charge)==1,"visible sentry begins charging once");
    sentry.update(.3f,{5,0,10},&map);
    require(sentry.getHeading().x>0.4f,"sentry tracks during first .65 seconds");
    sentry.update(.06f,{5,0,10},&map);
    require(sentry.isAimLocked(),"sentry locks at .65 seconds");
    const auto locked=sentry.getHeading();
    sentry.update(.2f,{-5,0,10},&map);
    require(glm::length(sentry.getHeading()-locked)<1e-5f,"locked aim does not follow player");
    sentry.update(.15f,{-5,0,10},&map);
    require(countActions(sentry,EnemyAction::Kind::Fire)==1,"one projectile emitted at charge completion");
    for(const auto& event:sentry.actions()) if(event.kind==EnemyAction::Kind::Fire) {
        require(event.sourceId==7 && glm::length(event.direction-locked)<1e-5f,"fire action retains source ID and locked aim");
    }
    require(sentry.getState()==EnemyState::RECOVERING,"sentry recovers after fire");
    sentry.update(2.18f,{0,0,10},&map);
    require(!sentry.isCharging(),"recovery lasts 2.2 seconds after actual fire time");
    sentry.update(.03f,{0,0,10},&map);
    require(sentry.isCharging(),"sentry recharges after recovery");
    const float progress=sentry.getChargeProgress();
    sentry.update(0,{0,0,10},&map);
    requireNear(sentry.getChargeProgress(),progress,1e-6f,"zero delta freezes charging");
    sentry.takeDamage(1);
    require(sentry.getHitFlash()==1 && sentry.getSecondsSinceDamage()==0,"damage exposes distinct hit cue");
    sentry.takeDamage(100);
    sentry.update(3,{0,0,10},&map);
    require(sentry.actions().empty(),"dead sentry never emits attacks");
}
void sentryVisibility() {
    auto map=floorMap(); require(map.addBrush(box({-2,0,4},{2,3,5})), "valid collision fixture: "+map.getLastError());
    Enemy sentry({0,.05f,0},12,EnemyType::Sentry);
    sentry.update(.8f,{0,0,10},&map);
    require(!sentry.isCharging(),"occlusion prevents charge start");
    auto clear=floorMap();
    sentry.update(.8f,{0,0,10},&clear);
    sentry.update(.21f,{0,0,10},&map);
    require(countActions(sentry,EnemyAction::Kind::Fire)==0 && countActions(sentry,EnemyAction::Kind::CancelCharge)==1,"firing path rechecked after cover intervenes");
    require(!sentry.isTouchingPlayer({0,0,0}),"sentry has no chaser contact damage");
    requireNear(sentry.getAABB().getSize().y,1,1e-6f,"sentry uses shared type dimensions");
}
void sentryFrameRates() {
    for(float step:{1.0f/30,1.0f/60,1.0f/144,0.0f}) {
        auto map=floorMap(); Enemy sentry({0,.05f,0},12,EnemyType::Sentry);
        const float irregular[]={.017f,.093f,.003f,.041f};
        float time=0; int frame=0,shots=0;
        while(time<10) {
            const float dt=std::min(10-time,step>0 ? step : irregular[frame++%4]);
            sentry.update(dt,{0,0,10},&map);
            shots+=countActions(sentry,EnemyAction::Kind::Fire); time+=dt;
        }
        require(shots==3,"sentry cadence survives 30/60/144 FPS and irregular steps");
    }
}
void projectileSweeps() {
    EnemyProjectileSystem system;
    const AABB player({8,-1,-1},{9,1,1});
    Map map; require(map.addBrush(box({4,-2,-2},{4.1f,2,2})), "valid collision fixture: "+map.getLastError());
    require(system.spawn({0,0,0},{1,0,0},11),"projectile spawn");
    require(system.update(1,&map,player).empty() && system.size()==0,"nearest wall blocks swept player hit");
    map=Map(); require(map.addBrush(box({12,-2,-2},{13,2,2})), "valid collision fixture: "+map.getLastError());
    system.spawn({0,0,0},{1,0,0},12);
    auto hits=system.update(2,&map,player);
    require(hits.size()==1 && hits[0].sourceId==12 && hits[0].damage==15,"near player beats farther wall");
    requireNear(hits[0].position.x,7.88f,.001f,"projectile radius expands target");
    require(glm::length(hits[0].origin)<1e-6f,"hit reports source origin for damage direction");
    // Radius catches a grazing collision even though the center line misses.
    system.spawn({0,1.1f,0},{1,0,0});
    require(system.update(1,nullptr,player).size()==1,"radius catches player graze");
    for(int i=0;i<32;++i) require(system.spawn({0,5,0},{1,0,0}),"projectile cap allows 32");
    require(!system.spawn({0,5,0},{1,0,0}),"projectile cap rejects 33rd");
    const AABB distant({100,100,100},{101,101,101});
    system.update(0,nullptr,distant); require(system.size()==32,"pause preserves projectiles");
    system.update(4.1f,nullptr,distant); require(system.size()==0,"lifetime removes projectiles");
    // No collision may occur beyond a projectile's four-second range.
    system.spawn({0,0,0},{1,0,0});
    require(system.update(6,nullptr,AABB({45,-1,-1},{46,1,1})).empty(),"long delta cannot exceed lifetime travel");
    system.spawn({0,0,0},{1,0,0}); system.clear(); require(system.size()==0,"restart clears projectiles");
}
void chaserNavigation() {
    auto map=floorMap(); const auto arena=ArenaDefinition::starryCrystal();
    for(const auto& obstacle:arena.obstacles) require(map.addBrush(box(obstacle.minimum,obstacle.maximum)), "valid collision fixture: "+map.getLastError());
    for(float dt:{1.0f/30,1.0f/60,1.0f/144}) {
        Enemy chaser({0,.05f,-15},6); chaser.setArenaDefinition(std::make_shared<ArenaDefinition>(arena));
        Enemy replay=chaser;
        for(int i=0;i<static_cast<int>(20/dt);++i) {
            chaser.update(dt,{0,0,13},&map); replay.update(dt,{0,0,13},&map);
            require(arena.isWalkable(chaser.getPosition(),.3f),"chaser stays clear of arena blockers");
        }
        require(glm::length(glm::vec2(chaser.getPosition().x,chaser.getPosition().z-13))<.5f,"chaser routes around center from arena-wide range");
        require(glm::length(chaser.getPosition()-replay.getPosition())<1e-6f,"navigation is deterministic for identical input");
    }
}
void crystalChaserContact() {
    Map map;
    require(map.loadFromFile("res/maps/starry_crystal_arena.json"),"load production Crystal contact lane");
    const auto arena=std::make_shared<ArenaDefinition>(ArenaDefinition::fromMap(map));
    const auto world=arena->spatialWorld;
    const auto rim=world->moveActor({95,.015f,4},{9,0,0},.3f,1.8f,true,.3f,arena->floorY).position;
    const glm::vec3 forward(0,0,-1);
    for(int hz:{30,60,144}) {
        const float dt=1.f/hz;
        Player player(arena->playerStart);
        Camera camera;
        camera.setDirection(forward);
        for(int i=0;i<hz/5;++i) player.update(dt,&map);
        const auto start=player.getPosition();
        EnemyManager crowd;
        crowd.setArenaDefinition(arena);
        crowd.setPressureStage(1);
        require(crowd.spawn(EnemyType::Chaser,start+forward*4.f),"spawn head-on pursuer");
        const auto& chaser=crowd.getEnemies().front();
        for(int i=0;i<hz*5;++i) {
            // Close on a stationary player, then follow slow motion both ways.
            const float t=i*dt;
            const auto target=start+forward*(t<3 ? 0.f : 1.f-std::abs(t-4.f));
            crowd.update(dt,target,&map);
            const auto offset=chaser.getPosition()-target;
            require(chaser.getMovementSpeed()<3.002f,"contact correction respects pursuit speed");
            if(t<1.1f) continue;
            requireNear(glm::dot(offset,forward),.79f,.002f,"chaser holds clear of the eye");
            require(glm::dot(chaser.getHeading(),forward)<-.999f,"chaser faces the player while giving ground");
            requireNear(crowd.getContactDps(target),20.f,.001f,"contact deals unchanged damage");
        }
        const auto eye=player.getEyePosition();
        require(crowd.checkBulletHit(eye,eye+forward*2.f,1).hit && chaser.getHp()==5,
                "a centered shot can strike the visible pursuer");
        require(!chaser.isTouchingPlayer(chaser.getPosition()-forward*1.21f),"contact radius stays bounded");

        for(bool roll:{false,true}) {
            Player escaping=player;
            Enemy pursuer=chaser;
            PlayerInput input;
            input.roll=roll;
            input.backward=!roll;
            float remaining=roll ? .32f : .8f;
            while(remaining>1.e-6f) {
                const float step=std::min(dt,remaining);
                escaping.processInput(input,&camera,step);
                escaping.update(step,&map);
                pursuer.setAttackContext(true,escaping.getVelocity(),escaping.getAABB());
                pursuer.update(step,escaping.getPosition(),&map);
                remaining-=step;
            }
            require(!pursuer.isTouchingPlayer(escaping.getPosition()),"retreat or roll breaks contact");
            if(roll) requireNear(glm::dot(escaping.getPosition()-start,forward),5.4f,.015f,
                                 "a forward roll crosses the chaser without losing distance");
        }
        for(bool wall:{false,true}) {
            const auto target=wall ? rim-glm::vec3(.2f,0,0) : start;
            Enemy pinned(wall ? rim : start,6);
            pinned.setArenaDefinition(arena);
            for(int i=0;i<hz;++i) {
                pinned.update(dt,target,&map);
                require(world->isWalkable(pinned.getPosition(),.3f),"backstep or sidestep stays on the floor");
                require(pinned.getMovementSpeed()<3.002f,"no teleport out of overlap or the rim");
            }
            requireNear(glm::distance(pinned.getPosition(),target),.79f,.002f,
                        "a cornered or coincident pursuer recovers spacing");
        }
    }
}
void chaserEdgeNavigation() {
    auto map=floorMap(); const auto arena=ArenaDefinition::starryCrystal();
    for(const auto& obstacle:arena.obstacles) require(map.addBrush(box(obstacle.minimum,obstacle.maximum)), "valid collision fixture: "+map.getLastError());
    // Include physical arena walls: a route must recover without escaping the map.
    require(map.addBrush(box({18,0,-19},{19,6,19})), "valid collision fixture: "+map.getLastError());
    require(map.addBrush(box({-19,0,-19},{-18,6,19})), "valid collision fixture: "+map.getLastError());
    require(map.addBrush(box({-18,0,18},{18,6,19})), "valid collision fixture: "+map.getLastError());
    require(map.addBrush(box({-18,0,-19},{18,6,-18})), "valid collision fixture: "+map.getLastError());
    const float irregular[]={.017f,.043f,.009f,.031f};
    for(float step:{1.0f/30,1.0f/60,1.0f/144,0.0f}) {
        auto pursue=[&](Enemy& enemy,const glm::vec3& target,const char* failure) {
            float elapsed=0; int frame=0;
            while(elapsed<20) {
                const float dt=std::min(20-elapsed,step>0 ? step : irregular[frame++%4]);
                enemy.update(dt,target,&map); elapsed+=dt;
                require(arena.isWalkable(enemy.getPosition(),.3f),"edge recovery keeps physical body outside blockers and walls");
            }
            const auto position=enemy.getPosition();
            require(glm::length(glm::vec2(position.x-target.x,position.z-target.z))<.5f,failure);
        };
        // Both points are legal for the .30 physical radius but outside .34 nav clearance.
        for(const glm::vec3 target:{glm::vec3(2.32f,0,0),glm::vec3(17.68f,0,0)}) {
            require(arena.isWalkable(target,.3f) && !arena.isWalkable(target,.34f),"edge target exercises physical/nav clearance mismatch");
            Enemy chaser({0,.05f,-15},6); chaser.setArenaDefinition(std::make_shared<ArenaDefinition>(arena));
            pursue(chaser,target,"chaser approaches player hugging pillar or outer wall");
        }
        // Reproduce separation entering the narrow .30-.34 strip during real movement.
        for(bool wall:{false,true}) {
            Enemy chaser({wall ? 17.65f : 2.35f,.05f,0},6); chaser.setArenaDefinition(std::make_shared<ArenaDefinition>(arena));
            chaser.setSeparation({wall ? 1.2f : -1.2f,0,0});
            chaser.update(.025f,{wall ? 17.65f : 2.35f,0,10},&map);
            require(arena.isWalkable(chaser.getPosition(),.3f) && !arena.isWalkable(chaser.getPosition(),.34f),"separation places chaser in physical-only clearance strip");
            chaser.setSeparation({0,0,0});
            pursue(chaser,{0,0,13},"chaser recovers from separation-induced clearance mismatch");
        }
        // Projection must also beat the actor's .01 movement deadzone.
        for(float edgeX:{2.335f,17.665f}) {
            Enemy chaser({edgeX,.05f,0},6); chaser.setArenaDefinition(std::make_shared<ArenaDefinition>(arena));
            pursue(chaser,{0,0,13},"near-clearance chaser does not stall inside movement deadzone");
        }
    }
}

void chaserCoverTopNavigation() {
    auto map=floorMap(); const auto arena=ArenaDefinition::starryCrystal();
    for(const auto& obstacle:arena.obstacles) require(map.addBrush(box(obstacle.minimum,obstacle.maximum)), "valid collision fixture: "+map.getLastError());
    require(map.addBrush(box({18,0,-19},{19,6,19})), "valid collision fixture: "+map.getLastError());
    require(map.addBrush(box({-19,0,-19},{-18,6,19})), "valid collision fixture: "+map.getLastError());
    require(map.addBrush(box({-18,0,18},{18,6,19})), "valid collision fixture: "+map.getLastError());
    require(map.addBrush(box({-18,0,-19},{18,6,-18})), "valid collision fixture: "+map.getLastError());
    const float irregular[]={.017f,.043f,.009f,.031f};
    for(float step:{1.0f/30,1.0f/60,1.0f/144,0.0f}) {
        for(float coverX:{-9.0f,9.0f}) for(float topY:{1.4f,1.5f}) {
            const glm::vec3 topTarget(coverX,topY,0);
            for(const auto& rift:arena.rifts) {
                Enemy chaser(rift+glm::vec3(0,.05f,0),6); chaser.setArenaDefinition(std::make_shared<ArenaDefinition>(arena));
                auto advance=[&](const glm::vec3& target) {
                    float elapsed=0; int frame=0;
                    while(elapsed<20) {
                        const float dt=std::min(20-elapsed,step>0 ? step : irregular[frame++%4]);
                        chaser.update(dt,target,&map); elapsed+=dt;
                        require(arena.isWalkable(chaser.getPosition(),.3f),"cover-top pursuit never crosses cover or arena walls");
                        requireNear(chaser.getPosition().y,.05f,.001f,"ground chaser cannot climb through cover while pursuing elevated player");
                    }
                };
                advance(topTarget);
                const auto position=chaser.getPosition();
                const glm::vec2 offset(position.x-coverX,position.z);
                const glm::vec2 outside=glm::max(glm::abs(offset)-glm::vec2(1,2),glm::vec2(0));
                require(glm::length(outside)<.5f && glm::length(offset)<2.6f,
                        "chaser from every rift reaches a cover neighbor while player stands on top");
                const glm::vec3 groundedTarget(0,0,13);
                advance(groundedTarget);
                const auto returned=chaser.getPosition();
                require(glm::length(glm::vec2(returned.x,returned.z-13))<.5f,
                        "chaser resumes direct pursuit after player leaves cover top for ground");
            }
        }
    }
}

void crystalAttacks() {
    auto floor=floorMap();
    for(float dt:{1.f/30,1.f/60,1.f/144,.041f}) {
        Enemy hound({0,.05f,9},18,EnemyType::ForkHound);
        int warnings=0, strikes=0;
        for(float t=0;t<1.9f;t+=dt) {
            hound.update(dt,{0,0,0},&floor);
            warnings+=countActions(hound,EnemyAction::Kind::Windup);
            for(auto& a:hound.actions()) if(a.kind==EnemyAction::Kind::Strike) {
                ++strikes;requireNear(a.damage,18,.01f,"dash damage");
            }
            require(!hound.isTouchingPlayer(hound.getPosition()),"hound has no passive contact damage");
        }
        require(warnings==1 && strikes==1,"one warned dash causes one swept hit at every frame rate");
        Enemy ray({0,.04f,-18},14,EnemyType::VeilRay);
        int sweeps=0;bool warned=false;bool avoidedReturn=false;
        glm::vec3 stripStart{}, stripEnd{}, target{};
        for(float t=0;t<4;t+=dt) {
            ray.update(dt,target,&floor);
            if(countActions(ray,EnemyAction::Kind::Windup)) {
                warned=true;stripStart=ray.getSweepStart();stripEnd=ray.getSweepEnd();
                requireNear(glm::length(stripEnd-stripStart),14,.001f,"ray warning is exactly attack length");
                target=stripStart+glm::vec3(4,0,0);
            }
            if(ray.getAttackPhase()==AttackPhase::Attack && ray.getPhaseProgress()>.4f && !avoidedReturn) {
                target=glm::mix(stripStart,stripEnd,.05f);
                avoidedReturn=true;
            }
            sweeps+=countActions(ray,EnemyAction::Kind::Strike);
        }
        require(warned && avoidedReturn && sweeps==0,"already swept first section is safe on reentry");
        Enemy liveRay({0,.04f,-18},14,EnemyType::VeilRay);
        for(float t=0;t<4;t+=dt) {
            liveRay.update(dt,{0,0,0},&floor);
            sweeps+=countActions(liveRay,EnemyAction::Kind::Strike);
        }
        require(sweeps==1,"stationary target inside strip is hit once");
    }
}

void raySpireRetreat() {
    using namespace crystalCombat;
    Map map;
    require(map.loadFromFile("res/maps/starry_crystal_arena.json"),"load Crystal for ray steering");
    const auto arena=std::make_shared<ArenaDefinition>(ArenaDefinition::fromMap(map));
    const glm::vec3 start(8.26039314f,5.f,4.39212942f),player(-29.9834766f,.015f,-3.25027561f);
    for(int hz:{30,60,144}) {
        const float dt=1.f/hz;
        Enemy ray(start,RayHp,EnemyType::VeilRay);
        ray.setArenaDefinition(arena);
        ray.setId(123);
        ray.setPressureStage(4);
        const auto facing=ray.getHeading();
        int moved=-1,windup=-1,release=-1;
        for(int i=0;i<7*hz && release<0;++i) {
            ray.setAttackContext(true,{},AABB{});
            const auto p=ray.getPosition();
            ray.update(dt,player,&map);
            const auto q=ray.getPosition();
            if(glm::distance(start,q)>.01f && moved<0) moved=i;
            if(moved>=0 && (i-moved+1)*dt<.2f)
                require(ray.getHeading()==facing,"a retreat keeps its checked wing orientation");
            if(countActions(ray,EnemyAction::Kind::Windup)) windup=i;
            if(countActions(ray,EnemyAction::Kind::Release)) release=i;
            require(glm::distance(p,q)<=RayCruise*dt+.001f,"a retreat must respect ray cruise speed");
        }
        require(moved>=0 && moved*dt>=RayWindup+SweepTime-dt && moved*dt<=RayWindup+SweepTime+dt+.0001f,
                "a wing pinned against the spire must get a chance to steer, then slide free");
        require(windup>moved && release>windup && std::abs((release-windup)*dt-RayWindup)<=dt+.001f,
                "the escaped ray returns to a fully telegraphed sweep");

        const glm::vec3 entry(0,RayAltitude,30),target(0,.015f,23);
        Enemy waiting(entry,RayHp,EnemyType::VeilRay);
        waiting.setArenaDefinition(arena);
        for(int i=0;i<3*hz;++i) {
            waiting.setAttackContext(false,{},AABB{});
            waiting.update(dt,target,&map);
            require(waiting.getPosition()==entry && waiting.getAttackPhase()==AttackPhase::Approach,
                    "waiting at a clear entry must not trigger a retreat");
        }
        waiting.setAttackContext(true,{},AABB{});
        waiting.update(dt,target,&map);
        require(waiting.getAttackPhase()==AttackPhase::Windup,"a waiting ray can immediately take an open slot");
    }
}

void crystalSweepOcclusion() {
    // Keep the farther face first in one leaf. Occlusion can stop there,
    // but a projectile must still get the nearer face and contact fraction.
    auto face=[](float x,uint32_t id) {
        Brush b;
        b.id=id;
        b.vertices={{x,-2,-2},{x,2,-2},{x,0,2}};
        b.faces={0,1,2};
        return b;
    };
    const SpatialWorld ordered({face(8,8),face(2,2)},{},{});
    const glm::vec3 start(0),end(10,0,0);
    for(float radius:{0.f,.5f}) {
        const auto hit=ordered.raycast(start,end,radius);
        require(ordered.intersectsSweep(start,end,radius) && hit.hit && hit.objectId==2,
                "occlusion leaves nearest-hit selection intact");
        requireNear(hit.fraction,(2.f-radius)/10.f,.00001f,"nearest sweep contact");
        require(!ordered.intersectsSweep(end,end,radius),"zero-length sweeps remain empty");
    }
    require(ordered.intersectsSweep({2.1f,0,0},end,.5f),"a sphere initially overlapping a face is blocked");
    require(!ordered.intersectsSweep(start,end,-.5f),"negative sweep radii remain invalid");

    Map map;
    require(map.loadFromFile("res/maps/starry_crystal_arena.json"),"load Crystal for sweep occlusion");
    const auto world=map.getSpatialWorld();
    int clear=0,blocked=0;
    for(float radius:{0.f,.325f,.6f,crystalCombat::SweepWidth*.5f,crystalCombat::RaySize.x*.52f})
        for(float y:{1.34f,5.82f}) for(int x=-20;x<=20;x+=2) {
            const glm::vec3 from(x,y,-12),to(x+1.f,y,12);
            const bool hit=world->intersectsSweep(from,to,radius);
            require(hit==world->raycast(from,to,radius).hit,"wing and warning clearance must agree with collision");
            if(hit) ++blocked;else ++clear;
        }
    require(clear && blocked,"Crystal sweep fixtures cover both clear and obstructed lanes");
}

void scaledFlyingBodies() {
    Enemy ray({0,5,0},14,EnemyType::VeilRay);
    requireNear(ray.getDimensions().x,8.75f,.001f,"ray has an 8.75 metre wingspan");
    Enemy hound({0,0,0},18,EnemyType::ForkHound);
    requireNear(hound.getDimensions().z,2.8f,.001f,"hound length is unchanged");
    // With default -Z heading, positive model Z points toward world -Z.
    float t=0;bool gland=false;
    require(ray.intersectShot({3.88f,5.48f,-3},{3.88f,5.48f,3},t,gland) && !gland,
            "the enlarged outboard wing is hittable well beyond the previous silhouette");
    require(!ray.intersectShot({4.6f,5.48f,-3},{4.6f,5.48f,3},t,gland),
            "a shot outside the enlarged tip still misses");
}
void lockedHoundAndBlockedLane() {
    const auto floor=floorMap();
    auto blocked=floorMap();
    require(blocked.addBrush(box({-3,0,2},{3,4,2.5f})),"add dash obstacle");
    for(float dt:{1.f/30,1.f/144,.047f}) {
        Enemy dog({0,.05f,11},18,EnemyType::ForkHound);
        for(int i=0;i<400 && dog.getAttackPhase()!=AttackPhase::Windup;++i) dog.update(dt,{0,0,0},&floor);
        require(dog.getAttackPhase()==AttackPhase::Windup,"hound finds clear dash lane");
        while(dog.getPhaseProgress()<.55f) dog.update(dt,{0,0,0},&floor);
        const glm::vec3 locked=dog.getHeading();
        auto againstWall=dog;
        int hits=0, wallHits=0;
        for(float t=0;t<1.2f;t+=dt) {
            dog.update(dt,{5,0,0},&floor);
            againstWall.update(dt,{0,0,0},&blocked);
            require(glm::length(dog.getHeading()-locked)<.001f,"locked hound cannot steer into a dodge");
            hits+=countActions(dog,EnemyAction::Kind::Strike);
            wallHits+=countActions(againstWall,EnemyAction::Kind::Strike);
        }
        require(!hits && !wallHits && againstWall.getPosition().z>2.f,"a sidestep or solid landmark prevents dash damage");
    }
    auto obstruction=floorMap();
    require(obstruction.addBrush(box({-2,0,-1},{2,12,1})),"add tall central obstacle");
    Enemy ray({0,5,-12},14,EnemyType::VeilRay);
    bool acquired=false;
    for(float t=0;t<10;t+=1.f/60) {
        ray.update(1.f/60,{3.8f,0,0},&obstruction);
        if(countActions(ray,EnemyAction::Kind::Windup)) {
            acquired=true;
            require(ray.getSweepStart().x>2 || ray.getSweepEnd().x>2,"ray can stage a lane beside the obstacle");
            break;
        }
    }
    require(acquired,"ray searches alternate low-altitude run beside obstructing crystal");

    Map crystal;
    require(crystal.loadFromFile("res/maps/starry_crystal_arena.json"),"load production Crystal rim");
    auto arena=std::make_shared<ArenaDefinition>(ArenaDefinition::fromMap(crystal));
    for(const auto& rift:arena->rifts) for(auto type:{EnemyType::VeilRay,EnemyType::HangingCenser}) {
        Enemy flyer(rift+glm::vec3(0,.015f,0),24,type);
        flyer.setArenaDefinition(arena);
        const auto player=rift+glm::vec3(20,0,0);
        flyer.update(1.f,player,&crystal);
        const float altitude=type==EnemyType::VeilRay ? crystalCombat::RayAltitude : crystalCombat::CenserAltitude;
        require(flyer.getPosition().y>=arena->floorY+altitude-.25f,
                "enlarged flyer lifts off from every actual inner and outer rift");
    }
    // The spire clears the initial -Z pose here, but catches the tapered
    // shell if it turns towards the player without drifting out first.
    const glm::vec3 start(2,6,8.75f), outward=glm::normalize(glm::vec3(start.x,0,start.z));
    const auto target=outward*(glm::length(glm::vec2(start.x,start.z))+21.f);
    Enemy censer(start,24,EnemyType::HangingCenser);
    censer.setArenaDefinition(arena);
    censer.update(1.f/60,target,&crystal);
    require(censer.getHeading()==glm::vec3(0,0,-1) && glm::dot(censer.getPosition()-start,outward)>0,
            "censer keeps its clear heading while leaving the spire");
    censer.update(.2f,target,&crystal);
    require(censer.getAttackPhase()==AttackPhase::Windup && glm::dot(censer.getHeading(),outward)>.999f,
            "censer turns and resumes its attack once the shell fits");

    // The second rift leads to a legal windup above a sloping crystal face.
    // Keep the attack slot busy for 3.8 seconds while the censer approaches.
    const glm::vec3 feet(-22,.015f,-13), eye=feet+glm::vec3(0,1.65f,0);
    const AABB bounds(feet-glm::vec3(.3f,0,.3f),feet+glm::vec3(.3f,1.8f,.3f));
    Enemy aboveSlope(arena->rifts[1]+glm::vec3(0,.015f,0),24,EnemyType::HangingCenser);
    aboveSlope.setArenaDefinition(arena);
    aboveSlope.setId(2);
    aboveSlope.setAttackContext(false,{},bounds);
    for(int frame=0;frame<114;++frame) aboveSlope.update(1.f/30,feet,&crystal);
    aboveSlope.setAttackContext(true,{},bounds);
    aboveSlope.update(1.f/30,feet,&crystal);
    const auto lock=aboveSlope.getPosition(), mouth=crystalCombat::CenserMouthOffset;
    const auto core=lock+glm::vec3(0,mouth.y,0)+aboveSlope.getHeading()*mouth.z;
    bool gland=false; float fraction=0;
    require(aboveSlope.getAttackPhase()==AttackPhase::Windup && !arena->spatialWorld->raycast(eye,core).hit &&
            aboveSlope.intersectShot(eye,core,fraction,gland) && gland,"exposed gland is reachable over the slope");
    for(int i=0;i<crystalCombat::GlandHitLimit;++i) aboveSlope.receiveShot(1,gland);
    aboveSlope.update(.75f,feet,&crystal);
    require(aboveSlope.getAttackPhase()==AttackPhase::Interrupted &&
            countActions(aboveSlope,EnemyAction::Kind::Interrupt)==1,"the slope does not prevent the interrupt");
    requireNear(lock.y-aboveSlope.getPosition().y,crystalCombat::CenserDropDistance,.001f,
                "interrupted censer clears the sloping spire and completes its drop");
    for(float radius:{95.f,98.5f}) {
        Enemy edgeRay({radius-24,.015f,1},14,EnemyType::VeilRay);
        edgeRay.setArenaDefinition(arena);
        edgeRay.setId(1);
        int hits=0;
        for(int frame=0;frame<600;++frame) {
            edgeRay.update(1.f/60,{radius,0,0},&crystal);
            hits+=countActions(edgeRay,EnemyAction::Kind::Strike);
        }
        require(hits>0,"full-width ray can hit a player following the actual low rock rim");
    }
    Enemy orbitRay({40,.05f,0},14,EnemyType::VeilRay);
    orbitRay.setId(7);
    orbitRay.setArenaDefinition(arena);
    int orbitAttacks=0;
    for(int frame=0;frame<420;++frame) {
        constexpr float dt=1.f/30;
        const float angle=frame*dt;
        const glm::vec3 player(10*std::cos(angle),.02f,10*std::sin(angle));
        const glm::vec3 next(10*std::cos(angle+dt),.02f,10*std::sin(angle+dt));
        orbitRay.setAttackContext(true,(next-player)/dt,{player-glm::vec3(.3f,0,.3f),player+glm::vec3(.3f,1.8f,.3f)});
        orbitRay.update(dt,player,&crystal);
        orbitAttacks+=countActions(orbitRay,EnemyAction::Kind::Release);
    }
    require(orbitAttacks>0,"full-width ray finds an attack route around the moving player and central spire");
    Enemy rimHound({71,.015f,1},18,EnemyType::ForkHound);
    rimHound.setId(1);
    rimHound.setArenaDefinition(arena);
    int rimWarnings=0;
    for(int frame=0;frame<1200;++frame) {
        rimHound.update(1.f/60,{95,0,0},&crystal);
        rimWarnings+=countActions(rimHound,EnemyAction::Kind::Windup);
    }
    require(rimWarnings>=3,"hound can turn along the rock rim and repeatedly attack a stationary edge player");
}

void houndFlankFacing() {
    const auto floor=floorMap();
    for(float dt:{1.f/30,1.f/60,1.f/144}) {
        for(float playerSpeed:{0.f,6.f}) {
            Enemy dog({0,.02f,6.05f},9,EnemyType::ForkHound);
            dog.setId(1);
            glm::vec3 player(0), previousHeading=dog.getHeading();
            float distanceTravelled=0;
            bool warned=false;
            for(float t=0;t<4.0f;t+=dt) {
                player.x+=playerSpeed*dt;
                dog.setAttackContext(t>=3.f,{playerSpeed,0,0},
                                     {player-glm::vec3(.3f,0,.3f),player+glm::vec3(.3f,1.8f,.3f)});
                const glm::vec3 before=dog.getPosition();
                dog.update(dt,player,&floor);
                const glm::vec3 heading=dog.getHeading();
                const float turn=std::acos(glm::clamp(glm::dot(heading,previousHeading),-1.f,1.f));
                require(turn<=glm::radians(660.f)*dt+.0005f,"flanking and planting the feet turn continuously");
                const auto displacement=dog.getPosition()-before;
                if(t<3.f) {
                    distanceTravelled+=glm::length(displacement);
                    if(glm::length(displacement)>.001f)
                        require(glm::dot(glm::normalize(displacement),heading)>.94f,"flank body faces its actual travel");
                }
                warned|=countActions(dog,EnemyAction::Kind::Windup)>0;
                previousHeading=heading;
            }
            require(distanceTravelled>20.f,"hound stays mobile while waiting for a heavy slot");
            require(warned,"circling hound can commit to a dash once permitted");
        }
    }
}

void crystalGroundContacts() {
    Map map;
    require(map.loadFromFile("res/maps/starry_crystal_arena.json"),"load Crystal for spire contacts");
    const auto world=map.getSpatialWorld();
    const float floor=map.getArenaLayout().floorY;
    auto supported=[&](const Enemy& actor) {
        const auto feet=actor.getPosition(),size=actor.getDimensions();
        return feet.y>=floor && world->isWalkable(feet,.5f*size.x,size.y);
    };
    // Drive directly into sloping facets, without a waypoint steering the
    // actor away before its movement solver has to resolve the contact.
    for(int hz:{30,60,144}) {
        Enemy hound({5.383158f,.015f,3.630986f},11,EnemyType::ForkHound);
        hound.setId(1);
        Enemy chaser({6.093523f,.015f,4.266732f});
        chaser.setArenaEnabled(true);
        chaser.setPressureStage(4);
        require(supported(hound) && supported(chaser),"ground contact fixtures start on clear floor");
        for(int frame=0;frame<hz/4;++frame) {
            hound.update(1.f/hz,{8.883158f,.015f,-17.369015f},&map);
            chaser.update(1.f/hz,{5.128878f,.015f,1.320639f},&map);
            require(supported(hound),"hound approach must resolve spire contact along the floor");
            require(supported(chaser),"ordinary pursuit cannot push the chaser below the spire");
        }
    }

    // A grazing dash can clear the nose ray while the capsule contacts a
    // lower facet. Exercise the committed motion, not just the approach.
    Enemy dash({-5.3567462f,.015f,-4.644379f},11,EnemyType::ForkHound);
    dash.setId(1);
    dash.setAttackContext(true,{0,0,-17},{});
    dash.update(.3f,{-14.356747f,.015f,-4.644379f},&map);
    require(dash.getAttackPhase()==AttackPhase::Windup && supported(dash),"hound plants before its dash");
    const glm::vec3 target(-6.246009f,.015f,4.313366f);
    dash.update(.7f,target,&map);
    require(dash.getAttackPhase()==AttackPhase::Attack,"hound commits to the grazing dash");
    const auto start=dash.getPosition();
    dash.update(1.f/60,target,&map);
    require(glm::distance(start,dash.getPosition())>.3f && supported(dash),
            "the first dash step must advance without penetrating the spire or floor");
}

void houndUnderSpire() {
    Map map;
    require(map.loadFromFile("res/maps/starry_crystal_arena.json"),"load Crystal for low hound clearance");
    const auto arena=std::make_shared<ArenaDefinition>(ArenaDefinition::fromMap(map));
    const auto world=map.getSpatialWorld();
    struct Start { unsigned id; glm::vec3 feet; };
    // Real ENDLESS and ASCENSION positions under overhanging facets. A hound
    // fits, but no standing-height graph edge can attach at the start.
    for(Start start:{Start{731,{-5.66187716f,.015f,-3.47856474f}},
                     Start{234,{-7.2868f,.015f,-.1997f}},
                     Start{236,{-7.2773f,.015f,-.1761f}}}) {
        require(!world->isWalkable(start.feet,.56f) && world->isWalkable(start.feet,.56f,crystalCombat::HoundSize.y),
                "spire hound starts on supported ground beneath standing clearance");
        for(int hz:{30,60,144}) {
            Enemy dog(start.feet,11,EnemyType::ForkHound);
            dog.setId(start.id);
            dog.setArenaDefinition(arena);
            dog.setPressureStage(4);
            const float dt=1.f/hz;
            int windup=-1,release=-1;
            for(int frame=0;frame<hz*5 && release<0;++frame) {
                const auto before=dog.getPosition();
                const glm::vec3 player={15.03f-3.f*frame*dt,.015f,-15.60f-2.f*frame*dt};
                dog.setAttackContext(true,{-3,0,-2},AABB{});
                dog.update(dt,player,&map);
                const auto p=dog.getPosition();
                require(p.y>=arena->floorY && world->isWalkable(p,.5f*dog.getDimensions().x,dog.getDimensions().y),
                        "hound stays supported while exiting the low facet");
                if(dog.getAttackPhase()==AttackPhase::Approach)
                    require(glm::distance(before,p)<=crystalCombat::HoundApproach*dt+.02f,
                            "hound cannot teleport to its projected exit");
                if(frame==hz/2) require(glm::distance(start.feet,p)>1.f,"hound must leave the failed route");
                if(countActions(dog,EnemyAction::Kind::Windup)) windup=frame;
                if(countActions(dog,EnemyAction::Kind::Release)) release=frame;
            }
            require(windup>=0 && release>windup &&
                    std::abs((release-windup)*dt-crystalCombat::HoundWindup)<=dt+.001f,
                    "hound resumes pursuit and fully warns before dashing");
        }
    }
}

void houndWaypointCache() {
    Map map;
    require(map.loadFromFile("res/maps/starry_crystal_arena.json"),"load Crystal for hound navigation");
    const auto arena=ArenaDefinition::fromMap(map);
    // A hound's flank goal at the spire, with nearby supported points on its rim.
    const float radius=.56f;
    const glm::vec3 start(0,0,40), blocked(-7.52983f,0,3.65167f);
    const auto nearby=blocked+glm::vec3(0,0,.2f), beyond=blocked+glm::vec3(0,0,.5f);
    auto waypoint=[&](glm::vec3 target){return arena.nextWaypoint(start,target,radius);};
    require(!arena.isWalkable(blocked,radius) && arena.isWalkable(nearby,radius) &&
            !arena.hasClearPath(start,nearby,radius),"hound flank goal straddles the spire boundary");
    require(waypoint(blocked)==start && waypoint(nearby)==start,
            "a failed attachment caches the empty route for small target movements");
    const auto direct=blocked-glm::vec3(.2f,0,0);
    require(waypoint(direct)==direct,"a direct path takes priority over an empty route cache");
    const auto jumping=beyond+glm::vec3(0,1.5f,0);
    const auto route=waypoint(jumping);
    require(!arena.isWalkable(jumping,radius) && route!=start && route!=jumping &&
            arena.hasClearPath(start,route,radius) && route==waypoint(beyond),
            "the next cache refresh projects a jumping goal before testing access");
    require(waypoint(blocked)==start,"a blocked goal outside the cache radius clears the old route");
}

void lateHoundEntry() {
    Map map;
    require(map.loadFromFile("res/maps/starry_crystal_arena.json"),"load Crystal for late hound approaches");
    auto crystal=std::make_shared<ArenaDefinition>(ArenaDefinition::fromMap(map));
    auto classic=std::make_shared<ArenaDefinition>(*crystal);
    classic->encounterProfile=EncounterProfile::Classic90;
    for(int hz:{30,60,144}) {
        const float dt=1.f/hz;
        auto approach=[&](const auto& arena,unsigned stage,unsigned id,float retreat) {
            const glm::vec3 start(0,.015f,80),velocity(0,0,-retreat);
            Enemy dog(start,11,EnemyType::ForkHound);
            dog.setId(id);
            dog.setArenaDefinition(arena);
            dog.setPressureStage(stage);
            glm::vec3 displacement{};
            int warning=-1;
            for(int i=0;i<5*hz;++i) {
                const auto player=glm::vec3(0,.015f,50)+velocity*(i*dt);
                dog.setAttackContext(true,velocity,{player-glm::vec3(.3f,0,.3f),player+glm::vec3(.3f,1.8f,.3f)});
                const auto before=dog.getHeading();
                dog.update(dt,player,&map);
                if(i+1==hz/2) {
                    displacement=dog.getPosition()-start;
                    if(retreat>0) return displacement;
                }
                if(dog.getAttackPhase()==AttackPhase::Approach) {
                    require(dog.getMovementSpeed()<=crystalCombat::HoundApproach+.003f &&
                            glm::dot(before,dog.getHeading())>=std::cos(glm::radians(330.f)*dt)-.00001f,
                            "late flanks preserve speed and turn limits");
                    const auto offset=player-dog.getPosition();
                    const float side=glm::cross(offset,dog.getHeading()).y;
                    require((id%2 ? side : -side)>0,"a hound never oscillates between approach sides");
                }
                if(countActions(dog,EnemyAction::Kind::Windup)) warning=i;
                if(countActions(dog,EnemyAction::Kind::Release)) {
                    require(warning>=0 && std::abs((i-warning)*dt-crystalCombat::HoundWindup)<=dt+.001f,
                            "the actual dash retains its full warning");
                    return displacement;
                }
            }
            require(false,"a flanking hound must reach attack range and commit");
            return displacement;
        };
        const auto left=approach(crystal,4,1,0),right=approach(crystal,4,2,0);
        const auto early=approach(crystal,3,1,0),running=approach(crystal,4,1,10);
        require(left.x< -2.f && right.x>2.f && std::abs(early.x)<1.5f,
                "only the final wave splits wide along both sides");
        require(std::abs(running.x)<1.5f && running.z< -5.f,"a fleeing player narrows the flank");
        require(approach(classic,4,1,0)==early,"the Crystal approach does not affect classic arenas");
    }
}

void latePursuit() {
    const auto map=floorMap();
    const glm::vec3 player(0,.05f,0);
    const AABB bounds(player+glm::vec3(-.3f,0,-.3f),player+glm::vec3(.3f,1.8f,.3f));
    Enemy direct({0,.05f,-14},6,EnemyType::Chaser);
    Enemy flank=direct;
    direct.setId(3);flank.setId(2);
    for(Enemy* actor:{&direct,&flank}) {
        actor->setPressureStage(4);
        actor->setAttackContext(true,{7,0,0},bounds);
        actor->setArenaEnabled(true);
        actor->update(.1f,player,&map);
    }
    require(direct.getPosition().x==0 && flank.getPosition().x>.3f,
            "late packs split direct and interception lanes around a moving target");
    const glm::vec3 close=flank.getPosition()+glm::vec3(0,0,1);
    require(flank.isTouchingPlayer(close) && !flank.isTouchingPlayer(close+glm::vec3(0,0,1)),
            "late contact still requires reaching the same physical melee radius");
    auto crystal=std::make_shared<ArenaDefinition>();
    crystal->encounterProfile=EncounterProfile::CrystalSurvival;
    EnemyManager crowd;
    crowd.setArenaDefinition(crystal);
    for(int i=0;i<10;++i)
        require(crowd.spawn(EnemyType::Chaser,{}),"ten Crystal chasers can coexist");
    for(unsigned stage=0;stage<=4;++stage) {
        crowd.setPressureStage(stage);
        require(crowd.count(EnemyType::Chaser)==10 && !crowd.spawn(EnemyType::Chaser,{}),
                "the direct spawn path preserves survivors and rejects an eleventh chaser in every stage");
    }
    EnemyManager classic;
    classic.setArenaDefinition(std::make_shared<ArenaDefinition>(ArenaDefinition::starryCrystal()));
    for(int i=0;i<18;++i)
        require(classic.spawn(EnemyType::Chaser,{}),"classic arena still admits eighteen chasers");
    require(!classic.spawn(EnemyType::Chaser,{}),"classic chaser cap remains eighteen");
}

void crystalStressCrowd() {
    Map map;
    require(map.loadFromFile("res/maps/starry_crystal_arena.json"),"load production Crystal for stress");
    const auto arena=std::make_shared<ArenaDefinition>(ArenaDefinition::fromMap(map));
    auto position=[&](size_t i) { return glm::vec3(float(i%6)*2-5,arena->floorY,-12.f-float(i/6)*2); };
    EnemyManager crowd;
    require(!crowd.spawnCrystalStressChaser("stress",{}),"stress requires an active arena");
    crowd.setArenaDefinition(arena);
    require(!crowd.spawnCrystalStressChaser("stress",{}),"stress cannot replace normal spawns");
    for(size_t i=0;i<10;++i)
        require(crowd.spawn(EnemyType::Chaser,position(i)),"normal Crystal population reaches ten");
    require(!crowd.spawn(EnemyType::Chaser,position(10)),"ordinary Crystal caps at ten");
    for (const char* mode:{"","performance","crystal-horde","rc-flow"})
        require(!crowd.spawnCrystalStressChaser(mode,position(10)),"only explicit stress admits extras");
    crowd.setArenaEnabled(false);
    require(!crowd.spawnCrystalStressChaser("stress",position(10)),"disabled arena cannot add extras");
    crowd.setArenaEnabled(true);
    for(size_t i=10;i<18;++i)
        require(crowd.spawnCrystalStressChaser("stress",position(i)),"eight stress chasers join the crowd");
    require(!crowd.spawnCrystalStressChaser("stress",{}) && !crowd.spawn(EnemyType::Chaser,{}),
            "even stress rejects a nineteenth chaser");
    for (auto spawn:arena->sentryPositions)
        require(crowd.spawn(EnemyType::Sentry,spawn),"all three sentries coexist with the crowd");
    for(int frame=0;frame<20;++frame) crowd.update(1.f/60,{0,.015f,-24},&map);
    require(crowd.getLiveCount()==21 && crowd.count(EnemyType::Chaser)==18 &&
            crowd.count(EnemyType::Sentry)==3,"full stress crowd survives normal updates");
    for(size_t i=0;i<18;++i) {
        const auto& enemy=crowd.getEnemies().at(i);
        require(enemy.getId()==i+1 && enemy.getType()==EnemyType::Chaser && enemy.getHp()==6 &&
                enemy.getPosition().z<position(i).z-.1f,"each stress chaser pursues with its own ID and ordinary HP");
    }
    crowd.clear();
    for(size_t i=0;i<10;++i)
        require(crowd.spawn(EnemyType::Chaser,position(i)),"fresh Crystal run reaches ten");
    require(!crowd.spawn(EnemyType::Chaser,{}),"stress leaves no persistent cap override");
    crowd.setArenaDefinition(std::make_shared<ArenaDefinition>(ArenaDefinition::starryCrystal()));
    require(!crowd.spawnCrystalStressChaser("stress",{}),"classic arena never uses the Crystal bypass");
}

void sharedHeavySchedule() {
    EnemyManager enemies;
    EnemyProjectileSystem shots;
    const auto floor=floorMap();
    const glm::vec3 player(0);
    const AABB bounds({-.3f,0,-.3f},{.3f,1.8f,.3f});
    const auto warnings=[&]() {
        return std::count_if(enemies.actions().begin(),enemies.actions().end(),
            [](const EnemyAction& action){return action.kind==EnemyAction::Kind::Windup;});
    };
    const auto tick=[&](float dt) {enemies.update(dt,player,&floor,&bounds,shots.activeVolleyCount());};
    require(enemies.spawn(EnemyType::VeilRay,{0,5,-7}) &&
            enemies.spawn(EnemyType::HangingCenser,{20,6,0}),"spawn competing heavy attackers");
    shots.spawnVolley({0,6,-10},{0,.04f,0},20);
    shots.update(.6f,&floor,bounds);
    shots.spawnVolley({0,6,-10},{0,.04f,0},21);
    tick(.42f);
    require(warnings()==0 && shots.activeVolleyCount()==2,"two live volleys occupy both heavy slots");
    shots.update(.42f,&floor,bounds);
    require(shots.activeVolleyCount()==1,"first airborne volley frees one slot on impact");
    tick(.01f);
    require(warnings()==1 && enemies.getEnemies()[0].getAttackPhase()==AttackPhase::Windup &&
            enemies.getEnemies()[1].getAttackPhase()==AttackPhase::Approach,
            "only first ready attacker can enter the available slot on a simultaneous request");
    shots.update(.7f,&floor,bounds);
    tick(0);
    require(warnings()==0,"paused manager produces no actions");
    tick(1.49f);
    require(warnings()==0,"free slots cannot shorten the 1.5-second warning spacing");
    tick(.011f);
    require(warnings()==1 && enemies.getEnemies()[1].getAttackPhase()==AttackPhase::Windup,
            "second eligible attacker starts immediately after spacing elapses");
    enemies.clear();shots.clear();
    require(enemies.actions().empty() && enemies.getLiveCount()==0,"restart removes attackers and warning list");
    enemies.spawn(EnemyType::VeilRay,{0,5,-7});
    enemies.spawn(EnemyType::HangingCenser,{20,6,0});
    tick(.01f);
    require(warnings()==1 && enemies.getEnemies()[0].getAttackPhase()==AttackPhase::Windup &&
            enemies.getEnemies()[1].getAttackPhase()==AttackPhase::Approach,
            "restart clears cooldown and counts while same-frame arbitration still permits one start");
}

void lateCrystalReinforcements() {
    const auto arena=std::make_shared<ArenaDefinition>();
    arena->encounterProfile=EncounterProfile::CrystalSurvival;
    EnemyManager actors;
    actors.setArenaDefinition(arena);
    for (unsigned stage:{2u,3u,4u}) {
        actors.setPressureStage(stage);
        for (const auto type:{EnemyType::ForkHound,EnemyType::VeilRay,EnemyType::HangingCenser})
            require(actors.spawn(type,{}),"spawn each late Crystal reinforcement");
    }
    const int expected[]={9,14,24,10,16,24,11,18,24};
    for (size_t i=0;i<actors.getEnemies().size();++i) {
        auto enemy=actors.getEnemies()[i];
        require(enemy.getMaxHp()==expected[i] && enemy.getHp()==expected[i],
                "stage changes only affect future hounds and rays");
        enemy.receiveShot(1,false);
        require(enemy.getHp()==expected[i]-1,"late enemies still take full damage per shot");
    }
    actors.clear();
    actors.setPressureStage(4);
    actors.setArenaDefinition(std::make_shared<ArenaDefinition>(ArenaDefinition::starryCrystal()));
    require(actors.spawn(EnemyType::ForkHound,{}) && actors.getEnemies().front().getHp()==9,
            "reinforcement tuning is exclusive to Crystal survival");
}

void lateCenserIntercept() {
    using namespace crystalCombat;
    auto arena=std::make_shared<ArenaDefinition>();
    arena->minXZ={-30,-30};arena->maxXZ={30,30};
    arena->encounterProfile=EncounterProfile::CrystalSurvival;
    auto map=floorMap();
    auto body=[](glm::vec3 feet){return AABB(feet+glm::vec3(-.3f,0,-.3f),feet+glm::vec3(.3f,1.8f,.3f));};
    auto windup=[&](float x,unsigned stage) {
        const glm::vec3 feet(x,0,0);
        Enemy actor({x,6,-20},CenserHp,EnemyType::HangingCenser);
        actor.setArenaDefinition(arena);
        actor.setPressureStage(stage);
        actor.setAttackContext(true,{5,0,0},body(feet));
        actor.update(.01f,feet,&map);
        require(countActions(actor,EnemyAction::Kind::Windup)==1,"intercept still opens the normal warning");
        return actor;
    };
    requireNear(windup(0,2).getLockedTarget().x,0,.001f,"earlier censer fire targets the current position");
    requireNear(windup(21,4).getLockedTarget().x,21,.001f,"no prediction beyond the playable rim");
    auto actor=windup(0,4);
    const auto landing=actor.getLockedTarget();
    requireNear(landing.x,5*(CenserWindup+VolleyTime),.001f,"steady movement projects through warning and travel");
    auto interrupted=actor;
    for(int i=0;i<3;++i) interrupted.receiveShot(1,true);
    interrupted.update(1.3f,{},&map);
    require(countActions(interrupted,EnemyAction::Kind::Interrupt)==1 &&
            countActions(interrupted,EnemyAction::Kind::Release)==0,"intercept remains interruptible in three hits");
    actor.setAttackContext(true,{-5,0,0},body({-5,0,0}));
    actor.update(1.18f,{-5,0,0},&map);
    require(actor.getAttackPhase()==AttackPhase::Windup && actor.getLockedTarget()==landing,
            "reversing direction cannot drag the rings or shorten the warning");
    actor.update(.04f,{-5,0,0},&map);
    require(countActions(actor,EnemyAction::Kind::Release)==1 && actor.actions().front().target==landing,
            "the release uses the exact advertised landing");
    EnemyProjectileSystem volley;
    const auto origin=actor.actions().front().position;
    require(volley.spawnVolley(origin,landing,7),"spawn three real intercept projectiles");
    auto missed=volley;
    require(missed.update(1.05f,&map,body({0,0,0})).empty(),"changing course avoids the locked pattern");
    require(volley.update(.95f,&map,body(landing)).empty() &&
            !volley.update(.10f,&map,body(landing)).empty(),"a runner at the actual landing is hit only on impact");
    const auto sideRing=volleyTargets(landing)[1];
    arena->obstacles.push_back({sideRing-glm::vec3(.1f),sideRing+glm::vec3(.1f,2,.1f)});
    requireNear(windup(0,4).getLockedTarget().x,0,.001f,"each side ring must land on unobstructed ground");
    arena->obstacles.clear();
    require(map.addBrush(box({4,0,-1},{5,3,1})),"add a wall across the projected lane");
    requireNear(windup(0,4).getLockedTarget().x,0,.001f,"do not project the player's path through a wall");

    // The group, rather than each individual, budgets predictions. A stage
    // change or brief input reversal cannot start a simultaneous volley.
    auto open=floorMap();
    EnemyManager group;
    group.setArenaDefinition(arena);
    for (bool reverse:{false,true}) {
        group.clear();group.setPressureStage(4);
        for(float x:{-9.f,-3.f,3.f,9.f}) require(group.spawn(EnemyType::HangingCenser,{x,6,-20}),"spawn censer group");
        int starts=0;
        for(int tick=0;tick<100;++tick) {
            const glm::vec3 feet((reverse && tick>60 ? 120-tick : tick)*5.f/60.f,0,0);
            const auto bounds=body(feet);
            group.update(1.f/60,feet,&open,&bounds);
            for(const auto& action:group.actions()) if(action.kind==EnemyAction::Kind::Windup) {
                ++starts;
                const bool predicted=std::abs(action.target.x-feet.x)>5.f;
                require(predicted==(starts==4 && !reverse),"only one in four stable late windups leads the runner");
            }
        }
        require(starts==4,"all four censers can still begin their attacks");
    }
}

void censerGlandAndBurst() {
    auto map=floorMap();
    Enemy censer({0,6,-20},24,EnemyType::HangingCenser);
    const glm::vec3 player(0,0,0);
    censer.update(.05f,player,&map);
    require(censer.getAttackPhase()==AttackPhase::Windup,"censer opens in range and sight");
    const auto mouth=crystalCombat::CenserMouthOffset;
    requireNear(censer.getDimensions().y,8.4f,.001f,"censer shell is 8.4 metres tall");
    const glm::vec3 core=censer.getPosition()+glm::vec3(0,mouth.y,0)+censer.getHeading()*mouth.z;
    bool gland=false;float t=0;
    require(censer.intersectShot({0,1.65f,0},core,t,gland) && gland,"ADS line from ground sees exposed core");
    bool offsetHit=false;
    require(censer.intersectShot({.52f,1.65f,0},core+glm::vec3(.52f,0,0),t,offsetHit) && offsetHit,
            "enlarged exposed sac accepts an off-centre shot outside its old radius");
    bool behind=true;
    require(censer.intersectShot(core-censer.getHeading()*4.f,core,t,behind) && !behind,"back shell conceals weakpoint");
    censer.receiveShot(1,gland);censer.receiveShot(1,gland);
    require(censer.getInterruptHits()==2 && censer.getAttackPhase()==AttackPhase::Windup,"two hits leave window open");
    auto released=censer;
    released.update(1.4f,player,&map);
    require(countActions(released,EnemyAction::Kind::Release)==1,"two core hits do not cancel release");
    for(const auto& a:released.actions()) if(a.kind==EnemyAction::Kind::Release)
        require(glm::distance(a.position,core)<.001f,"crystals emerge from the scaled mouth");
    censer.receiveShot(1,true);
    censer.update(.35f,player,&map);
    require(countActions(censer,EnemyAction::Kind::Interrupt)==1 && countActions(censer,EnemyAction::Kind::Release)==0,
            "third gland hit cancels volley exactly once and body drops");
    const auto lowered=censer.getPosition();
    requireNear(lowered.y,5.f,.01f,"interrupted censer drops one metre from its actual windup height");
    censer.update(.8f,player,&map);
    require(censer.getAttackPhase()==AttackPhase::Interrupted && glm::distance(lowered,censer.getPosition())<.001f,
            "censer holds its dropped position for the interrupt stun");
    censer.update(1.5f,player,&map);
    const auto raised=censer.getPosition();
    require(censer.getAttackPhase()==AttackPhase::Recovery && raised.y>lowered.y+.65f &&
            glm::length(glm::vec2(raised.x-lowered.x,raised.z-lowered.z))>1.f,
            "recovery restores altitude during ordinary lateral drift");
    censer.update(1.4f,player,&map);
    require(countActions(censer,EnemyAction::Kind::Windup)==0,"three-second cooldown prevents early reopening");
    censer.update(.3f,player,&map);
    require(censer.getAttackPhase()==AttackPhase::Windup,"censer can reopen when drift cooldown has elapsed");
    const auto fixed=censer.getPosition();
    censer.update(.4f,player,&map);
    require(glm::distance(fixed,censer.getPosition())<.001f,"open sac stays steady under ADS");
    Enemy waiting({0,6,-20},24,EnemyType::HangingCenser);
    waiting.setAttackContext(false,{},AABB({-.3f,0,-.3f},{.3f,1.8f,.3f}));
    float low=6,high=6;
    for(int frame=0;frame<300;++frame) {
        waiting.update(1.f/60,player,&map);
        low=std::min(low,waiting.getPosition().y);high=std::max(high,waiting.getPosition().y);
    }
    require(high-low>.28f && waiting.getAttackPhase()==AttackPhase::Approach,
            "waiting censer bobs at its real collision root while a heavy slot is unavailable");
    auto perch=floorMap();
    require(perch.addBrush(box({-.7f,0,-20.7f},{.7f,5.6f,-19.3f})),"add cover beneath hovering censer");
    Enemy overCover({0,6,-20},24,EnemyType::HangingCenser);
    overCover.update(.05f,player,&perch);
    for(int shot=0;shot<3;++shot) overCover.receiveShot(1,true);
    overCover.update(.65f,player,&perch);
    require(overCover.getAttackPhase()==AttackPhase::Interrupted && overCover.getPosition().y>=5.55f &&
            overCover.getPosition().y<5.8f,"interrupted drop stops on solid cover instead of passing through it");
    auto dead=released;dead.takeDamage(100);dead.update(8,player,&map);
    require(dead.actions().empty(),"dead censer emits no new action");

    EnemyProjectileSystem shots;
    const AABB body({-.3f,0,-.3f},{.3f,1.8f,.3f});
    require(shots.spawnVolley(core,{0,.04f,0},127),"all three crystals are admitted together");
    require(shots.size()==3,"volley has three visible projectiles");
    const auto frozen=shots.projectiles()[0].position;
    shots.update(0,&map,body);
    require(glm::length(frozen-shots.projectiles()[0].position)==0,"volley freezes at pause");
    float damage=0;
    for(auto& hit:shots.update(1.1f,&map,body)) {
        require(hit.sourceId==127 && hit.source==DamageSource::CenserBurst,"volley preserves owner and damage source");
        damage+=hit.damage;
    }
    requireNear(damage,15,.001f,"one volley capped at fifteen actual damage");
    require(shots.size()==0,"all expired after impact");
    require(map.addBrush(box({-2,0,-1.9f},{2,15,-1.4f})),"valid cover fixture");
    shots.spawnVolley(core,{0,.04f,0},127);
    require(shots.update(1.1f,&map,body).empty(),"solid cover blocks incoming volley and splash");
    shots.spawnVolley(core,{0,.04f,0},127);shots.clear();
    require(shots.size()==0,"restart clears pending volley and its group");
}

using AscensionArena=std::shared_ptr<const ArenaDefinition>;
using Action=EnemyAction::Kind;

void crossAndDrive(const Map& map,const AscensionArena& arena) {
    for(int hz:{30,60,144}) {
        // Run across an open lane, then replay from the same approach with a
        // reversal. One pursuer should keep crossing the abandoned route.
        auto run=[&](bool advanced,bool reverse) {
            EnemyManager pack;
            pack.setArenaDefinition(arena);
            pack.setAscension(advanced);
            for(int i=-hz;i<=hz;++i) {
                if(i==0) {
                    pack.spawn(EnemyType::Chaser,{0,.015f,45});
                    pack.spawn(EnemyType::Chaser,{0,.015f,75});
                    pack.spawn(EnemyType::Chaser,{0,.015f,49});
                }
                const float t=float(i)/hz;
                const float x=6.f*(reverse && t>.25f ? .5f-t : t);
                pack.update(1.f/hz,{x,.015f,60},&map);
            }
            return pack.getEnemyPositions();
        };
        const auto running=run(true,false),baited=run(true,true),original=run(false,true);
        require(baited[0].x>2.5f && glm::distance(running[0],baited[0])<.1f,
                "the cutter runs through a reversal toward the vacated lane");
        require(running[2].x<-1.f && glm::distance(running[2],baited[2])<.1f,
                "a second cutter covers the return beside the driver, not the same exit");
        require(running[1].x-baited[1].x>.25f && std::abs(baited[1].x)<.4f &&
                std::abs(original[0].x)<.4f,"one driver responds to the turn and ENDLESS still pursues");
    }
}

void houndCrossing(const Map& map,const AscensionArena& arena) {
    for(float sign:{-1.f,1.f}) {
        EnemyManager trailing;
        trailing.setArenaDefinition(arena);
        trailing.setAscension(true);
        trailing.spawn(EnemyType::ForkHound,{0,.015f,-40});
        bool reached=false;
        for(int frame=0;frame<60*12 && !reached;++frame) {
            const float angle=1.f+frame/240.f;
            const glm::vec3 player(sign*40*std::sin(angle),.015f,-40*std::cos(angle));
            trailing.update(1.f/60,player,&map);
            reached=countActions(trailing.getEnemies().front(),Action::Windup)>0;
        }
        require(reached,"a lone hound cuts across a bend to catch either direction of circling");
    }

    for(int hz:{30,60,144}) for(bool reverse:{false,true}) {
        EnemyManager pack;
        pack.setArenaDefinition(arena);
        pack.setAscension(true);
        pack.setPressureStage(4);
        int warning=-1,hits=0;
        glm::vec3 crossing{};
        for(int i=-hz;i<2*hz;++i) {
            if(i==0) pack.spawn(EnemyType::ForkHound,{0,.015f,69});
            const bool turn=reverse && warning>=0;
            const float x=5.f*(turn ? 2*warning-i : i)/hz;
            pack.update(1.f/hz,{x,.015f,60},&map);
            if(i<0) continue;
            const auto& hound=pack.getEnemies().front();
            for(const auto& event:pack.actions()) {
                if(event.kind==Action::Windup) {
                    warning=i;
                    crossing=event.target;
                    require(crossing.x>x+3.f,"a steady crossing runner draws a leading dash");
                }
                if(event.kind==Action::Release) {
                    require(warning>=0 && hound.getLockedTarget()==crossing,"the published crossing is fixed");
                    requireNear(float(i-warning)/hz,crystalCombat::HoundWindup,1.f/hz+.001f,
                                "a crossing keeps the ordinary dash warning");
                }
                if(event.kind==Action::Strike) ++hits;
            }
        }
        require(warning>=0 && hits==int(!reverse) && pack.getEnemies().front().getAttackPhase()==AttackPhase::Recovery,
                "a crossing dash catches steady movement once but leaves a miss exposed on reversal");
    }
}

void broodPositioning(const Map& map,const AscensionArena& arena) {
    const glm::vec3 player(0,.015f,60),start(0,.015f,40);
    for(float sign:{-1.f,1.f}) {
        EnemyManager pack;
        pack.setArenaDefinition(arena);
        pack.setAscension(true);
        pack.spawn(EnemyType::Spawner,start);
        const glm::vec3 drop=start+glm::vec3(9*sign,0,0);
        const std::vector<ShardView> shards{{1,drop,drop,9,0,2}};
        int warnings=0;
        for(int frame=0;frame<360;++frame) {
            pack.setShardSites(shards);
            pack.update(1.f/60,player,&map);
            const auto& parent=pack.getEnemies().front();
            for(const auto& e:pack.actions()) {
                if(e.type!=EnemyType::Spawner || e.kind!=Action::Windup || ++warnings!=2) continue;
                require(std::min(glm::distance(parent.getSweepStart(),drop),
                                 glm::distance(parent.getSweepEnd(),drop))<1.5f,
                        "a live drop to either side draws the next brood to its landing");
            }
        }
        require(warnings==2,"guarding a drop does not stall brood production");
    }
    EnemyManager pack;
    pack.setArenaDefinition(arena);
    pack.setAscension(true);
    pack.spawn(EnemyType::Spawner,start);
    const auto close=start+glm::vec3(0,0,2);
    for(int frame=0;frame<60;++frame) pack.update(1.f/60,close,&map);
    require(glm::distance(pack.getEnemies().front().getPosition(),close)>5.f &&
            pack.count(EnemyType::Hatchling)==0,"a rushed parent backs away before it can lay a safe brood");

    // A distant runner can return through the hatch site. One sibling waits
    // across that approach while the other leaves the parent to rush in.
    pack.clear();
    pack.setAscension(true);
    pack.spawn(EnemyType::Spawner,start);
    for(int frame=0;frame<190;++frame)
        pack.update(1.f/60,player+glm::vec3(.1f*frame-12.f,0,0),&map);
    require(pack.count(EnemyType::Hatchling)==2,"the distant runner allows a full brood");
    const auto& a=pack.getEnemies()[1];
    const auto& b=pack.getEnemies()[2];
    require(glm::distance(a.getPosition(),b.getPosition())>8.f &&
            std::min(a.getMovementSpeed(),b.getMovementSpeed())<.1f,
            "a passing player leaves the pair covering separate approaches");
}

void hatchlingSpireExit(const Map& map,const AscensionArena& arena) {
    // A short body fits on the facet lip, but the standing navigation
    // graph cannot connect this point to its next node.
    const glm::vec3 start(5.87248f,.015f,-4.8587f),player(-17.9066f,.015f,-41.3293f);
    Enemy child(start,2,EnemyType::Hatchling);
    child.setArenaDefinition(arena);
    child.setPressureStage(4);
    for(int i=0;i<60;++i) {
        child.update(1.f/30,player,&map);
        require(arena->spatialWorld->isWalkable(child.getPosition(),.4f,.83f),
                "the hatchling keeps its collision clearance on retreat");
    }
    require(glm::distance(child.getPosition(),player)<glm::distance(start,player)-3.f,
            "after leaving a stranded spire edge the hatchling resumes closing");
}

void broodLimits(const Map& map,const AscensionArena& arena) {
    using namespace crystalCombat;
    const glm::vec3 player(0,.015f,60),start(0,.015f,40);
    EnemyManager actors;
    actors.setArenaDefinition(arena);
    require(!actors.spawn(EnemyType::Spawner,start),"baseline cannot create a spawner");
    actors.setAscension(true);
    require(actors.spawn(EnemyType::Spawner,start) && !actors.spawn(EnemyType::Spawner,start),
            "only one parent can be active");
    for(float dt:{1.f/30,1.f/60,1.f/144}) {
        actors.clear();
        actors.setAscension(true);
        actors.spawn(EnemyType::Spawner,start);
        int births=0,warnings=0;
        bool split=false;
        float warning=0,lastRelease=0;
        for(int i=0;i*dt<22;++i) {
            actors.update(dt,player,&map);
            for(const auto& e:actors.actions()) {
                if(e.type==EnemyType::Spawner && e.kind==Action::Windup) {
                    warning=i*dt;
                    ++warnings;
                }
                if(e.type==EnemyType::Spawner && e.kind==Action::Release) {
                    requireNear(i*dt-warning,SpawnerWindup,dt+.001f,"each brood gets its complete warning");
                    if(lastRelease>0) requireNear(i*dt-lastRelease,SpawnerPeriod,dt+.001f,"five second brood cadence");
                    lastRelease=i*dt;
                }
                if(e.kind==Action::Hatch) {
                    ++births;
                    require(e.type==EnemyType::Hatchling && e.sourceId!=1 &&
                            glm::distance(player,e.position)>=SpawnClearance && arena->isWalkable(e.position,.4f),
                            "each child hatches on open ground away from the player");
                }
            }
            if(births==2 && !split && i*dt-lastRelease>.75f) {
                const auto& a=actors.getEnemies()[1];
                const auto& b=actors.getEnemies()[2];
                const float slow=std::min(a.getMovementSpeed(),b.getMovementSpeed());
                const float fast=std::max(a.getMovementSpeed(),b.getMovementSpeed());
                require(slow<.1f && fast>4 && glm::distance(a.getPosition(),b.getPosition())>5,
                        "one hatchling recovers from its rush while the other takes a wider lane");
                split=true;
            }
            require(actors.count(EnemyType::Hatchling)<=HatchlingCap,"no exponential growth");
        }
        require(split && births==6 && warnings==3 && actors.count(EnemyType::Chaser)==0,"at cap the parent stops warning");
        const auto first=actors.getEnemies()[1].getId(),second=actors.getEnemies()[2].getId();
        actors.damageEnemy(first,100);
        actors.update(.1f,player,&map);
        require(actors.getEnemies().front().getAttackPhase()==AttackPhase::Approach,
                "one vacancy cannot start a pair");
        actors.damageEnemy(second,100);
        actors.setPressureStage(4);
        actors.update(.1f,player,&map);
        const auto& parent=actors.getEnemies().front();
        require(parent.getAttackPhase()==AttackPhase::Windup,"two vacancies restart a warned brood");
        const auto site=parent.getSweepStart();
        actors.update(1.5f,site,&map);
        require(actors.count(EnemyType::Hatchling)==4 && actors.count(EnemyType::Chaser)==0,
                "a player crossing a locked hatch site cancels the pair, even in overtime");
    }
    actors.clear();
    require(!actors.spawn(EnemyType::Harrier,start),"clear resets the mode");
    actors.setAscension(true);
    actors.spawn(EnemyType::Spawner,start);
    actors.update(.5f,player,&map);
    const auto& parent=actors.getEnemies().front();
    const auto socket=parent.getPosition()+glm::vec3(0,SpawnerCore.y,0)+parent.getHeading()*SpawnerCore.z;
    require(!actors.displaceEnemy(parent.getId(),{3,0,0},&map),"a locked hatch location cannot be pulled");
    actors.damageEnemy(parent.getId(),2);
    require(parent.getInterruptHits()==0,"splash cannot count as a precise core hit");
    for(int i=0;i<SpawnerCoreHits;++i) {
        auto hit=actors.checkBulletHit(socket+parent.getHeading()*6.f,socket,1);
        require(hit.hit && !hit.killed && hit.id==parent.getId(),"exposed brood core can be shot from the front");
    }
    actors.update(.01f,player,&map);
    require(parent.getAttackPhase()==AttackPhase::Interrupted && countActions(parent,Action::Interrupt)==1,
            "three core hits interrupt the parent once");
    actors.update(1.1f,player,&map);
    require(actors.count(EnemyType::Hatchling)==0 && countActions(parent,Action::Interrupt)==0,
            "interrupted brood cannot release late");
    actors.update(.6f,player,&map);
    require(parent.getAttackPhase()==AttackPhase::Windup,"a surviving parent signals the next brood again");
    actors.damageEnemy(parent.getId(),100);
    actors.update(2,player,&map);
    require(actors.allEnemiesDead() && actors.actions().empty(),"killing the parent cancels all pending births");
}

void ascensionCounterplay(const Map& map,const AscensionArena& arena) {
    using namespace crystalCombat;
    const glm::vec3 player(0,.015f,60);
    for(float dt:{1.f/30,1.f/60,1.f/144}) {
        Enemy anchor({0,.015f,40},AnchorHp,EnemyType::Anchor);
        anchor.setArenaDefinition(arena);
        for(int i=0;i*dt<1 && anchor.getAttackPhase()==AttackPhase::Approach;++i) anchor.update(dt,player,&map);
        require(anchor.getAttackPhase()==AttackPhase::Windup && countActions(anchor,Action::Windup)==1,
                "anchor begins with an identifiable target");
        const auto mark=anchor.getLockedTarget();
        const float progress=anchor.getPhaseProgress();
        anchor.update(0,player,&map);
        require(progress==anchor.getPhaseProgress() && anchor.actions().empty(),"pause freezes the pulse");
        require(!anchor.displace({-2,0,0},&map),"pull cannot move a locked anchor");
        auto dead=anchor;
        dead.takeDamage(AnchorHp);
        dead.update(2,player,&map);
        require(dead.actions().empty(),"a defeated anchor cannot pulse after death");
        for(float offset:{AnchorRadius-.02f,AnchorRadius+.02f}) {
            auto pulse=anchor;
            int strikes=0,releases=0;
            for(int i=1;i*dt<2;++i) {
                pulse.update(dt,mark+glm::vec3(offset,0,0),&map);
                require(pulse.getLockedTarget()==mark,"the circle remains at its published point");
                if(countActions(pulse,Action::Release)) {
                    ++releases;
                    requireNear(i*dt,AnchorWindup,dt+.001f,"pulse waits for its full warning");
                }
                strikes+=countActions(pulse,Action::Strike);
            }
            require(strikes==int(offset<AnchorRadius) && releases==1,"only feet inside the ring take one hit");
        }

        Enemy flier({0,.015f,40},HarrierHp,EnemyType::Harrier);
        flier.setArenaDefinition(arena);
        flier.setPlayerFacing({0,0,-1});
        for(int i=0;i*dt<5 && flier.getAttackPhase()==AttackPhase::Approach;++i) flier.update(dt,player,&map);
        const auto start=flier.getSweepStart(),end=flier.getSweepEnd();
        require(flier.getAttackPhase()==AttackPhase::Windup && std::abs(start.x)>2.f && start.y>2.6f &&
                glm::dot(glm::normalize(start-player),glm::vec3(0,0,-1))<.22f && end.y<.1f,
                "frontal harrier approaches a side or rear angle before signaling its dive");
        auto interrupted=flier;
        for(int i=0;i<HarrierInterruptHits;++i) interrupted.receiveShot(1,false);
        interrupted.update(1.3f,player,&map);
        require(interrupted.getAttackPhase()==AttackPhase::Interrupted &&
                countActions(interrupted,Action::Interrupt)==1 && !countActions(interrupted,Action::Strike),
                "direct return fire interrupts a dive before takeoff");
        for(bool dodge:{false,true}) {
            auto dive=flier;
            int strikes=0,releases=0;
            const auto feet=player+glm::vec3(dodge?HarrierRadius+.04f:0.f,0,0);
            for(int i=1;i*dt<1.7f;++i) {
                dive.update(dt,feet,&map);
                if(dive.getAttackPhase()==AttackPhase::Attack)
                    require(!dive.displace({1,0,0},&map),"knockback cannot move a committed trajectory");
                if(countActions(dive,Action::Release)) {
                    ++releases;
                    requireNear(i*dt,HarrierWindup,dt+.001f,"the dive starts after its warning");
                }
                if(countActions(dive,Action::Strike)) {
                    ++strikes;
                    requireNear(i*dt,HarrierWindup+HarrierDiveTime,dt+.001f,"only landing can deal damage");
                }
            }
            require(releases==1 && strikes==int(!dodge) && dive.getPosition()==end &&
                    dive.getAttackPhase()==AttackPhase::Recovery,"sidestep beats the dive and leaves it exposed");
        }
    }

    // A reachable path around a real facet of the central spire. Both ends
    // are inside the pulse radius, but the final point is behind cover.
    const glm::vec3 mark(5.7077f,.015f,-6.566f),turn(8.9f,.015f,-3.8f),safe(4.8612f,.015f,-4.0073f);
    require(arena->hasClearPath(mark,turn,.34f) && arena->hasClearPath(turn,safe,.34f) &&
            glm::distance(mark,safe)<AnchorRadius,"the player can round the actual spire corner");
    Enemy shielded({15.5486f,.015f,-17.8866f},AnchorHp,EnemyType::Anchor);
    shielded.setArenaDefinition(arena);
    shielded.update(.5f,mark,&map);
    auto exposed=shielded;
    exposed.update(1.5f,mark,&map);
    int pulses=0,hits=0;
    for(int i=1;i<=150;++i) {
        auto feet=i<=60 ? glm::mix(mark,turn,i/60.f) : glm::mix(turn,safe,std::min(1.f,(i-60)/60.f));
        shielded.update(.01f,feet,&map);
        pulses+=countActions(shielded,Action::Release);
        hits+=countActions(shielded,Action::Strike);
    }
    require(countActions(exposed,Action::Strike)==1 && pulses==1 && !hits,
            "actual crystal cover between the marker and the player blocks pulse damage");
    Enemy bite({0,.015f,59},HatchlingHp,EnemyType::Hatchling);
    bite.setArenaDefinition(arena);
    bite.update(.1f,player,&map);
    require(countActions(bite,Action::Windup)==1 && !bite.isTouchingPlayer(player) &&
            !countActions(bite,Action::Strike),"hatchlings warn before biting and have no passive contact");
    auto missed=bite;
    missed.update(.45f,player+glm::vec3(0,0,1),&map);
    bite.update(.45f,player,&map);
    require(countActions(bite,Action::Strike)==1 && !countActions(missed,Action::Strike),
            "retreat escapes the short bite");
}

void harrierSpireContacts(const Map& map,const AscensionArena& arena) {
    using namespace crystalCombat;
    const float y=.015f+HarrierAltitude;
    const auto world=map.getSpatialWorld();
    auto clear=[&](const Enemy& actor) {
        const auto p=actor.getPosition(),h=actor.getHeading();
        const glm::vec3 side(h.z,0,-h.x),center(0,.625f,0);
        auto free=[&](glm::vec3 offset,float radius) {
            return !world->raycast(p+offset,p+offset+glm::vec3(0,.0001f,0),radius).hit;
        };
        if(!free(center,.6f)) return false;
        for(float sign:{-1.f,1.f}) {
            if(!free(glm::vec3(0,.69f,0)+side*(.76f*sign)-h*.14f,.34f) ||
               !free(center+h*(.58f*sign),.27f)) return false;
        }
        return true;
    };

    // The seed-42 grazing approach, with an ID giving the same flank on a fresh actor.
    const glm::vec3 start(5.725261f,y,-7.481481f);
    Enemy orbit(start,HarrierHp,EnemyType::Harrier);
    orbit.setArenaDefinition(arena);
    orbit.setId(34);
    orbit.setPlayerFacing({.828661f,0,.559751f});
    orbit.setAttackContext(false,{},{});
    require(clear(orbit),"the flanking harrier starts clear");
    orbit.update(1.f/60,{13.037678f,.015f,-5.45657f},&map);
    require(clear(orbit) && glm::distance(start,orbit.getPosition())>.1f,
            "a grazing wing must take the open sidestep instead of clipping the spire");

    Enemy pulled({9.232325f,y,3.768867f},HarrierHp,EnemyType::Harrier);
    pulled.setArenaDefinition(arena);
    require(clear(pulled) && pulled.displace({-.996964f,0,-2.309612f},&map) && clear(pulled),
            "forced movement can use the shorter clear pull beside the spire");

    // Both ends are clear. One dive grazes a facet midway, the other has
    // an obstructed climb and must use the shorter landing before signaling.
    for(int hz:{30,60,144}) for(bool climb:{false,true}) {
        const glm::vec3 from=climb ? glm::vec3(-11.721727f,y,-3.438337f) : glm::vec3(8.880811f,y,-7.345071f);
        const glm::vec3 target=climb ? glm::vec3(-7.613529f,.015f,6.326202f) : glm::vec3(9.145351f,.015f,.995184f);
        Enemy dive(from,HarrierHp,EnemyType::Harrier);
        dive.setArenaDefinition(arena);
        dive.setPlayerFacing(glm::normalize(glm::vec3(target.z-from.z,0,from.x-target.x)));
        bool locked=false,landed=false;
        for(int frame=0;frame<4*hz;++frame) {
            dive.setAttackContext(!locked,{},{});
            dive.update(1.f/hz,target,&map);
            require(clear(dive),"a committed dive and ascent must clear the spire at every step");
            locked|=dive.getAttackPhase()==AttackPhase::Windup;
            landed|=dive.getAttackPhase()==AttackPhase::Recovery;
        }
        if(climb) require(locked && landed && dive.getPosition().y>=y-.01f,
                         "the shorter dive still lands and returns to cruising height");
    }
}

void ascensionHitAndStats(const Map& map,const AscensionArena& arena) {
    EnemyManager actors;
    actors.setArenaDefinition(arena);
    actors.setAscension(true);
    actors.spawn(EnemyType::Hatchling,{0,.015f,60});
    actors.spawn(EnemyType::Hatchling,{0,.015f,56});
    const glm::vec3 from(0,.43f,64),to(0,.43f,52);
    const auto hit=actors.checkBulletHit(from,to,1);
    require(hit.hit && !hit.killed && hit.damage==1 && hit.id==1 && hit.position.z>hit.center.z &&
            glm::distance(glm::mix(from,to,hit.fraction),hit.position)<.0001f,"return true contact point and actual damage");
    require(!actors.checkBulletHit(from,to,5,.5f,&hit.id,1).hit,"a wall stops piercing before the next actor");
    auto next=actors.checkBulletHit(from,to,10,1.f,&hit.id,1);
    require(next.killed && next.damage==2 && next.id==2 && !actors.damageEnemy(2,10).hit,
            "piercing skips a surviving target and cannot count an overkill twice");
    require(actors.displaceEnemy(hit.id,{10,2,0},&map) && actors.getEnemies().front().getPosition().x<=3.f,
            "knockback is horizontal and bounded");
    RunStats stats;
    stats.beginRun(42,1);
    stats.setAscension(true);
    stats.recordHatch();
    stats.recordHealing(4);
    stats.recordHealing(-7);
    stats.recordKill(EnemyType::Hatchling);
    for(auto type:{EnemyType::Anchor,EnemyType::Harrier,EnemyType::Hatchling})
        stats.recordDamage(2,damageSourceForStrike(type));
    stats.recordFatalSource(DamageSource::HatchlingBite);
    const auto& report=stats.snapshot();
    require(report.hatchlingsSpawned==1 && report.healingReceived==4 &&
            report.damageBySource[size_t(DamageSource::AnchorPulse)]==2 &&
            report.damageBySource[size_t(DamageSource::HarrierDive)]==2 &&
            report.lastDamageSource==report.fatalSource && report.fatalSource==DamageSource::HatchlingBite &&
            stats.formatRunResult().find("\"hatchling\":1")!=std::string::npos,
            "kills, healing, hatch counts and all new damage channels retain their causes");
    stats.endRun(RunEndReason::PlayerDied);
    stats.beginRun(42,2);
    require(!stats.snapshot().ascension && stats.snapshot().hatchlingsSpawned==0 &&
            stats.formatRunResult().find("hatchling")==std::string::npos,"reset restores the baseline log schema");
}

void ascensionEnemies() {
    Map map;
    require(map.loadFromFile("res/maps/starry_crystal_arena.json"),"load Crystal for ascension combat");
    const auto arena=std::make_shared<ArenaDefinition>(ArenaDefinition::fromMap(map));
    crossAndDrive(map,arena);
    houndCrossing(map,arena);
    broodPositioning(map,arena);
    hatchlingSpireExit(map,arena);
    broodLimits(map,arena);
    ascensionCounterplay(map,arena);
    harrierSpireContacts(map,arena);
    ascensionHitAndStats(map,arena);
}
}
void runEnemyCombatTests() {
    crystalGroundContacts();
    houndUnderSpire();
    crystalSweepOcclusion();
    raySpireRetreat();
    ascensionEnemies();
    lateCrystalReinforcements(); lateCenserIntercept(); crystalStressCrowd();
    crystalAttacks(); scaledFlyingBodies(); lockedHoundAndBlockedLane(); houndFlankFacing(); houndWaypointCache(); lateHoundEntry(); latePursuit(); sharedHeavySchedule(); censerGlandAndBurst();
    sentryTiming(); sentryVisibility(); sentryFrameRates(); projectileSweeps();
    chaserNavigation(); crystalChaserContact(); chaserEdgeNavigation(); chaserCoverTopNavigation();
}
