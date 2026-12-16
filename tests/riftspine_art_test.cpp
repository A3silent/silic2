// Exercise the actual world-space cue generator without a graphics context.
#include "../src/character/riftspine_cues.h"
#include <stdexcept>
#include <vector>

namespace {
using namespace silic2;
using V=glm::vec3;
void check(bool pass,const char* why) {
    if(!pass) throw std::runtime_error(why);
}
bool warm(V color) { return color.r>.32f && color.r>1.45f*color.b; }

void checkWave(RiftspineView r) {
    r.warning=false;
    r.wave=true;
    r.exposed=false;
    r.age=r.launchAt+.61f;
    r.front=r.origin+r.travel*(r.age-r.launchAt)*r.speed;
    constexpr float eps=.0001f;
    const float low=r.gap-r.gapHalfWidth,high=r.gap+r.gapHalfWidth;
    const RiftspineRig rig(r,r.front+V(0,2,0));
    int triangles=0;
    float left=-r.halfWidth,right=r.halfWidth,span=0,height=0,reach=0;
    auto sink=[&](V a,V b,V c,V,float) {
        ++triangles;
        const auto x=[&](V p){return glm::dot(p-r.front,r.side);};
        const float lo=std::min({x(a),x(b),x(c)}),hi=std::max({x(a),x(b),x(c)});
        check(hi<=low+eps || lo>=high-eps,"Riftspine cue bridges the open lane");
        check(!r.blocked((lo+hi)*.5f,glm::dot(r.front-r.origin,r.travel)),
              "Riftspine cue crosses a blocked strip");
        if(hi<=low+eps) left=std::max(hi,left);
        if(lo>=high-eps) right=std::min(lo,right);
        for(V p:{a,b,c}) {
            span=std::max(span,std::abs(x(p)));
            height=std::max(height,p.y-r.front.y);
            reach=std::max(reach,std::abs(glm::dot(p-r.front,r.travel)));
        }
    };
    const RiftspineCues cues{r,rig,V(0),sink};
    cues.front();
    check(triangles>0 && std::abs(height-r.height)<eps && std::abs(reach-r.halfDepth)<eps
          && std::abs(span-r.halfWidth)<eps && std::abs(left-low)<eps && std::abs(right-high)<eps,
          "Riftspine front disagrees with its gameplay envelope");
    const int whole=triangles;
    r.clearance[r.clearance.size()/2]=1.f;
    triangles=0;
    cues.front();
    check(triangles>0 && triangles<whole,"Riftspine cover did not cut the front");
    triangles=0;
    r.struck=true;
    cues.front();
    check(triangles==0,"Riftspine spent wave still visible");
    r.struck=false;
    r.broken=true;
    cues.front();
    check(triangles==0,"Riftspine interrupted wave still visible");
}

void checkCore(RiftspineView r) {
    const V eye=r.origin+r.travel*19.f;
    const RiftspineRig rig(r,eye);
    int hot=0,ice=0;
    auto sink=[&](V a,V b,V c,V tint,float) {
        if(warm(tint)) {
            for(V p:{a,b,c}) check(glm::distance(p,r.core)<=r.coreRadius+.0001f,
                                     "Riftspine warm target outside the sphere");
            ++hot;
        }
        if(tint.b>.92f && tint.r>.78f) ++ice;
    };
    const RiftspineCues cues{r,rig,eye,sink};
    int last=10000;
    for(int hp=r.coreMaxHp;hp>0;--hp) {
        hot=0;
        r.coreHp=hp;
        cues.core();
        check(hot>0 && hot<last,"Riftspine hit did not extinguish a facet");
        last=hot;
    }
    r.hitFlash=1.f;
    hot=ice=0;
    cues.core();
    check(hot>0 && ice>0,"Riftspine cold flash erased the danger cue");
    r.warning=r.exposed=false;
    r.broken=true;
    r.breakAge=.08f;
    hot=0;
    cues.draw();
    check(hot==0,"Riftspine interruption left warm cues");
}
} // namespace

void runRiftspineArtTests() {
    using namespace silic2;
    const V feet(0,0,32),look(0,0,-1),eye(0,1.6f,32);
    Riftspine sim;
    sim.reset(42);
    for(int frame=0;!sim.view().active && frame<600;++frame)
        sim.advance(1.f/60,feet,feet,look,nullptr,0);
    check(sim.view().exposed && sim.view().warning,"Missing Riftspine tell");
    checkCore(sim.view());
    for(float angle:{0.f,.93f,3.24f}) {
        auto r=sim.view();
        r.side={std::cos(angle),0,std::sin(angle)};
        r.travel=glm::cross(r.side,V(0,1,0));
        r.gap*=angle>1?-1.f:1.f;
        checkWave(r);
    }
    std::vector<V> first,second;
    bool arch=false,withdrawal=false;
    for(int frame=0;frame<600 && sim.view().active;++frame) {
        const auto& r=sim.view();
        const RiftspineRig rig(r,eye);
        for(const auto& m:rig.joint)
            check(glm::determinant(m)>0,"Riftspine joint is singular, reversed or nonfinite");
        if(r.spine.front().y>8.f) {
            arch|=rig.visible;
            const RiftspineRig near(r,r.spine.front());
            check(glm::length(V(near.joint[RiftspineRig::Skull][0]))<.01f,
                  "Riftspine skull fills the near plane");
        }
        if(r.spine.front().y<0 && r.spine.back().y>0) withdrawal|=rig.visible;
        if(frame%13==0) {
            for(auto* v:{&first,&second}) {
                v->clear();
                RiftspineCues{r,rig,eye,[&](V a,V b,V c,V tint,float) {
                    for(V p:{a,b,c,tint}) v->push_back(p);
                }}.draw();
            }
            check(first==second && first.size()<4*3500,"Riftspine paused cue drift or budget");
        }
        sim.advance(1.f/60,feet,feet,look,nullptr,0);
    }
    check(arch && withdrawal && !sim.view().active,"Missing Riftspine arc or withdrawal");
}
