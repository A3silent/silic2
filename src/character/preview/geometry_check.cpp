// CPU-only geometry contract check: no window/context/device creation.
#include "character/character_presentation.h"
#include "character/procedural_rifle.h"
#include "enemy/crystal_combat.h"
#include "enemy/enemy.h"
#include "game/ascension.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
namespace silic2 {
struct CharacterGeometryProbe {
    static void checkAscension(CharacterPresentation& p) {
        using namespace crystalCombat;
        CharacterView c;
        c.position={-19.f,2.815f,17.f};
        c.lockedTarget={3,.015f,1};
        c.attackStart={-20,.015f,18};
        c.attackEnd={-16,.015f,19};
        for(const auto type:{EnemyType::Anchor,EnemyType::Harrier,EnemyType::Hatchling,EnemyType::Spawner}) {
            c.type=type;
            for(const auto phase:{AttackPhase::Approach,AttackPhase::Windup,AttackPhase::Attack,
                                  AttackPhase::Recovery,AttackPhase::Interrupted}) {
                c.attackPhase=phase;
                for(float t:{0.f,.25f,.73f,.999f}) {
                    c.attackProgress=t;
                    p.vertices.clear();
                    p.ascensionGroundCues(c);
                    float reach=0;
                    bool left=false,right=false;
                    for(const auto& v:p.vertices) {
                        assert(std::abs(glm::length(v.normal)-1)<.0001f);
                        if(type==EnemyType::Spawner) {
                            bool a=glm::distance(v.position,c.attackStart)<1;
                            bool b=glm::distance(v.position,c.attackEnd)<1;
                            assert((a||b) && v.color.b>v.color.r);
                            left|=a; right|=b;
                        } else if(v.color.r>v.color.b) {
                            const auto offset=v.position-c.lockedTarget;
                            reach=std::max(reach,std::hypot(offset.x,offset.z));
                        }
                    }
                    const bool active=phase==AttackPhase::Windup ||
                        (type==EnemyType::Harrier && phase==AttackPhase::Attack);
                    if(type==EnemyType::Spawner) assert(left==active && right==active);
                    else {
                        const float radius=type==EnemyType::Anchor?AnchorRadius:
                                           type==EnemyType::Harrier?HarrierRadius:HatchlingRadius;
                        assert(std::abs(reach-(active?radius:0))<.00001f);
                    }
                }
            }
        }
        AscensionView view;
        view.marks.push_back({13,1.f});
        p.setAscension(&view);
        view.marks.clear();
        assert(p.asc.marked.size()==1 && p.asc.marked.front()==13);
        p.setAscension(&view);
        assert(p.asc.marked.empty());
        using Cue=AscensionCueKind;
        for(const auto cue:{Cue::Split,Cue::Bounce,Cue::Pull,Cue::Shock,Cue::Mark,Cue::AirJump})
            p.emitAscension({1,cue,{1,2,3},{0,1,0},3});
        p.emitAscensionAction({EnemyAction::Kind::Interrupt,5,{0,2,0},{0,0,1},EnemyType::Spawner});
        p.emitAscensionAction({EnemyAction::Kind::Hatch,7,{},{},EnemyType::Hatchling});
        assert(p.activeEffectCount()==8);
        p.update(0,{});
        assert(p.activeEffectCount()==8);
        for(int i=0;i<128;++i) p.emitAscension({1,Cue::Shock,{0,1,0},{},3.8f});
        assert(p.activeEffectCount()==p.asc.pulses.size());
        p.vertices.clear();
        for(const auto& pulse:p.asc.pulses) p.drawPulse(pulse);
        assert(!p.vertices.empty() && p.vertices.size()+36*p.EffectCapacity<65536);
        p.update(1,{});
        assert(!p.activeEffectCount());
        p.emitAscension({1,Cue::Special});
        p.emitAscension({2,Cue::Bounce});
        p.reset();
        assert(!p.asc.enabled && p.asc.special==0 && !p.activeEffectCount());
        std::cout<<"Ascension: locked target radii, hatch sites, interruption, mark sync, "
                 <<"bounded effects, pause, expiration and reset passed\n";
        for(auto id:{Loadout::Needler,Loadout::ScatterCannon,Loadout::RailLance}) {
            auto model=buildAscensionEmitter(id);
            const auto& parts=model.model.parts;
            assert(parts.size()<=16 && model.reticlePart<parts.size());
            size_t triangles=0;
            for(size_t i=0;i<parts.size();++i) {
                const auto& mesh=parts[i].mesh;
                triangles+=mesh.faces.size()/3;
                for(auto index:mesh.faces) {
                    auto point=mesh.vertices.at(index);
                    assert(std::isfinite(glm::length(point)));
                    assert(std::abs(glm::length(mesh.normals.at(index))-1.f)<.0001f);
                    auto joint=mesh.texCoords.at(index);
                    if(i==model.reticlePart) assert(joint==glm::vec2(0));
                    if(joint.y>.5f) assert(point.y<model.sightCenter.y-.02f);
                    if(joint.y>1.5f) {
                        assert(id==Loadout::RailLance && point.x*joint.x>0.f);
                        assert(std::find(model.emissiveParts.begin(),model.emissiveParts.end(),i)==model.emissiveParts.end());
                    }
                }
            }
            assert(triangles>100 && triangles<2500);
            std::cout<<"Emitter "<<int(id)<<": "<<triangles<<" triangles, static optic and open sightline passed\n";
        }
    }

