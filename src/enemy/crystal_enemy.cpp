#include "enemy/enemy.h"
#include "enemy/crystal_combat.h"
#include "enemy/enemy_geometry.h"
#include "game/arena_definition.h"
#include <glm/gtc/constants.hpp>
#include <algorithm>
#include <cmath>

namespace silic2 {
namespace {
using V=glm::vec3;
V flat(V v) { v.y=0; return v; }
V unit(V v,V fallback={0,0,1}) {
    const float length=glm::length(v);
    return length>.0001f ? v/length : fallback;
}
V side(V forward) { return {forward.z,0,-forward.x}; }
// Both locomotion and planted windup turn the physical body. The same heading
// reaches the model, directional hit volumes and the eventual dash.
V turnHound(V current,V target,float maxTurn,float flank) {
    const float across=glm::dot(side(current),target), along=glm::dot(current,target);
    float angle=std::atan2(across,along);
    if(along<0 && std::abs(across)<.000001f) angle=flank*glm::pi<float>();
    if(std::abs(angle)<=maxTurn) return target;
    angle=std::copysign(maxTurn,angle);
    return unit(current*std::cos(angle)+side(current)*std::sin(angle),current);
}
constexpr V up(float amount) { return {0,amount,0}; }
V rotateZ(V point,V pivot,float angle) {
    const V p=point-pivot;const float c=std::cos(angle),s=std::sin(angle);
    return pivot+V(c*p.x-s*p.y,s*p.x+c*p.y,p.z);
}
float eased(float t) {t=std::clamp(t,0.f,1.f);return t*t*(3-2*t);}
bool activePhase(AttackPhase p) { return p==AttackPhase::Windup || p==AttackPhase::Attack; }
float floorAt(const std::shared_ptr<const ArenaDefinition>& arena) { return arena ? arena->floorY : 0; }
// Flying actors stay over the authored circular fighting floor, including where its
// low rim doesn't physically extend up to their cruising height.
glm::vec2 flightExtent(const ArenaDefinition& arena,float margin,bool aboveRim=false) {
    auto half=(arena.maxXZ-arena.minXZ)*.5f;
    if(!aboveRim && arena.encounterProfile==EncounterProfile::CrystalSurvival)
        half=glm::min(half,glm::vec2(crystalCombat::CrystalFlightRadius));
    return glm::max(half-glm::vec2(margin),glm::vec2(1));
}
bool insideFlightFootprint(V target,const ArenaDefinition* arena,float margin,bool aboveRim=false) {
    if(!arena) return true;
    const glm::vec2 center=(arena->maxXZ+arena->minXZ)*.5f;
    const glm::vec2 extent=flightExtent(*arena,margin,aboveRim);
    const glm::vec2 p=(glm::vec2(target.x,target.z)-center)/extent;
    return glm::dot(p,p)<1;
}
V flightLimit(V target,const ArenaDefinition* arena,float margin) {
    if(!arena) return target;
    const glm::vec2 center=(arena->maxXZ+arena->minXZ)*.5f;
    const glm::vec2 extent=flightExtent(*arena,margin+.1f);
    glm::vec2 p=(glm::vec2(target.x,target.z)-center)/extent;
    if(glm::length(p)>1) {
        p=center+extent*glm::normalize(p);
        target.x=p.x; target.z=p.y;
    }
    return target;
}

bool fitsFlyingBody(V root,V forward,EnemyType type,const ArenaDefinition* arena) {
    using namespace crystalCombat;
    if(type!=EnemyType::VeilRay) return insideFlightFootprint(root,arena,CenserSize.x*.5f);
    const V wing=side(forward)*(RaySize.x*.5f);
    const V nose=forward*(RaySize.z*.5f);
    return insideFlightFootprint(root,arena,0) &&
           insideFlightFootprint(root-wing,arena,.12f,true) && insideFlightFootprint(root+wing,arena,.12f,true) &&
           insideFlightFootprint(root-nose,arena,.12f,true) && insideFlightFootprint(root+nose,arena,.12f,true);
}

// A veil ray can consider many strips in one tick. Wings and warnings
// only need to know whether anything intersects each proposed sweep.
bool clearRayPath(V from,V to,const Map* map,float radius=0) {
    if(map && map->getArenaLayout().encounterProfile==EncounterProfile::CrystalSurvival) {
        if(const auto world=map->getSpatialWorld()) return !world->intersectsSweep(from,to,radius);
    }
    return enemyGeometry::clear(from,to,map,radius);
}
bool clearFlightSweep(V start,V end,V forward,EnemyType type,const Map* map) {
    using namespace crystalCombat;
    if(!map) return true;
    const float scale=bodyScale(type);
    const V right=side(forward);
    auto sweep=[&](V local,float radius) {
        V offset=(local.x*right+up(local.y)+local.z*forward)*scale;
        if(type==EnemyType::VeilRay) return clearRayPath(start+offset,end+offset,map,radius*scale);
        return enemyGeometry::clear(start+offset,end+offset,map,radius*scale);
    };
    if(type==EnemyType::VeilRay) {
        // Most cruise routes have ample space. Near ground and landmarks, sweep
        // the thin wings front-to-back at their actual spans and thicknesses.
        // A solid crossing the spine's center also blocks its finite-radius sweep.
        if(glm::dot(end-start,end-start)>36.f &&
           !clearRayPath(start+up(.33f*scale),end+up(.33f*scale),map)) return false;
        if(clearRayPath(start+up(RaySize.y*.5f),end+up(RaySize.y*.5f),map,RaySize.x*.52f)) return true;
        for(float sign:{-1.f,1.f}) {
            if(!sweep({sign*.44f,.29f,-.06f},.24f) || !sweep({sign*.91f,.27f,-.12f},.24f) ||
               !sweep({sign*1.35f,.22f,-.22f},.21f) || !sweep({sign*1.63f,.16f,-.34f},.13f)) return false;
        }
        return sweep({0,.33f,0},.3f) && sweep({0,.29f,.60f},.24f) && sweep({0,.28f,-.67f},.23f);
    }
    // Sphere sweeps follow the tapered shell and tail. The low and high tips
    // keep a small world-space skin so the tail can lift off a floor or perch.
    if(!sweep({0,1.68f,-.02f},.78f) || !sweep({0,1.01f,-.18f},.52f) ||
       !sweep({0,.42f,-.16f},.18f)) return false;
    for(float height:{.16f,CenserSize.y-.16f}) {
        const V offset=up(height)-forward*(.16f*scale);
        if(!enemyGeometry::clear(start+offset,end+offset,map,.12f)) return false;
    }
    return true;
}
// A short probe catches the end of a grazing sweep, or a turn in place.
// Zero-length rays are empty. Skip the extra triangle queries away from cover.
bool clearFlightPose(V root,V forward,EnemyType type,const Map* map) {
    if(!map || map->getArenaLayout().encounterProfile!=EncounterProfile::CrystalSurvival ||
       !map->getSpatialWorld()) return true;
    const auto& layout=map->getArenaLayout();
    const float radius=type==EnemyType::VeilRay ? crystalCombat::RaySize.x*.55f : crystalCombat::CenserSize.x*.55f;
    if(layout.hasFloor && root.y>layout.floorY+.01f &&
       layout.obstacles.size()+1==map->getCollisionBrushes().size() &&
       std::none_of(layout.obstacles.begin(),layout.obstacles.end(),[&](const auto& obstacle) {
           return root.x+radius>=obstacle.min.x && root.x-radius<=obstacle.max.x &&
                  root.z+radius>=obstacle.min.z && root.z-radius<=obstacle.max.z;
       })) return true;
    return clearFlightSweep(root,root+up(.0001f),forward,type,map);
}
bool clearFlyingBody(V start,V end,V forward,EnemyType type,const Map* map) {
    return clearFlightSweep(start,end,forward,type,map) && clearFlightPose(end,forward,type,map);
}

// Exact segment/ellipsoid in the creature's local frame. The first visible
// surface owns the hit, so the far side of a shell cannot expose a weakpoint.
bool ellipsoid(V from,V to,V center,V radii,float& t) {
    const V a=(from-center)/radii, d=(to-from)/radii;
    const float dd=glm::dot(d,d), ad=glm::dot(a,d), c=glm::dot(a,a)-1;
    if(c<=0) { t=0; return true; }
    const float disc=ad*ad-dd*c;
    if(dd<1e-12f || disc<0) return false;
    t=(-ad-std::sqrt(disc))/dd;
    return t>=0 && t<=1;
}
}

glm::vec3 Enemy::getDimensions() const {
    switch(type) {
        case EnemyType::ForkHound:return crystalCombat::HoundSize;
        case EnemyType::VeilRay:return crystalCombat::RaySize;
        case EnemyType::HangingCenser:return crystalCombat::CenserSize;
        case EnemyType::Spawner:return crystalCombat::SpawnerSize;
        case EnemyType::Anchor:return crystalCombat::AnchorSize;
        case EnemyType::Harrier:return crystalCombat::HarrierSize;
        case EnemyType::Hatchling:return crystalCombat::HatchlingSize;
        case EnemyType::Sentry:return {1.2f,1,1.2f};
        default:return {.6f,1.8f,.6f};
    }
}

bool Enemy::intersectShot(V start,V end,float& fraction,bool& gland) const {
    gland=false;
    if(!enemyGeometry::segment(start,end,getAABB(),fraction)) return false;
    if(!crystalCombat::isCrystalEnemy(type) && !isAscensionEnemy(type)) return true;
    const V forward=unit(flat(heading)), right=side(forward);
    auto local=[&](V p) {
        p-=position;
        return V(glm::dot(p,right),p.y,glm::dot(p,forward))/crystalCombat::bodyScale(type);
    };
    const V a=local(start),b=local(end);
    fraction=2;
    auto hitRegion=[&](V from,V to,V c,V r,bool weak=false) {
        float time;
        if(ellipsoid(from,to,c,r,time) && time<fraction) { fraction=time; gland=weak; }
    };
    auto surface=[&](V c,V r,bool weak=false) { hitRegion(a,b,c,r,weak); };
    switch(type) {
        case EnemyType::Spawner:
            surface({0,1.23f,-.08f},{1.02f,1.22f,.91f});
            surface({0,2.44f,-.16f},{.9f,.96f,.72f});
            surface(crystalCombat::SpawnerCore,crystalCombat::SpawnerCoreRadii,phase==AttackPhase::Windup);
            break;
        case EnemyType::Anchor:
            surface({0,1.38f,0},{.91f,1.4f,.91f});
            surface({0,.43f,0},{1.25f,.43f,1.25f});
            break;
        case EnemyType::Harrier:
            surface({0,.62f,0},{.56f,.61f,.85f});
            for(float sign:{-1.f,1.f}) surface({.68f*sign,.69f,-.14f},{.42f,.24f,.55f});
            break;
        case EnemyType::Hatchling:
            surface({0,.415f,0},{.4f,.415f,.4f});
            break;
        case EnemyType::ForkHound:
            surface({0,.73f,0},{.52f,.49f,1.16f});
            surface({0,.90f,1.00f},{.34f,.32f,.40f});
            surface({0,1.02f,.38f},{.33f,.29f,.49f});
            for(float sign:{-1.f,1.f}) {
                surface({.36f*sign,.48f,.50f},{.185f,.48f,.30f});
                surface({.32f*sign,.34f,-.80f},{.16f,.34f,.27f});
            }
            break;
        case EnemyType::VeilRay: {
            const float p=getPhaseProgress();
            const float bank=phase==AttackPhase::Recovery ? .37f*std::sin(p*3.14159265f) : 0;
            const float fold=phase==AttackPhase::Windup ? .40f*eased(p*4) :
                             phase==AttackPhase::Attack ? .38f*(1-p) : 0;
            const V baseA=rotateZ(a,{0,.31f,0},-bank),baseB=rotateZ(b,{0,.31f,0},-bank);
            surface({0,.32f,0},{.29f,.32f,.95f});
            for(float sign:{-1.f,1.f}) {
                V pivot={sign*.13f,.36f,.05f};
                V a1=rotateZ(baseA,pivot,-sign*fold),b1=rotateZ(baseB,pivot,-sign*fold);
                hitRegion(a1,b1,{sign*.55f,.29f,-.08f},{.55f,.19f,.51f});
                pivot={sign*.85f,.25f,-.10f};
                V a2=rotateZ(a1,pivot,-sign*fold*.24f),b2=rotateZ(b1,pivot,-sign*fold*.24f);
                hitRegion(a2,b2,{sign*1.08f,.24f,-.16f},{.45f,.19f,.34f});
                hitRegion(a2,b2,{sign*1.49f,.18f,-.29f},{.27f,.17f,.16f});
            }
            break;
        }
        case EnemyType::HangingCenser: {
            surface({0,1.71f,-.02f},{.78f,.69f,.76f});
            surface({0,1.02f,-.25f},{.60f,.57f,.44f});
            surface({0,.46f,-.25f},{.18f,.46f,.18f});
            for(float sign:{-1.f,1.f}) surface({.5f*sign,1.07f,.33f},{.26f,.48f,.35f});
            const V mouth=crystalCombat::CenserMouth,normal=unit({0,-.4f,.92f});
            const V lipUp=glm::cross(normal,V(1,0,0));
            auto apertureSpace=[&](V v){v-=mouth;return V(v.x,glm::dot(v,lipUp),glm::dot(v,normal));};
            V u=apertureSpace(a),v=apertureSpace(b);
            if(phase==AttackPhase::Windup) {
                // Three hinged petals fold back outside the sac. A grazing
                // shot meets their thick roots before reaching the sac.
                for(int i=0;i<3;++i) {
                    const float angle=1.5707963f+i*2.0943951f;
                    const V radial(std::cos(angle),std::sin(angle),0);
                    const V tangent(-radial.y,radial.x,0);
                    auto petal=[&](V x){return V(glm::dot(x,tangent),glm::dot(x,radial),x.z);};
                    hitRegion(petal(u),petal(v),{0,.45f,-.09f},{.22f,.17f,.19f});
                }
                hitRegion(u,v,{0,0,0},{.30f,.29f,.14f},glm::dot(unit(a-b),normal)>.18f);
            } else hitRegion(u,v,{0,0,.07f},{.4f,.4f,.18f});
            break;
        }
        default:break;
    }
    return fraction<=1;
}

void Enemy::receiveShot(int amount,bool gland) {
    if(amount<=0 || isDead()) return;
    takeDamage(amount);
    if(!isDead() && phase==AttackPhase::Windup &&
       (type==EnemyType::Harrier || (type==EnemyType::Spawner && gland))) {
        const int limit=type==EnemyType::Harrier ? crystalCombat::HarrierInterruptHits : crystalCombat::SpawnerCoreHits;
        if(++glandHits==limit) {
            setPhase(AttackPhase::Interrupted,crystalCombat::AscensionStagger);
            reportInterrupt=true;
        }
    }
    if(!isDead() && gland && type==EnemyType::HangingCenser && phase==AttackPhase::Windup) {
        if(++glandHits==crystalCombat::GlandHitLimit) {
            interruptHeight=position.y;
            setPhase(AttackPhase::Interrupted,crystalCombat::InterruptTime);
            reportInterrupt=true;
        }
    }
}
bool Enemy::displace(V displacement,const Map* map) {
    if(isDead() || activePhase(phase) || phase==AttackPhase::Interrupted ||
       type==EnemyType::Sentry || type==EnemyType::Anchor ||
       (type==EnemyType::Harrier && phase==AttackPhase::Recovery)) return false;
    displacement.y=0;
    const float length=glm::length(displacement);
    if(!std::isfinite(length) || length<.001f) return false;
    if(length>3.f) displacement*=3.f/length;
    const V size=getDimensions();
    for(int attempt=0;attempt<4;++attempt,displacement*=.5f) {
        const auto end=position+displacement;
        if(type==EnemyType::VeilRay || type==EnemyType::HangingCenser) {
            if(!fitsFlyingBody(end,heading,type,arenaDefinition.get()) ||
               !clearFlyingBody(position,end,heading,type,map)) continue;
        } else if(type==EnemyType::Harrier) {
            if(!insideFlightFootprint(end,arenaDefinition.get(),size.x*.5f) ||
               !clearHarrierPath(position,end,heading,map)) continue;
        } else {
            const float radius=size.x*.5f;
            if(map && map->getSpatialWorld()) {
                if(!map->getSpatialWorld()->canTraverse(position,end,radius,size.y)) continue;
            } else if(!enemyGeometry::clear(position+up(size.y*.5f),end+up(size.y*.5f),map,radius)) continue;
        }
        position=end;
        navigationRefresh=0;
        return true;
    }
    return false;
}
void Enemy::setPhase(AttackPhase next,float duration) {
    phase=next;phaseTime=0;phaseLength=duration;
}
float Enemy::getPhaseProgress() const {
    return phaseLength>0 ? std::clamp(phaseTime/phaseLength,0.f,1.f) : 0;
}
void Enemy::crystalEvent(EnemyAction::Kind kind,float damage) {
    const auto mouth=crystalCombat::CenserMouthOffset;
    auto socket=type==EnemyType::HangingCenser ? position+up(mouth.y)+heading*mouth.z : getAABB().getCenter();
    // At impact the harrier can be directly underneath the camera. Keep the
    // incoming direction available to the damage indicator.
    if(type==EnemyType::Harrier && kind==EnemyAction::Kind::Strike)
        socket=sweepStart+up(crystalCombat::HarrierSize.y*.5f);
    pendingActions.push_back({kind,id,socket,heading,type,lockedTarget,damage});
}

bool Enemy::flyToward(V target,float distance,const Map* map) {
    const float footprint=getDimensions().x*.5f;
    if(!fitsFlyingBody(target,heading,type,arenaDefinition.get()))
        target=flightLimit(target,arenaDefinition.get(),footprint);
    const V delta=target-position;
    const float length=glm::length(delta);
    if(length<.001f) return true;
    const V desired=delta*(std::min(length,distance)/length);
    // A ray retreat slides in the last clear pose until its next replan.
    const bool steering=type==EnemyType::VeilRay && !activePhase(phase) && navigationRefresh>=0;
    auto tryMove=[&](V motion,V facing) {
        if(!fitsFlyingBody(position+motion,facing,type,arenaDefinition.get()) ||
           !clearFlyingBody(position,position+motion,facing,type,map)) return false;
        position+=motion;
        heading=facing;
        return true;
    };
    const V plannedHeading=steering ? unit(flat(desired),heading) : heading;
    if(tryMove(desired,plannedHeading)) return true;
    // A wide wing cannot rotate through the crystal to face its new route.
    // Slide away in the last clear orientation until the turn fits.
    if(steering && glm::dot(plannedHeading,heading)<.999f && tryMove(desired,heading)) return true;
    if(activePhase(phase) || phase==AttackPhase::Interrupted) return false;
    // Follow the obstacle edge on a stable side until the desired heading clears.
    for(float sign:{(id&1)?1.f:-1.f,(id&1)?-1.f:1.f}) {
        const V turn=side(unit(flat(desired),heading))*sign;
        const V tangent=turn*glm::length(desired);
        if(tryMove(tangent,steering ? turn : heading) || (steering && tryMove(tangent,heading))) return false;
    }
    return false;
}

void Enemy::driftCenser(float dt,V player,const Map* map) {
    using namespace crystalCombat;
    const V toPlayer=flat(player-position);
    const float distance=glm::length(toPlayer);
    const V toward=unit(toPlayer,heading);
    if(toward!=heading && clearFlightPose(position,toward,type,map)) heading=toward;
    V velocity=side(heading)*((id%2 ? 1.f : -1.f)*CenserOrbitSpeed);
    if(distance>CenserMaxRange) velocity=heading*CenserCruise;
    else if(distance<CenserMinRange) velocity=-heading*CenserDrift;
    driftTime+=dt;
    const float bob=CenserBobHeight*std::sin(driftTime*CenserBobRate+float(id%8)*.785398f);
    const float lift=std::clamp(flightAltitude+bob-position.y,-CenserLiftSpeed*dt,CenserLiftSpeed*dt);
    const V step=velocity*dt+up(lift);
    flyToward(position+step,glm::length(step),map);
}

void Enemy::moveHound(V target,float dt,const Map* map) {
    using namespace crystalCombat;
    const float radius=.56f;
    const auto floor=map ? enemyGeometry::crystalFloor(*map) : std::nullopt;
    if(arenaDefinition && !enemyGeometry::clear(position+up(.8f),target+up(.8f),map,radius)) {
        navigationRefresh-=dt;
        // A failed route returns the origin. It must also respect the retry
        // interval, instead of triggering a full search every motion substep.
        const float remaining=glm::length(flat(navigationTarget-position));
        if(navigationRefresh<=0 || (remaining<.4f && (!floor || remaining>.01f))) {
            const auto world=map ? map->getSpatialWorld() : nullptr;
            if(floor && world && !world->isWalkable(position,radius)) {
                // The graph assumes standing clearance. A shorter hound can
                // move under a facet where no graph edge can start. Probe a
                // short return to open ground with its actual motion solver.
                const V ahead=unit(flat(target-position),heading);
                const V lateral=side(ahead)*(id%2 ? 1.f : -1.f);
                navigationTarget=position;
                for(V path:{ahead,ahead+lateral,ahead-lateral,lateral,-lateral,
                            lateral-ahead,-lateral-ahead,-ahead}) {
                    const V exit=position+unit(path)*1.5f;
                    if(!world->isWalkable(exit,radius)) continue;
                    const auto retreat=world->moveActor(position,exit-position,radius,getDimensions().y,
                                                        true,.3f,floor);
                    if(retreat.grounded && glm::distance(retreat.position,exit)<.02f) {
                        navigationTarget=exit;
                        break;
                    }
                }
            } else navigationTarget=arenaDefinition->nextWaypoint(position,target,radius);
            navigationRefresh=.2f;
        }
        target=navigationTarget;
    }
    V delta=flat(target-position);
    if(glm::length(delta)<.01f) return;
    const V course=unit(delta,heading);
    heading=turnHound(heading,course,glm::radians(330.f)*dt,id%2 ? 1.f : -1.f);
    // Plant the feet to pivot instead of advancing away from a close waypoint.
    const float speed=HoundApproach*std::max(0.f,glm::dot(heading,course));
    const V desired=heading*std::min(speed*dt,glm::length(delta));
    if(map && map->getSpatialWorld())
        position=map->getSpatialWorld()->moveActor(position,desired,radius,getDimensions().y,true,
                                                  .3f,floor).position;
    else position+=resolveHorizontalCollision(desired,map);
}

V Enemy::findHoundEntry(V player,V forward,float flank,const Map* map) const {
    using namespace crystalCombat;
    const V away=-forward, tangent=side(forward)*flank;
    float best=1.e9f;
    const float orbitRadius=(HoundMinRange+HoundMaxRange)*.5f;
    V target=player+tangent*orbitRadius;
    for(V radial:{away,tangent,unit(away+tangent),unit(tangent-away),-tangent,
                  unit(away-tangent),unit(-tangent-away),-away}) {
        V entry=player+radial*orbitRadius;
        entry.y=position.y;
        if(arenaDefinition && !arenaDefinition->isWalkable(entry,.56f)) continue;
        // The entry must provide room on both sides of the player, including
        // the overshoot. At the rim this naturally picks a tangential run.
        if(!enemyGeometry::clear(entry+up(.8f),entry+up(.8f)-radial*DashLength,map,.56f)) continue;
        float cost=glm::length(flat(entry-position));
        if(!enemyGeometry::clear(position+up(.8f),entry+up(.8f),map,.56f)) cost+=20.f;
        if(cost<best) { best=cost;target=entry; }
    }
    return target;
}

bool Enemy::takeHoundLane(float dt,V player,const Map* map) {
    using namespace crystalCombat;
    planCooldown-=dt;
    if(followLane(dt,HoundApproach,map)) return true;
    const auto offset=flat(position-player);
    const float distance=glm::length(offset);
    if(planCooldown>0 || (attackPermit && distance<=HoundMaxRange)) return false;
    const bool guard=role==PackRole::Guard;
    const auto across=side(unit(runnerVelocity,playerFacing));
    const float flank=std::copysign(1.f,glm::dot(across,offset));
    // A circling runner can outrun the outside arc indefinitely. Cut the
    // bend toward its inside edge. A partner waits on the return shoulder.
    const float ahead=std::clamp(distance/HoundApproach,.7f,3.25f);
    const float sideSign=!guard && std::abs(runnerTurn)>.1f ? std::copysign(1.f,runnerTurn) : flank;
    const auto goal=player+runnerOffset(guard ? -.7f : ahead)+across*(sideSign*7.5f);
    if(!startLane(goal,HoundApproach,guard ? 1.1f : .85f,guard ? .6f : 0.f)) {
        planCooldown=.4f;
        return false;
    }
    planCooldown=guard ? 2.35f : .9f;
    hasFlankTarget=false;
    return followLane(dt,HoundApproach,map);
}

bool Enemy::chooseCrossing(V player,const Map* map) {
    using namespace crystalCombat;
    if(!crossingReady || role!=PackRole::Cut || glm::length(runnerVelocity)<3.5f) return false;
    // Estimate the meeting point once, including the full warning and the
    // run from the planted feet. A crossing gets no post-warning tracking.
    V aim=player;
    for(int i=0;i<3;++i)
        aim=player+runnerOffset(HoundWindup+glm::length(flat(aim-position))/DashSpeed);
    const auto delta=flat(aim-position);
    const float distance=glm::length(delta);
    if(distance<HoundMinRange || distance>DashLength ||
       !enemyGeometry::clear(player+up(.65f),aim+up(.65f),map,.3f) ||
       !enemyGeometry::clear(position+up(.8f),position+up(.8f)+delta*(DashLength/distance),map,.56f))
        return false;
    lockedTarget=aim;
    return true;
}

void Enemy::approachCrystal(float dt,V player,const Map* map) {
    using namespace crystalCombat;
    approachTime+=dt;
    const V toPlayer=flat(player-position);
    const float distance=glm::length(toPlayer),flank=(id%2 ? 1.f : -1.f);
    const V forward=unit(toPlayer,heading), lateral=side(forward)*flank;
    const float ground=floorAt(arenaDefinition);
    if(type==EnemyType::ForkHound) {
        if((role==PackRole::Cut || role==PackRole::Guard || lane.travel>0) &&
           takeHoundLane(dt,player,map)) return;
        const bool inRange=distance>=HoundMinRange && distance<=HoundMaxRange;
        const bool clearLane=distance<=HoundMaxRange &&
            enemyGeometry::clear(position+up(.8f),position+up(.8f)+forward*DashLength,map,.56f);
        if(attackPermit && approachTime>=.30f && inRange && clearLane) {
            hasFlankTarget=false;
            lockedDirection=heading;
            lockedTarget=player;
            crossingDash=chooseCrossing(player,map);
            setPhase(AttackPhase::Windup,HoundWindup);
            crystalEvent(EnemyAction::Kind::Windup);
        } else {
            // Maintain one continuous flanking course on either side of the
            // attack range. The minimum dash distance only gates the attack.
            const float orbitRadius=(HoundMinRange+HoundMaxRange)*.5f;
            V target=position+forward*(distance-orbitRadius)+lateral*3.5f+flat(playerVelocity)*.18f;
            if(pressureStage>=4 && distance>HoundMaxRange && arenaDefinition &&
               arenaDefinition->encounterProfile==EncounterProfile::CrystalSurvival) {
                // Fan out on each hound's existing side at up to 45 degrees.
                // Narrow the arc for a fleeing player so we still close in.
                const float retreat=glm::dot(playerVelocity,forward);
                const float width=std::clamp(2.f*(1.f-retreat/HoundApproach),0.f,1.f);
                const V lane=position+unit(forward+lateral*width)*std::min(7.f,distance-HoundMinRange);
                if(arenaDefinition->isWalkable(lane,.56f) &&
                   enemyGeometry::clear(position+up(.8f),lane+up(.8f),map,.56f)) target=lane;
            }
            if(distance<=HoundMaxRange) {
                const float targetRange=glm::length(flat(houndFlankTarget-player));
                if(targetRange<HoundMinRange || targetRange>HoundMaxRange ||
                   glm::length(flat(houndFlankTarget-position))<.35f) hasFlankTarget=false;
                // A dash past a rim player can end with clear sight inward
                // while the outward flanking course itself leaves the floor.
                if(!hasFlankTarget && (!clearLane || (arenaDefinition && !arenaDefinition->isWalkable(target,.56f)))) {
                    houndFlankTarget=findHoundEntry(player,forward,flank,map);
                    hasFlankTarget=true;
                }
                if(hasFlankTarget) target=houndFlankTarget;
            } else hasFlankTarget=false;
            moveHound(target,dt,map);
        }
        return;
    }
    flightAltitude=ground+(type==EnemyType::VeilRay ? RayAltitude : CenserAltitude);
    const float takeoffTolerance=type==EnemyType::HangingCenser ? CenserBobHeight+.04f : .12f;
    if(position.y<flightAltitude-takeoffTolerance) {
        flyToward({position.x,flightAltitude,position.z},dt*FlightRise,map);
        return;
    }
    if(type==EnemyType::HangingCenser) {
        // Keep the last legal orientation and drift off the spire before
        // opening the mouth. Turning into it would block every later sweep.
        if(!clearFlightPose(position,forward,type,map)) {
            const V outward=unit(flat(position-map->getEnvironment().landmarkPosition),-forward);
            flyToward(position+outward*CenserDrift*dt,CenserDrift*dt,map);
            return;
        }
        heading=forward;
        if(attackPermit && distance>=CenserMinRange && distance<=CenserMaxRange &&
           enemyGeometry::clear(position+up(CenserMouthOffset.y)+heading*CenserMouthOffset.z,player+up(.85f),map,.12f)) {
            lockedTarget=player;lockedTarget.y=ground+.04f;
            // The group grants nonzero lead only to an occasional late volley.
            // Commit once, before the three rings appear. A blocked lane or
            // invalid landing falls back to the ordinary, stationary pattern.
            if(pressureStage>=3 && arenaDefinition && arenaDefinition->encounterProfile==EncounterProfile::CrystalSurvival &&
               glm::length(flat(playerVelocity))>3.5f) {
                const auto next=lockedTarget+flat(playerVelocity)*(CenserWindup+VolleyTime);
                const auto socket=position+up(CenserMouthOffset.y)+heading*CenserMouthOffset.z;
                bool clear=insideFlightFootprint(next,arenaDefinition.get(),2.f) &&
                    enemyGeometry::clear(lockedTarget+up(.8f),next+up(.8f),map,.35f);
                for(auto target:volleyTargets(next)) {
                    if(!arenaDefinition->isWalkable(target,.2f) ||
                       !enemyGeometry::clear(socket,target+up(.35f),map,.12f)) clear=false;
                }
                if(clear) lockedTarget=next;
            }
            glandHits=0;setPhase(AttackPhase::Windup,CenserWindup);
            crystalEvent(EnemyAction::Kind::Windup);
            return;
        }
        driftCenser(dt,player,map);
        return;
    }
    auto stageRay=[&] {
        const V direction=unit(sweepEnd-sweepStart,heading);
        const V entry=flat(sweepStart)+up(flightAltitude);
        auto ready=[&] {
            return hasRayLane && glm::distance(position,entry)<RayStagingDistance &&
                   clearFlyingBody(position,entry,direction,type,map);
        };
        // Positive while blocked, negative while sliding clear.
        float& blockedFor=navigationRefresh;
        if(attackPermit && ready()) {
            heading=direction;
            lockedTarget=(sweepStart+sweepEnd)*.5f;
            setPhase(AttackPhase::Windup,RayWindup);
            crystalEvent(EnemyAction::Kind::Windup);
            rayReplanTime=blockedFor=0;
            return;
        }
        const V before=position;
        flyToward(navigationTarget,dt*RayCruise,map);
        if(blockedFor<0) return;
        if(!arenaDefinition || arenaDefinition->encounterProfile!=EncounterProfile::CrystalSurvival ||
           !map || glm::length(flat(navigationTarget-position))<1.f) {
            blockedFor=0;
            return;
        }
        // A tiny final substep of a long frame can move a few millimetres
        // without freeing the wings. Credit partial progress proportionally.
        constexpr float delay=RayWindup+SweepTime;
        if(position!=before) {
            blockedFor=std::max(0.f,blockedFor-delay*glm::distance(position,before)/.25f);
            return;
        }
        if(ready()) { blockedFor=0;return; }
        if((blockedFor+=dt)<delay) return;
        blockedFor=0;

        // Check a short diagonal slide using the last clear wing orientation.
        // Movement stays in flyToward and no lane is announced during retreat.
        constexpr float retreatDistance=RaySize.x*.4f;
        const V away=unit(flat(position-map->getEnvironment().landmarkPosition),-heading);
        const V lateral=side(away)*(id%2 ? 1.f : -1.f);
        for(V course:{away+lateral,away-lateral,away,lateral,-lateral}) {
            const V escape=position+unit(course)*retreatDistance;
            const V returnHeading=unit(flat(navigationTarget-escape),heading);
            if(fitsFlyingBody(escape,heading,type,arenaDefinition.get()) &&
               clearFlyingBody(position,escape,heading,type,map) &&
               clearFlightPose(escape,returnHeading,type,map)) {
                navigationTarget=escape;
                hasRayLane=false;
                rayReplanTime=retreatDistance/RayCruise+dt;
                blockedFor=-rayReplanTime;
                break;
            }
        }
    };
    rayReplanTime-=dt;
    if(rayReplanTime>0) {
        stageRay();
        return;
    }
    if(navigationRefresh<0) navigationRefresh=0;
    rayReplanTime=.15f;
    // Stage the run on the player's near side. A moving player crosses the
    // strip rather than spending its whole length just outrunning the ray.
    V crossing=forward;
    if(glm::length(playerVelocity)>2.f) {
        crossing=side(unit(flat(playerVelocity)));
        if(glm::dot(crossing,forward)<0) crossing=-crossing;
    }
    V middle=flat(player+playerVelocity*RayLockLead)+up(ground+.04f);
    middle=flightLimit(middle,arenaDefinition.get(),SweepWidth*.5f);
    // From this far away every possible entry is still outside windup range.
    // Cruise in short, body-checked legs until an entire attack can be staged.
    constexpr float stagingRadius=SweepLength+RayStagingDistance+9.f;
    if(glm::length(flat(middle-position))>stagingRadius) {
        hasRayLane=false;
        navigationTarget=position+unit(flat(middle-position),heading)*8.f;
        stageRay();
        return;
    }
    const V tangent=arenaDefinition ? side(unit(flat(middle)-V(
        (arenaDefinition->maxXZ.x+arenaDefinition->minXZ.x)*.5f,0,
        (arenaDefinition->maxXZ.y+arenaDefinition->minXZ.y)*.5f))) : side(crossing);
    // Try alternate strips around the crystal and rim before committing. Only
    // a checked entrance and exit can be advertised to the player.
    float best=1.e9f;
    V staging=flat(middle-crossing*(SweepLength*.5f))+up(flightAltitude);
    V bestBegin{},bestEnd{},bestDirection{};
    const V diagonal=unit(crossing+side(crossing));
    const V directions[]={crossing,-crossing,tangent,-tangent,side(crossing),-side(crossing),
                          V(1,0,0),V(-1,0,0),V(0,0,1),V(0,0,-1),diagonal,-diagonal,side(diagonal),-side(diagonal)};
    // Near a spire or rim the player may be at one end of the strip. Moving
    // the entrance and exit together preserves the full seven-section attack.
    auto consider=[&](V dir,float crossingFraction,float lateralOffset) {
            const V begin=middle+side(dir)*lateralOffset-dir*(SweepLength*crossingFraction), end=begin+dir*SweepLength;
            const V entry=flat(begin)+up(flightAltitude), exit=flat(end+dir*3.f)+up(flightAltitude);
            if(!fitsFlyingBody(entry,dir,type,arenaDefinition.get()) || !fitsFlyingBody(exit,dir,type,arenaDefinition.get())) return;
            float cost=glm::length(position-entry);
            if(cost>=best || !clearRayPath(begin+up(1.3f),end+up(1.3f),map,SweepWidth*.5f) ||
               !clearFlyingBody(entry,exit,dir,type,map)) return;
            if(!clearFlyingBody(position,entry,dir,type,map)) cost+=100;
            if(cost<best) {
                best=cost;staging=entry;bestBegin=begin;bestEnd=end;bestDirection=dir;
            }
    };
    for(float crossingFraction:{.5f,0.f,1.f}) {
        for(int i=0;i<14;++i) {
            if(i==6 && best<1.e9f) break;
            consider(directions[i],crossingFraction,0);
            if(best<RayStagingDistance) break;
        }
        if(best<1.e9f) break;
    }
    if(best==1.e9f) {
        // Against a wall the predicted player can lie along the side of the
        // warning strip. The wing and ground checks still cover the full run.
        for(int i=0;i<16;++i) {
            const float angle=i*.39269908f;
            const V dir(std::cos(angle),0,std::sin(angle));
            for(float offset:{SweepWidth*.475f,-SweepWidth*.475f})
                for(float fraction:{.5f,0.f,1.f}) consider(dir,fraction,offset);
            if(best<RayStagingDistance) break;
        }
    }
    hasRayLane=best<1.e9f;
    if(hasRayLane) {
        sweepStart=bestBegin;sweepEnd=bestEnd;
        if(!clearFlyingBody(position,staging,bestDirection,type,map)) {
            const V entry=staging;
            float shortest=1.e9f;
            // The wings must clear the last turn onto the strip as well. Look
            // for a visible intermediate point on the open side of the entry.
            for(float radius:{7.f,13.f}) for(int i=0;i<8;++i) {
                const float angle=i*.78539816f;
                const V via=entry+V(std::cos(angle),0,std::sin(angle))*radius;
                const V approach=unit(flat(via-position),heading);
                const float cost=glm::distance(position,via)+radius;
                if(cost<shortest && fitsFlyingBody(via,approach,type,arenaDefinition.get()) &&
                   clearFlyingBody(position,via,approach,type,map) &&
                   clearFlyingBody(via,entry,bestDirection,type,map)) {
                    staging=via;shortest=cost;
                }
            }
        }
    }
    navigationTarget=staging;
    stageRay();
}

void Enemy::updateWindup(float dt,V player,const Map* map) {
    using namespace crystalCombat;
    if(type==EnemyType::ForkHound && phaseTime<HoundTracking) {
        const float trackingStep=std::min(dt,HoundTracking-phaseTime);
        if(!crossingDash) lockedTarget=player;
        heading=turnHound(heading,unit(flat(lockedTarget-position),heading),glm::radians(640.f)*trackingStep,id%2 ? 1.f : -1.f);
        lockedDirection=heading;
    } else if(type==EnemyType::VeilRay) {
        flyToward(flat(sweepStart)+up(flightAltitude),dt*RayCruise,map);
    }
    phaseTime+=dt;
    if(phaseTime+.00001f<phaseLength) return;
    damageDelivered=false; nextSegment=0;
    if(type==EnemyType::HangingCenser) {
        crystalEvent(EnemyAction::Kind::Release);
        setPhase(AttackPhase::Recovery,CenserRecovery);
    } else {
        setPhase(AttackPhase::Attack,type==EnemyType::ForkHound ? DashLength/DashSpeed : SweepTime);
        crystalEvent(EnemyAction::Kind::Release);
    }
}
void Enemy::updateStrike(float dt,const Map* map) {
    using namespace crystalCombat;
    const V center=playerBounds.getCenter();
    bool blocked=false;
    if(type==EnemyType::ForkHound) {
        const V start=position, displacement=lockedDirection*(DashSpeed*dt);
        if(map && map->getSpatialWorld()) {
            auto hit=map->getSpatialWorld()->raycast(position+up(.75f),position+up(.75f)+displacement+lockedDirection*1.15f,.54f);
            blocked=hit.hit;
        }
        if(!blocked) {
            const V step=map && map->getSpatialWorld()
                ? map->getSpatialWorld()->moveActor(position,displacement,.55f,1.35f,true,
                                                    .3f,enemyGeometry::crystalFloor(*map)).position-position
                : resolveHorizontalCollision(displacement,map);
            position+=step;
            blocked=glm::dot(step,lockedDirection)<glm::length(displacement)-.015f;
        }
        const V body=up(.70f);
        AABB expanded(playerBounds.min-V(.45f,.48f,.45f),playerBounds.max+V(.45f,.48f,.45f));
        float t;
        if(!damageDelivered && enemyGeometry::segment(start+body,position+body+lockedDirection*.95f,expanded,t)
           && enemyGeometry::clear(position+body,center,map)) {
            damageDelivered=true;crystalEvent(EnemyAction::Kind::Strike,DashDamage);
        }
    } else {
        const float progress=std::min(1.f,(phaseTime+dt)/SweepTime);
        const V floorPosition=glm::mix(sweepStart,sweepEnd,progress);
        position=flat(floorPosition)+up(flightAltitude);
        while(nextSegment<SweepSegments && (nextSegment+.5f)/SweepSegments<=progress+.00001f) {
            const V direction=unit(sweepEnd-sweepStart,heading);
            const V section=sweepStart+direction*((nextSegment+.5f)*SweepLength/SweepSegments);
            const V d=flat(center-section);
            const V half=playerBounds.getSize()*.5f;
            auto projection=[&](V axis){return std::abs(axis.x)*half.x+std::abs(axis.z)*half.z;};
            if(!damageDelivered && playerBounds.min.y<section.y+1.35f &&
               std::abs(glm::dot(d,direction))<=SweepLength/(2*SweepSegments)+projection(direction) &&
               std::abs(glm::dot(d,side(direction)))<=SweepWidth*.5f+projection(side(direction)) &&
               enemyGeometry::clear(section+up(1),center,map)) {
                damageDelivered=true;crystalEvent(EnemyAction::Kind::Strike,SweepDamage);
            }
            ++nextSegment;
        }
    }
    phaseTime+=dt;
    if(blocked || phaseTime+.00001f>=phaseLength)
        setPhase(AttackPhase::Recovery,type==EnemyType::ForkHound ? DashRecovery : RayRecovery);
}
void Enemy::advanceCrystal(float dt,V player,const Map* map) {
    using namespace crystalCombat;
    if(phase==AttackPhase::Approach) { approachCrystal(dt,player,map);return; }
    if(phase==AttackPhase::Windup) { updateWindup(dt,player,map);return; }
    if(phase==AttackPhase::Attack) { updateStrike(dt,map);return; }
    if(phase==AttackPhase::Interrupted) {
        V lowered=position;lowered.y=interruptHeight-CenserDropDistance;
        const float step=CenserDropSpeed*dt;
        if(!flyToward(lowered,step,map) && map &&
           map->getArenaLayout().encounterProfile==EncounterProfile::CrystalSurvival) {
            // A sloping face can block the drop even after a legal turn.
            // Slide clear at the same speed, without extending the interrupt.
            const V outward=unit(flat(position-map->getEnvironment().landmarkPosition),-heading);
            flyToward(position+outward*step,step,map);
        }
    }
    if(phase==AttackPhase::Recovery && type==EnemyType::HangingCenser) driftCenser(dt,player,map);
    if(phase==AttackPhase::Recovery && type==EnemyType::VeilRay) {
        const float sign=id%2 ? 1.f : -1.f;
        const V turn=unit(heading+side(heading)*dt*sign,heading);
        flyToward(position+turn*RayBankSpeed,dt*RayBankSpeed,map);
    }
    phaseTime+=dt;
    if(phaseTime+.00001f>=phaseLength) {
        if(phase==AttackPhase::Interrupted) setPhase(AttackPhase::Recovery,CenserRecovery);
        else { approachTime=0;glandHits=0;setPhase(AttackPhase::Approach); }
    }
}
void Enemy::updateCrystal(float dt,V player,const Map* map) {
    if(!hasContext) playerBounds={player+V(-.30f,0,-.30f),player+V(.30f,1.8f,.30f)};
    if(reportInterrupt) { crystalEvent(EnemyAction::Kind::Interrupt);reportInterrupt=false; }
    // Use small continuous motion steps, splitting exactly at short attack
    // boundaries. A late frame must not stretch a dash or skip a needle.
    for(float left=dt;left>.000001f;) {
        float step=std::min(left,1.f/60);
        if(phaseLength>0) step=std::min(step,std::max(.00001f,phaseLength-phaseTime));
        const AttackPhase before=phase;
        advanceCrystal(step,player,map);
        if(before==AttackPhase::Approach && phase==AttackPhase::Windup) attackPermit=false;
        left-=step;
    }
    if(!hasContext) attackPermit=true;
}
}
