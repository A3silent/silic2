#pragma once

#include "riftspine_rig.h"

namespace silic2 {

// Feed the existing depth-tested character stream. All motion is a function
// of the snapshot, including rubble in flight when the game pauses.
template<class Emit>
struct RiftspineCues {
    using V=glm::vec3;
    static constexpr float Tau=6.283185307f;
    static constexpr V Up{0,1,0}, Dark{.051f,.033f,.11f}, Stone{.23f,.22f,.36f};
    static constexpr V Vein{.43f,.25f,.88f}, Cold{.40f,.87f,1.f}, Ice{.86f,.98f,1.f};
    static constexpr V Ember{.91f,.16f,.039f}, Gold{1.f,.62f,.115f};
    const RiftspineView& r;
    const RiftspineRig& rig;
    V eye;
    Emit tri;

    static V radial(float a) { return {std::cos(a),0,std::sin(a)}; }
    void quad(V a,V b,V c,V d,V color,float glow=1) const {
        tri(a,b,c,color,glow); tri(a,c,d,color,glow);
    }
    // Split geode on a skewed diamond base. No particle pool or random
    // state is advanced by a repeated render of the same fracture.
    void chip(V a,V b,V x,V y,V color,float glow) const {
        const V c=glm::mix(a,b,.34f);
        const V rim[]={c+x,c+y,c-x*.81f,c-y*.69f};
        for(int i=0;i<4;++i) {
            const V u=rim[i],v=rim[(i+1)%4];
            tri(a,u,v,color*.52f,glow);
            tri(b,v,u,i%2?color:color*.77f,glow);
        }
    }

    void marrow() const {
        // Use the same transformed sockets as the ossified joints, including
        // their taper and twist. Continuous planes span the gaps under tension.
        constexpr V cross[]={{-.41f,.06f,0},{-.47f,-.24f,0},{-.27f,-.40f,0},
                             {0,-.56f,0},{.27f,-.40f,0},{.47f,-.24f,0},{.41f,.06f,0}};
        auto last=rig.joint[RiftspineRig::Skull];
        for(int i=RiftspineRig::Neck;i<=RiftspineRig::Tail;++i) {
            const auto& now=rig.joint[i];
            const float pulse=glm::smoothstep(-.28f,.94f,std::cos(i*.89f-r.age*9.6f));
            const V nerve=glm::mix(Vein*.83f,Cold,pulse);
            if(std::max(last[3].y,now[3].y)>r.origin.y-1.f &&
               glm::distance(V(last[3]),V(now[3]))<3.f) {
                auto at=[&](const glm::mat4& m,int j) {return V(m*glm::vec4(cross[j],1));};
                for(int j=0;j<6;++j) {
                    const V pigment=j==0||j==5?Vein*.52f:j==2||j==3?nerve:glm::mix(nerve,Ice,.28f);
                    quad(at(last,j),at(last,j+1),at(now,j+1),at(now,j),pigment,.91f);
                }
                // A pendant crystal in the channel swells as the pulse passes.
                const V root=V(now*glm::vec4(0,-.36f,0,1));
                const V tip=V(now*glm::vec4(0,-.68f-.36f*pulse,-.69f,1));
                chip(root,tip,V(now[0])*.26f,V(now[2])*.46f,nerve,1);
            }
            last=now;
        }
    }