    static void checkCrystalWarnings(CharacterPresentation& p) {
        using namespace crystalCombat;
        CharacterView c;
        c.type=EnemyType::VeilRay;
        c.attackStart={17,.04f,-8};
        constexpr float epsilon=.0001f;
        constexpr float section=SweepLength/SweepSegments;
        for(int yaw=0;yaw<16;++yaw) {
            const float angle=yaw*6.28318530718f/16;
            const glm::vec3 axis(std::sin(angle),0,std::cos(angle)), side(axis.z,0,-axis.x);
            c.attackEnd=c.attackStart+axis*SweepLength;
            auto checkLane=[&](AttackPhase phase,float progress,int first) {
                c.attackPhase=phase;
                c.attackProgress=progress;
                c.position=glm::mix(c.attackStart,c.attackEnd,progress)+glm::vec3(0,RayAltitude,0);
                p.vertices.clear();
                p.crystalGroundCues(c);
                assert(p.vertices.empty()==(first==SweepSegments));
                std::array<bool,SweepSegments> left{},right{};
                bool needle=false;
                for(const auto& v:p.vertices) {
                    const auto local=v.position-c.attackStart;
                    const float distance=glm::dot(local,axis), lateral=glm::dot(local,side);
                    assert(distance>=first*section-epsilon && distance<=SweepLength+epsilon);
                    assert(std::abs(lateral)<=SweepWidth*.5f+epsilon);
                    assert(glm::length(v.normal)>.99f && glm::length(v.normal)<1.01f);
                    if(local.y>.20f) {
                        needle=true;
                        assert(std::abs(distance-(first+.5f)*section)<.16f);
                    } else if(std::abs(lateral)>=SweepWidth*.5f-epsilon) {
                        const int tile=int((distance+epsilon)/section);
                        assert(tile>=first && tile<SweepSegments);
                        (lateral<0?left:right)[tile]=true;
                    }
                }
                for(int i=0;i<SweepSegments;++i) assert(left[i]==(i>=first) && right[i]==(i>=first));
                assert(needle==(phase==AttackPhase::Attack && first<SweepSegments));
            };
            checkLane(AttackPhase::Approach,.5f,SweepSegments);
            checkLane(AttackPhase::Windup,.5f,0);
            checkLane(AttackPhase::Attack,0.f,0);
            for(int i=0;i<SweepSegments;++i) {
                const float crossing=(i+.5f)/SweepSegments;
                checkLane(AttackPhase::Attack,crossing-epsilon,i);
                checkLane(AttackPhase::Attack,crossing,i+1);
                checkLane(AttackPhase::Attack,crossing+epsilon,i+1);
            }
            checkLane(AttackPhase::Recovery,.0f,SweepSegments);
        }
        c.type=EnemyType::HangingCenser;
        c.attackPhase=AttackPhase::Windup;
        for(float progress:{0.f,.5f,1.f}) {
            c.attackProgress=progress;
            p.vertices.clear();
            p.crystalGroundCues(c);
            const auto forecast=p.vertices;
            size_t index=0;
            for(const auto center:volleyTargets(c.attackEnd)) {
                for(float intensity:{.35f+.55f*progress,1.f}) {
                    p.vertices.clear();
                    p.impactRing(center,intensity);
                    float extent=0.f;
                    for(const auto& v:p.vertices) {
                        if(intensity<1.f) {
                            assert(index<forecast.size() && v.position==forecast[index].position);
                            ++index;
                        }
                        const auto d=v.position-center;
                        extent=std::max(extent,std::sqrt(d.x*d.x+d.z*d.z));
                    }
                    assert(std::abs(extent-BurstRadius)<epsilon);
                }
            }
            assert(index==forecast.size());
        }
        for(const auto phase:{AttackPhase::Interrupted,AttackPhase::Recovery}) {
            p.vertices.clear();
            c.attackPhase=phase;
            p.crystalGroundCues(c);
            assert(p.vertices.empty());
        }
        std::cout<<"Crystal: 16 headings, all seven sweep boundaries +/- 0.0001, needle retirement, "
                 <<"three volley centers/radii, release and interruption passed\n";
    }

