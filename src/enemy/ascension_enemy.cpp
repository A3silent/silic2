#include "enemy/enemy.h"
#include "enemy/crystal_combat.h"
#include "enemy/enemy_geometry.h"
#include "game/arena_definition.h"
#include <algorithm>
#include <cmath>

namespace silic2 {
namespace {
using V=glm::vec3;
using namespace crystalCombat;
using Kind=EnemyAction::Kind;
constexpr V up(float y) { return {0,y,0}; }
V flat(V v) { v.y=0;return v; }
V side(V forward) { return {forward.z,0,-forward.x}; }
V unit(V v,V fallback) {
    const float distance=glm::length(v);
    return distance>.0001f ? v/distance : fallback;
}
bool insideArena(V p,float margin,const ArenaDefinition* arena) {
    if(!arena) return true;
    const auto center=(arena->minXZ+arena->maxXZ)*.5f;
    auto half=glm::min((arena->maxXZ-arena->minXZ)*.5f,glm::vec2(CrystalFlightRadius));
    auto offset=(glm::vec2(p.x,p.z)-center)/glm::max(half-glm::vec2(margin),glm::vec2(1));
    return glm::dot(offset,offset)<1;
}
// A static floor projection makes point warnings independent of jumps and head bob.
V floorPoint(V p,const ArenaDefinition* arena) {
    p.y=(arena ? arena->floorY : 0)+.015f;
    return p;
}
bool clearSite(V site,float radius,float height,const ArenaDefinition* arena) {
    if(!arena) return true;
    if(!insideArena(site,radius,arena)) return false;
    return arena->spatialWorld ? arena->spatialWorld->isWalkable(site,radius,height)
                               : arena->isWalkable(site,radius);
}
// A dive can graze a facet between two clear ends. Enclose its swept
// cylinder in a midpoint sphere and split only near geometry. At 15 cm
// per span even the smallest proxy needs just over 1 cm extra clearance.
bool clearHarrierSpan(V a,V b,float radius,const Map* map) {
    const auto mid=(a+b)*.5f,half=(b-a)*.5f;
    const float halfSq=glm::dot(half,half);
    if(enemyGeometry::clear(mid,mid+up(.0001f),map,std::sqrt(radius*radius+halfSq))) return true;
    return halfSq>.075f*.075f && clearHarrierSpan(a,mid,radius,map) && clearHarrierSpan(mid,b,radius,map);
}
}

void Enemy::moveAscensionGround(float dt,V target,float speed,const Map* map) {
    const V size=getDimensions();
    const float radius=size.x*.5f;
    const auto world=map ? map->getSpatialWorld() : nullptr;
    target=floorPoint(target,arenaDefinition.get());
    navigationRefresh-=dt;
    if(navigationRefresh<=0) {
        navigationTarget=target;
        const auto lift=up(size.y*.5f);
        if(arenaDefinition && !enemyGeometry::clear(position+lift,target+lift,map,radius))
            navigationTarget=arenaDefinition->nextWaypoint(position,target,std::min(.65f,radius));
        // A sprint can finish under a low facet with no standing graph
        // attachment. Test a short exit using the child's own body, then
        // walk toward it normally. Failed links must not freeze the brood.
        if(type==EnemyType::Hatchling && world && arenaDefinition &&
           glm::length(flat(navigationTarget-position))<.015f && glm::length(flat(target-position))>1.f) {
            const auto outward=unit(flat(position-map->getEnvironment().landmarkPosition),-heading);
            for(const auto course:{outward,outward+side(outward),outward-side(outward)}) {
                const auto step=unit(course,outward)*1.8f;
                const auto exit=world->moveActor(position,step,radius,size.y,true,.3f,arenaDefinition->floorY);
                if(exit.grounded && glm::distance(exit.position,position+step)<.04f &&
                   world->isWalkable(exit.position,radius)) {
                    navigationTarget=exit.position;
                    break;
                }
            }
        }
        navigationRefresh=.2f+float(id%5)*.02f;
    }
    const V offset=flat(navigationTarget-position);
    const float distance=glm::length(offset);
    if(distance<.015f) return;
    heading=offset/distance;
    const auto step=unit(heading*speed+separation,heading)*std::min(distance,speed*dt);
    if(world) {
        const float floor=arenaDefinition ? arenaDefinition->floorY : 0;
        auto move=world->moveActor(position,step,radius,size.y,true,.3f,floor);
        // A route node is only guidance. Keep the full collision radius while
        // easing a broad body past the narrower graph's corners.
        if(glm::dot(flat(move.position-position),step)<.1f*glm::dot(step,step)) {
            const auto slide=side(step)*(id%2 ? 1.f : -1.f);
            const auto alternate=world->moveActor(position,slide,radius,size.y,true,.3f,floor);
            if(glm::distance(position,alternate.position)>glm::distance(position,move.position)) move=alternate;
        }
        position=move.position;
    } else position+=resolveHorizontalCollision(step,map);
}

// Reserve only the walkable part we can reach in this stride. Movement still
// passes through normal separation and collision, including after knockback.
bool Enemy::startLane(V goal,float speed,float duration,float hold) {
    const auto arena=arenaDefinition.get();
    const auto size=getDimensions();
    const float radius=size.x*.5f;
    const auto delta=flat(goal-position);
    const float travel=std::min(duration,glm::length(delta)/speed);
    const auto end=floorPoint(position+unit(delta,heading)*speed*travel,arena);
    if(!insideArena(end,radius,arena)) return false;
    if(arena && !(arena->spatialWorld ? arena->spatialWorld->canTraverse(position,end,radius,size.y)
                                     : arena->hasClearPath(position,end,radius))) return false;
    lane={end,travel,hold};
    navigationRefresh=0;
    return true;
}

bool Enemy::followLane(float dt,float speed,const Map* map) {
    if(lane.travel>0) {
        const float step=std::min(lane.travel,dt);
        if(type==EnemyType::ForkHound) moveHound(lane.end,step,map);
        else moveAscensionGround(step,lane.end,speed,map);
        lane.travel-=step;
        if(lane.travel<=0) navigationRefresh=0;
    } else if(lane.hold>0) lane.hold-=dt;
    else return false;
    return true;
}

// Follow the observed turn only when picking a route, never after commitment.
// A negative time guards the ground a runner could double back through.
V Enemy::runnerOffset(float seconds) const {
    if(std::abs(runnerTurn)<.03f) return runnerVelocity*seconds;
    const float angle=runnerTurn*seconds;
    return (runnerVelocity*std::sin(angle)+side(runnerVelocity)*(1.f-std::cos(angle)))/runnerTurn;
}

bool Enemy::cutAcross(float dt,V player,float speed,const Map* map) {
    planCooldown-=dt;
    const float stride=std::max(speed,5.8f);
    if(followLane(dt,stride,map)) return true;
    const auto delta=flat(player-position);
    const float distance=glm::length(delta);
    if(role==PackRole::Drive || planCooldown>0 || distance<3.f) return false;

    const bool running=glm::length(runnerVelocity)>3.5f;
    const auto toward=unit(delta,heading);
    const bool guard=role==PackRole::Guard;
    const auto across=side(toward)*(guard ? -1.f : 1.f);
    // One takes a chord across a bend. The other holds the return instead of
    // piling into the same crossing. Cover a stationary shoulder only once.
    const float horizon=guard ? -std::min(1.45f,distance/stride) : std::min(4.5f,distance/stride);
    const auto goal=running ? player+runnerOffset(horizon) :
        player-toward*std::min(distance*.6f,11.f)+across*std::min(distance*.5f,7.f);
    if(!startLane(goal,stride,1.45f,guard ? .75f : .38f)) {
        planCooldown=.45f;
        return false;
    }
    planCooldown=running ? (guard ? 3.2f : 2.25f) : 6.5f;
    return followLane(dt,stride,map);
}

void Enemy::positionBrood(float dt,V player,const Map* map) {
    const auto delta=flat(player-position);
    const float distance=glm::length(delta);
    const auto toward=unit(delta,heading);
    const auto across=side(toward)*((id+broods)%2 ? 1.f : -1.f);
    if(distance<8.f && !backingOff) lane={};
    if(lane.travel<=0 && lane.hold<=0) {
        backingOff=distance<8.f;
        if(backingOff) {
            // Leave enough room for both sockets. A pursuing player outruns
            // this retreat, and a rim can force the parent to escape sideways.
            if(!startLane(position-toward*6.f+across*2.f,BroodSpeed,1.2f,0) &&
               !startLane(position+across*5.f,BroodSpeed,1.2f,0))
                startLane(position-across*5.f,BroodSpeed,1.2f,0);
        } else if(broodSite && glm::length(flat(*broodSite-player))>8.f) {
            // Stand beside the pickup with one hatch socket over its landing.
            const auto axis=side(unit(flat(player-*broodSite),toward));
            const auto offset=axis*std::copysign(BroodOffset,glm::dot(position-*broodSite,axis));
            startLane(*broodSite+offset,BroodSpeed,1.4f,.3f);
        }
        if(lane.travel<=0 && lane.hold<=0) {
            // Move to a different laying site between broods. Close large
            // gaps, but keep both the parent and its vulnerable core in play.
            const auto flank=player-toward*15.f+across*9.f;
            if(!startLane(flank,BroodSpeed,1.5f,.25f)) {
                navigationRefresh=0;
                lane={floorPoint(player,arenaDefinition.get()),.45f,0};
            }
        }
    }
    followLane(dt,BroodSpeed,map);
    heading=unit(flat(player-position),toward);
}

void Enemy::moveHatchling(float dt,V player,const Map* map) {
    const bool ambush=role==PackRole::Ambush;
    const float pace=5.5f+.7f*float(pressureStage);
    const float speed=pace*1.55f;
    planCooldown-=dt;
    if(followLane(dt,speed,map)) return;
    const auto delta=flat(player-position);
    const float distance=glm::length(delta);
    V goal=player;
    const bool guard=ambush && distance>12.f && approachTime<1.f;
    if(guard) {
        // Guard the exposed side of the brood on the runner's approach.
        // Leave this post after one short wait, even if they never return.
        const auto toward=unit(delta,heading), across=side(toward);
        const float flank=glm::dot(runnerVelocity,across)<0 ? -1.f : 1.f;
        goal=position+toward*3.5f+across*(flank*7.f);
    } else if(ambush) {
        goal+=runnerOffset(std::clamp(distance/speed,.35f,4.f));
    }
    if(planCooldown<=0) {
        if(startLane(goal,speed,ambush ? 1.15f : .62f,guard ? 1.15f : ambush ? .55f : .30f)) {
            followLane(dt,speed,map);
            return;
        }
        planCooldown=.4f;
    }
    // A blocked sprint is not a teleport. Use the ordinary path around cover.
    moveAscensionGround(dt,player,pace,map);
}

bool Enemy::clearHarrierPath(V start,V end,V forward,const Map* map) const {
    if(!map) return true;
    // A nearly tangent sweep can hit its iteration limit before contact.
    // Probe the actual pose too. Only preflight and pulls exceed a flight step.
    const auto motion=end-start;
    const bool longPath=glm::dot(motion,motion)>.25f*.25f;
    auto clear=[&](V offset,float radius) {
        const auto a=start+offset,b=end+offset;
        return enemyGeometry::clear(a,b,map,radius) &&
               enemyGeometry::clear(b,b+up(.0001f),map,radius) &&
               (!longPath || clearHarrierSpan(a,b,radius,map));
    };
    const auto center=up(.625f);
    if(!clear(center,.6f)) return false;
    for(float sign:{-1.f,1.f}) {
        const auto offset=up(.69f)+side(forward)*(.76f*sign)-forward*.14f;
        if(!clear(offset,.34f) || !clear(center+forward*(sign*.58f),.27f)) return false;
    }
    return true;
}

void Enemy::approachHarrier(float dt,V player,const Map* map) {
    const auto arena=arenaDefinition.get();
    const auto ground=floorPoint(player,arena);
    const float altitude=ground.y+HarrierAltitude;
    const auto toPlayer=flat(player-position);
    const float distance=glm::length(toPlayer);
    const V facing=unit(toPlayer,heading);
    if(position.y<altitude-.01f) {
        const auto rise=position+up(std::min(7.f*dt,altitude-position.y));
        if(clearHarrierPath(position,rise,heading,map)) position=rise;
        return;
    }
    if(clearHarrierPath(position,position+up(.001f),facing,map)) heading=facing;

    // Stage on the player's flank. Arc around a frontal approach instead of
    // cutting through the camera. Check the whole dive before the tell starts.
    const auto bearing=-facing;
    const auto forward=unit(flat(playerFacing),V(0,0,-1));
    const auto alignment=glm::dot(bearing,forward);
    const auto across=side(forward);
    if(harrierFlank==0) {
        const float orientation=glm::dot(bearing,across);
        harrierFlank=std::abs(orientation)>.22f ? std::copysign(1.f,orientation) : (id%2 ? 1.f : -1.f);
    }
    const float flank=harrierFlank;
    if(attackPermit && distance>=6.f && distance<=12.5f && alignment<.22f &&
       std::abs(glm::dot(bearing,across))>.32f) {
        // Near a wall, a slightly shorter dive may still reach the player.
        // Check the climb in the same orientation before committing to land.
        for(float shortfall:{0.f,.65f,1.3f}) {
            const auto mark=ground-facing*shortfall;
            const auto landing=mark+up(.055f);
            if(!clearSite(mark,.58f,1.25f,arena) ||
               !clearHarrierPath(position,landing,facing,map) ||
               !clearHarrierPath(landing,landing+up(altitude-landing.y),facing,map)) continue;
            heading=facing;
            sweepStart=position;
            sweepEnd=landing;
            lockedTarget=mark;
            glandHits=0;
            setPhase(AttackPhase::Windup,HarrierWindup);
            crystalEvent(Kind::Windup);
            return;
        }
    }

    // At the outer rim the rear quadrant can be outside the arena. Try a
    // lateral angle and the opposite shoulder, preserving the telegraph.
    const float rear=.55f+.16f*std::sin(approachTime+id);
    V aim=unit(across*flank-forward*rear,across);
    for(const auto& candidate:{aim,unit(across*(-flank)-forward*.6f,-across),
                               across*flank,-across*flank,unit(across*flank+forward*.19f,across)}) {
        if(insideArena(ground+candidate*9.f,1.15f,arena)) { aim=candidate;break; }
    }
    const float angle=std::atan2(glm::dot(aim,side(bearing)),glm::dot(aim,bearing));
    const float turn=std::clamp(angle,-.72f,.72f);
    const auto orbit=bearing*std::cos(turn)+side(bearing)*std::sin(turn);
    const auto delta=flat(ground+orbit*(9.f+.8f*std::sin(.7f*approachTime+id))-position);
    const float step=std::min(glm::length(delta),13.f*dt);
    if(step<.00001f) return;
    const auto desired=unit(delta,facing)*step;
    for(V motion:{desired,side(desired)*flank,-side(desired)*flank}) {
        const auto end=position+motion;
        if(insideArena(end,1.15f,arena) && clearHarrierPath(position,end,heading,map)) {
            position=end;
            return;
        }
    }
}

void Enemy::approachAscension(float dt,V player,const Map* map) {
    const auto arena=arenaDefinition.get();
    const auto target=floorPoint(player,arena);
    const auto toPlayer=flat(player-position);
    const auto direction=unit(toPlayer,heading);
    const float distance=glm::length(toPlayer);
    if(type==EnemyType::Harrier) {
        approachHarrier(dt,player,map);
        return;
    }
    heading=direction;
    if(type==EnemyType::Spawner) {
        if(attackPermit && approachTime>=.4f && distance>=6.f) {
            // Lock both sockets, including geometry and a safe player gap.
            // The manager checks occupancy again when the brood emerges.
            auto available=[&](V site) {
                return glm::length(flat(site-player))>=SpawnClearance &&
                       clearSite(site,.4f,HatchlingSize.y,arena) &&
                       enemyGeometry::clear(position+up(.5f),site+up(.5f),map,.4f);
            };
            for(const auto axis:{side(heading),unit(side(heading)+heading,heading),
                                 unit(side(heading)-heading,heading),heading}) {
                const auto base=floorPoint(position,arena);
                const auto left=base-axis*BroodOffset,right=base+axis*BroodOffset;
                if(!available(left) || !available(right)) continue;
                sweepStart=left;sweepEnd=right;lockedTarget=base;
                lane={};
                ++broods;
                glandHits=0;
                setPhase(AttackPhase::Windup,SpawnerWindup);
                crystalEvent(Kind::Windup);
                return;
            }
        }
        positionBrood(dt,player,map);
        return;
    }
    if(type==EnemyType::Anchor) {
        const bool visible=distance<=35.f && enemyGeometry::clear(position+up(1.4f),target+up(.2f),map);
        if(visible && attackPermit && approachTime>=.45f && clearSite(target,.12f,1.f,arena)) {
            lockedTarget=target;
            // A steady runner sees a circle on the route ahead. Never lead
            // through the spire or update the circle after publishing it.
            const auto lead=flat(playerVelocity)*1.05f;
            const auto ahead=target+lead;
            if(glm::length(lead)>3.f && clearSite(ahead,.12f,1.f,arena) &&
               enemyGeometry::clear(position+up(1.4f),ahead+up(.2f),map) &&
               enemyGeometry::clear(target+up(.55f),ahead+up(.55f),map,.25f)) lockedTarget=ahead;
            setPhase(AttackPhase::Windup,AnchorWindup);
            crystalEvent(Kind::Windup);
        } else if(!visible) moveAscensionGround(dt,player,9.5f,map);
        return;
    }
    if(type==EnemyType::Hatchling) {
        if(distance<=1.15f && enemyGeometry::clear(position+up(.45f),player+up(.65f),map)) {
            if(attackPermit) {
                lane={};
                lockedTarget=floorPoint(position,arena);
                setPhase(AttackPhase::Windup,HatchlingWindup);
                crystalEvent(Kind::Windup);
            }
        } else moveHatchling(dt,player,map);
    }
}

void Enemy::updateAscension(float dt,V player,const Map* map) {
    if(reportInterrupt) {
        crystalEvent(Kind::Interrupt);
        reportInterrupt=false;
    }
    auto impact=[&](float radius,float damage) {
        const auto offset=flat(player-lockedTarget);
        if(glm::dot(offset,offset)<=radius*radius &&
           enemyGeometry::clear(lockedTarget+up(.45f),player+up(.65f),map)) {
            crystalEvent(Kind::Strike,damage);
        }
    };
    for(float left=dt;left>.000001f;) {
        float step=std::min(left,1.f/60);
        if(phaseLength>0) step=std::min(step,std::max(.00001f,phaseLength-phaseTime));
        left-=step;
        approachTime+=step;
        if(phase==AttackPhase::Approach) {
            approachAscension(step,player,map);
            if(phase==AttackPhase::Windup) attackPermit=false;
            continue;
        }
        if(phase==AttackPhase::Recovery && type==EnemyType::Spawner) positionBrood(step,player,map);
        phaseTime+=step;
        if(phase==AttackPhase::Attack) {
            // The path is prevalidated against immutable geometry before lock.
            const float t=getPhaseProgress();
            position=glm::mix(sweepStart,sweepEnd,t*t*(3.f-2.f*t));
        }
        if(phaseTime+.00001f<phaseLength) continue;
        if(phase==AttackPhase::Windup) {
            crystalEvent(Kind::Release);
            if(type==EnemyType::Harrier) setPhase(AttackPhase::Attack,HarrierDiveTime);
            else if(type==EnemyType::Spawner) setPhase(AttackPhase::Recovery,SpawnerPeriod-SpawnerWindup);
            else if(type==EnemyType::Anchor) {
                impact(AnchorRadius,AnchorDamage);
                setPhase(AttackPhase::Recovery,AnchorRecovery);
            } else {
                impact(HatchlingRadius,HatchlingDamage);
                setPhase(AttackPhase::Recovery,HatchlingRecovery);
            }
        } else if(phase==AttackPhase::Attack) {
            position=sweepEnd;
            impact(HarrierRadius,HarrierDamage);
            setPhase(AttackPhase::Recovery,HarrierRecovery);
        } else {
            glandHits=0;
            setPhase(AttackPhase::Approach);
            if(type==EnemyType::Spawner && attackPermit) {
                approachAscension(0,player,map);
                if(phase==AttackPhase::Windup) attackPermit=false;
            }
        }
    }
    if(!hasContext) attackPermit=true;
    state=phase==AttackPhase::Recovery || phase==AttackPhase::Interrupted ? EnemyState::RECOVERING : EnemyState::CHASING;
}
}