    void fracture(bool sinking) const {
        const V at=sinking?r.dive:r.emerge;
        const float t=r.age-(sinking?r.diveAt:r.emergeAt);
        const float warning=sinking?.65f:r.emergeAt;
        if(t<=-warning) return;
        // The trailing tip, not a second animation clock, withdraws each
        // socket. The two mouths can be open at the same time.
        const V tail=r.spine.back()-at;
        if(!sinking && glm::dot(tail,r.side)>.5f*glm::dot(r.dive-at,r.side)) return;
        const float passed=(sinking?-1.f:1.f)*tail.y;
        const float close=glm::smoothstep(0.f,6.f,passed)*glm::smoothstep(1.f,1.6f,t);
        const float open=glm::smoothstep(-warning,0.f,t)*(1.f-close);
        if(open<=.001f) return;
        const float burst=glm::smoothstep(-.23f,.04f,t)*(1.f-glm::smoothstep(.15f,.79f,t));
        const float heave=glm::smoothstep(-.23f,.09f,t);
        const float local=glm::smoothstep(1.25f,4.f,glm::length(at-eye));
        const V center=at+Up*.025f;
        const float radius=(1.53f+.90f*heave+.54f*burst)*open;
        const V light=glm::mix(Vein,Cold,.72f*burst+.21f*open);
        constexpr int n=21;
        auto edge=[&](int i) {
            i%=n;
            return center+radial(Tau*i/n+.25f)*(radius*(1.f+.13f*std::sin(3.5f*i)));
        };
        for(int i=0;i<n;++i) {
            const V a=edge(i),b=edge(i+1);
            const V out=glm::normalize(.5f*(a+b)-center),tangent=glm::cross(out,Up);
            const float fault=.5f+.5f*std::cos(3.63f*i);
            const V apex=(a+b)*.5f+out*open*(.56f+.74f*fault);
            const V tooth=apex+Up*open*(.12f+heave*(.14f+.45f*fault)+burst*.51f)*local;
            tri(center,a,b,Dark,.71f);
            tri(a,b,tooth,light*(.59f+.40f*fault),1);
            tri(b,tooth,apex+out*open,Stone,.46f);
            tri(a,tooth,apex+out*open,Stone*.71f,.42f);
            // Thin branching cracks run beyond the larger overturned slabs.
            const V root=apex+Up*.016f;
            const V elbow=root+(out*(1.f+fault)+tangent*(fault-.37f))*open;
            const V lip=tangent*(.096f*open);
            quad(root-lip,root+lip,elbow+lip*.46f,elbow-lip*.46f,light*.75f);
            tri(elbow-lip*.46f,elbow+lip*.46f,elbow+(out-tangent*.43f)*open*(.8f+fault),light,1);
            if(i%3==1) tri(elbow,elbow-out*.18f*open,elbow+tangent*.93f*open,light*.68f,1);
        }
        // Ballistic burst, followed by smaller stones carried along by each
        // rib. The second mouth pulls rubble inward as the creature dives.
        for(int i=0;i<53;++i) {
            const V out=radial(i*2.3999632f),across=glm::cross(out,Up);
            const float u=.5f+.5f*std::sin(i*17.61f);
            const bool debris=i<34;
            const float time=t+.18f-.19f*u;
            if(time<=0.f) continue;
            const float phase=debris?time/(.65f+.56f*u):std::fmod(time*1.84f+i*.46f,1.f);
            if(phase>=1) continue;
            const float drift=sinking?1.f-phase:phase;
            const float h=(debris?2.1f+3.37f*u:.40f+1.11f*u)*open*local;
            const V p=center+out*(radius*.79f+drift*(debris?2.35f+u*1.22f:1.20f))
                     +Up*(4*phase*(1-phase)*h);
            const float w=(debris?.14f+.31f*u:.103f)*open*(1.f-phase*.65f)*local;
            if(glm::length(eye-p)<1.35f || w<.005f) continue;
            const V axis=out*std::cos(9.f*phase+i)+Up*std::sin(9.f*phase+i);
            chip(p-axis*w,p+axis*(w*2.1f),w*across,w*glm::cross(axis,across),
                 i%3?Stone*1.64f:light,i%3?.62f:.92f);
            if(i%3==0) tri(p+axis*(w*2.1f),p+w*across,p-w*axis,Cold,.90f);
        }
    }