    static size_t check(CharacterPresentation& p, const CharacterView& c) {
        p.vertices.clear();
        p.addCharacter(c);
        assert(!p.vertices.empty());
        assert(p.vertices.size()%3==0);
        for(const auto& vertex:p.vertices) {
            const auto local=vertex.position-c.position;
            for(int axis=0;axis<3;++axis) {
                assert(std::isfinite(vertex.position[axis]));
                assert(std::isfinite(vertex.normal[axis]));
            }
            assert(std::abs(local.x)<=c.dimensions.x*.5f+1e-5f);
            assert(local.y>=-1e-5f && local.y<=c.dimensions.y+1e-5f);
            assert(std::abs(local.z)<=c.dimensions.z*.5f+1e-5f);
            assert(std::abs(glm::length(vertex.normal)-1)<1e-4f);
        }
        return p.vertices.size();
    }
};
}
int main() {
    using namespace silic2;
    CharacterPresentation p;
    CharacterGeometryProbe::checkAscension(p);
    CharacterGeometryProbe::checkCrystalWarnings(p);
    FirstPersonView player;
    size_t chaserMax=0,sentryMax=0;
    for(int tick=0;tick<40;++tick) {
        p.update(.025f,player);
        for(int yaw=0;yaw<32;++yaw) for(int state=0;state<4;++state) {
            CharacterView c;
            float angle=yaw*6.28318530718f/32;
            c.position={1.3f,-.1f,-2.7f};c.heading={std::sin(angle),0,std::cos(angle)};
            c.movement=1;c.charging=state>0;c.aimLocked=state>1;c.hitFlash=state==3?1.f:0.f;
            c.chargeProgress=tick/39.f;
            chaserMax=std::max(chaserMax,CharacterGeometryProbe::check(p,c));
            c.type=EnemyType::Sentry;c.dimensions={1.2f,1,1.2f};
            sentryMax=std::max(sentryMax,CharacterGeometryProbe::check(p,c));
        }
    }
    // 36 vertices per dry fragment; all caps charged/active simultaneously.
    const size_t worst=18*chaserMax+3*sentryMax+36*p.EffectCapacity;
    assert(worst<=65536);
    for(int i=0;i<100;++i)p.emit(CharacterEffect::Death,{0,0,0});
    assert(p.activeEffectCount()==p.EffectCapacity);
    p.update(0,player);assert(p.activeEffectCount()==p.EffectCapacity);
    p.update(std::numeric_limits<float>::quiet_NaN(),player);assert(p.activeEffectCount()==p.EffectCapacity);
    p.update(1,player);assert(p.activeEffectCount()==0);
    p.reset();assert(p.activeEffectCount()==0);
    std::cout<<"CPU: 10240 animated/type/state/yaw bounds checks passed; Chaser vertices="
             <<chaserMax<<", Sentry vertices="<<sentryMax<<", capped world vertices="<<worst
             <<"/65536; effect capacity/freeze/expiry/reset passed\n";
}