    void core() const {
        if(!r.exposed) {
            // An interrupt scatters the shell in a brief cold flare. Release
            // instead folds it back into the ground. Neither leaves a target.
            const float t=r.broken?r.breakAge/.46f:(r.age-r.launchAt)/.23f;
            if(t<0 || t>=1) return;
            const float w=(1.f-t)*.16f;
            for(int j=0;j<27;++j) {
                const V out=radial(j*2.4f);
                const V axis=out+Up*(.37f+std::cos(j*1.61f));
                const V p=r.broken?r.core+axis*(.69f+2.96f*(2-t)*t)-Up*(1.92f*t*t)
                                  :r.core+axis*(1.f-t)-Up*(1.42f*t);
                if(glm::length(p-eye)<1.f) continue;
                chip(p,p+axis*(w*3.f),w*Up,glm::cross(out,Up)*w,
                     r.broken?glm::mix(Ice,Cold,t):Vein,.9f);
            }
            return;
        }

        const V base{r.core.x,r.origin.y+.056f,r.core.z};
        const V path=base-r.emerge;
        const V across=glm::normalize(glm::cross(path,Up));
        const float pressure=glm::clamp(r.age/r.launchAt,0.f,1.f);
        V prev=r.emerge+Up*.049f;
        for(int i=1;i<=22;++i) {
            const float t=i/22.f;
            const V next=glm::mix(r.emerge+Up*.049f,base,t)+across*(i==22?0.f:.27f*std::sin(i*4.36f));
            const V w=across*.109f;
            const float flash=glm::smoothstep(.15f,.98f,std::cos(16.f*t-9.f*r.age));
            quad(prev-w,prev+w,next+w,next-w,glm::mix(Vein*.68f,Cold,flash));
            prev=next;
        }
        const float size=r.coreRadius;
        chip(base,r.core,r.side*.35f,r.travel*.36f,Vein,.73f);
        // Two opposed faceted irises cut into the sphere. The radius of every
        // luminous edge stays inside the actual shot volume. Four sections of
        // the external shell go dark in sequence, independently of the white
        // impact flash on the interior.
        constexpr int slices=24;
        auto spoke=[&](int i) {
            const float a=(i%slices)*Tau/slices;
            return r.side*std::cos(a)+Up*std::sin(a);
        };
        const float flash=glm::clamp(r.hitFlash,0.f,1.f);
        const int lit=slices*r.coreHp/std::max(1,r.coreMaxHp);
        const float pulse=.5f+.5f*std::sin(8.f*r.age+12.f*pressure*pressure);
        // Keep the shot volume intact but open the shell into thin sparkling
        // fragments locally when running through the otherwise intangible eye.
        const bool inside=glm::length(r.core-eye)<size*1.61f;
        for(int i=0;i<slices;++i) {
            const V x=spoke(i),y=spoke(i+1);
            const V a=r.core+x*size,b=r.core+y*size;
            if(inside) {
                if(glm::length(eye-a)>.8f)
                    tri(a,glm::mix(a,b,.57f),a+(.5f*r.travel-.21f*x)*size,Gold,1);
                continue;
            }
            for(float k:{-1.f,1.f}) {
                const V z=k*r.travel;
                auto at=[&](V axis,float width,float depth) {
                    return r.core+(axis*width+z*depth)*size;
                };
                const V u=at(x,.876f,.475f),v=at(y,.876f,.475f);
                const V e=at(x,.706f,.70f),f=at(y,.706f,.70f);
                const V g=at(x,.61f,.788f),h=at(y,.61f,.788f);
                const bool live=i<lit;
                const int band=i*std::max(1,r.coreMaxHp)%slices;
                const V crust=live?glm::mix(Ember,Gold,pressure*.52f+pulse*.19f):Stone;
                const float key=.71f+.19f*x.y+.096f*glm::dot(x,r.side);
                const V point=at(glm::normalize(x+y),.96f,.28f);
                tri(a,b,point,live?crust*key:Dark,.83f);
                tri(b,v,point,V(.70f,.49f,.41f)*key,.54f);
                tri(v,u,point,live?crust*.53f:Stone,.78f);
                tri(u,a,point,band==0?Stone:crust*.83f,.66f);
                tri(u,v,f,band==0?Dark:crust*key,.89f);
                tri(u,f,e,band==0?Dark:crust,.93f);
                quad(e,f,h,g,Dark);
                // A black slit inside a hot gold iris stays visible at range.
                auto pupil=[&](V q) {
                    const float dx=glm::dot(q,r.side),dy=q.y;
                    return r.core+(r.side*(dx*(.13f+.06f*pulse))+Up*(dy*.53f)
                                  +z*(.971f-.14f*dy*dy))*size;
                };
                const V l=pupil(x),m=pupil(y);
                const V edge=glm::mix(Ember,Gold,.54f+.23f*pulse);
                const V amber=glm::mix(Gold,V(1,.95f,.55f),i%3==0?.83f:.37f+.35f*pressure);
                tri(g,h,m,glm::mix(edge,Ice,flash),1);
                tri(g,m,l,glm::mix(amber,Ice,flash),1);
                tri(l,m,r.core+z*size,glm::mix(Dark,Ice,flash),1);
            }
        }
    }

    void front() const {
        if((!r.warning && !r.wave) || r.broken || r.struck) return;
        const V center=r.wave?r.front:r.origin;
        const float travel=glm::dot(center-r.origin,r.travel);
        const float charge=glm::clamp(r.age/r.launchAt,0.f,1.f);
        const float depth=r.halfDepth;
        const V forward=r.travel*depth;
        const float low=r.gap-r.gapHalfWidth,high=r.gap+r.gapHalfWidth;
        const int count=static_cast<int>(r.clearance.size())-1;
        const float step=2.f*r.halfWidth/count;
        // Split at the exact Voronoi boundaries of the locked cover samples,
        // then clip both sides to the full, centre-passable aperture.
        for(int i=0;i<=count;++i) {
            const float x=-r.halfWidth+step*i;
            if(r.blocked(x,travel)) continue;
            const bool left=x<r.gap;
            const float from=std::max(x-step*.5f,left?-r.halfWidth:high);
            const float to=std::min(x+step*.5f,left?low:r.halfWidth);
            if(to<=from) continue;
            const V a=center+r.side*from,b=center+r.side*to;
            const float spark=.5f+.5f*std::cos(.57f*i-r.age*9.f);
            const float salt=.5f+.5f*std::sin(i*7.89f+1.51f);
            const float phase=.5f+.5f*std::sin(i*2.77f-r.age*14.f);
            const float h=r.wave?r.height:r.height*(.31f+.58f*charge*charge);
            const V seam=Up*.018f;
            const V tint=glm::mix(Ember,Gold,.04f+spark*.41f+charge*.18f);
            // A hairline fixes the two real boundaries. Crystal teeth grow
            // backwards from the front, shedding small glints into the trough.
            const V edge=Up*(.036f+.039f*salt);
            const V nearA=a+forward+seam,nearB=b+forward+seam;
            const V farA=a-forward+seam,farB=b-forward+seam;
            quad(nearA,nearB,nearB+edge,nearA+edge,tint);
            quad(farA,farB,farB+edge,farA+edge,Ember*.84f);
            const V knife=glm::mix(a,b,.18f+.54f*salt);
            const V heel=knife+forward*(.32f+.46f*phase)+Up*h*(.23f+.17f*spark);
            const float peak=i%4==0?1.f:.42f+.37f*salt+.21f*phase;
            const V tip=knife-forward*(.16f+.65f*salt)+Up*(h*peak);
            const V l=glm::mix(a,b,.07f)+seam-forward*.42f;
            const V u=glm::mix(a,b,.96f)+seam-forward*.12f;
            tri(nearA+edge,nearB+edge,heel,tint*.86f,1);
            tri(nearA+edge,heel,l,Ember*.54f,1);
            tri(nearB+edge,heel,u,Ember*.72f,1);
            tri(l,heel,glm::mix(heel,tip,.72f),i%3?tint:Gold,1);
            tri(heel,u,tip,spark>.53f?Gold:Ember,1);
            tri(u,l,tip,tint*.78f,1);
            // The two colours are separated by a bright broken ridge. A
            // dark shard on the retreating face keeps the silhouette porous.
            tri(l,tip,glm::mix(heel,tip,.72f),glm::mix(Gold,Ice,.31f),1);
            const V shard=glm::mix(farA,farB,.83f)+Up*(h*(.19f+.33f*phase));
            tri(farA+edge,farB+edge,shard,tint,1);
            tri(l,farA+edge,shard,Ember*.54f,1);
            if(r.wave && i%3!=1) {
                const float q=std::fmod(r.age*3.89f+i*.618f,1.f);
                const V origin=glm::mix(a,b,.59f)+Up*h*(.15f+q*(1-q)*2.93f);
                const V glint=origin-forward*(.17f+.76f*q);
                const V w=(b-a)*(.25f*(1.f-q));
                tri(glint-w,glint+w,glint-Up*(.13f*q)-forward*(.30f*(1.f-q)),
                    glm::mix(Ice,Ember*.59f,q),1);
            }
        }
        // Cold, inward-facing broken-crystal jambs stand just OUTSIDE the
        // opening. Keep the lane itself entirely clear, including rim bevels.
        for(float k:{-1.f,1.f}) {
            const float x=k<0?low:high;
            if(r.blocked(x+k*.008f,travel)) continue;
            const V p=center+r.side*x;
            const V top=Up*r.height,side=k*r.side*.27f;
            const V outer=p+side,tip=p+top,front=p+forward,back=p-forward;
            tri(front,back,tip,Cold,1);
            tri(front,outer+forward,tip,Cold,1);
            tri(back,outer-forward,tip,Cold,1);
            tri(outer-forward,outer+forward,tip,Cold*.73f,1);
        }
    }

    void draw() const {
        if(!r.active) return;
        if(rig.visible) marrow();
        fracture(false);
        fracture(true);
        core();
        front();
    }
};

// C++17 class template argument deduction for the caller's triangle sink.
template<class Emit>
RiftspineCues(const RiftspineView&,const RiftspineRig&,glm::vec3,Emit)->RiftspineCues<Emit>;

} // namespace silic2
