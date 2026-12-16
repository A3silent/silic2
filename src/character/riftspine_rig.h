#pragma once

#include "game/riftspine.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace silic2 {

// One palette for the whole animal. +Z follows the sampled path. The same
// transforms carry both the static skeleton and the moving marrow between ribs.
struct RiftspineRig {
    enum Joint { Skull, Beak, LeftJaw, RightJaw, Neck, Tail=31 };
    static constexpr int LastSample=(Tail-Neck+1)*2;
    static_assert(LastSample+1 == std::tuple_size<decltype(RiftspineView::spine)>::value);
    std::array<glm::mat4,Tail+1> joint;
    bool visible=false;

    // Two slight swells, pinched at the neck and drawn into a long whip.
    static float girth(int i) {
        constexpr float width[]={
            .89f,1.01f,1.07f,1.10f,1.09f,1.04f,.99f,.95f,.90f,.87f,.88f,.92f,
            .96f,.98f,.97f,.94f,.91f,.85f,.78f,.70f,.61f,.53f,.46f,.39f,
            .33f,.28f,.22f,.14f
        };
        static_assert(sizeof(width)/sizeof(*width)==Tail-Neck+1);
        return width[i-Neck];
    }

    RiftspineRig(const RiftspineView& r,glm::vec3 eye) {
        using V=glm::vec3;
        using M=glm::mat4;
        // The horizontal binormal stays well defined even at the two vertical
        // tangents. Choosing the normal from the camera would roll the animal
        // over when the player runs underneath it.
        const V lateral=glm::cross(V(0,1,0),r.side);
        const float handed=glm::dot(lateral,r.travel)<0.f?-1.f:1.f;
        const float start=glm::smoothstep(r.emergeAt-.18f,r.emergeAt+.32f,r.age);
        const float end=glm::smoothstep(r.diveAt-.58f,r.diveAt-.19f,r.age);
        const float arc=start*(1.f-end);
        const float gasp=.47f+.28f*std::sin(6.5f*r.age)+.25f*std::sin(10.8f*r.age);
        const float gape=arc*(.62f+.38f*gasp)-.48f*(1.f-start+end);
        for(int i=Skull;i<=Tail;++i) {
            if(i>Skull && i<Neck) continue;
            const bool head=i==Skull;
            const int n=head?0:2*(i-Neck+1);
            const V at=r.spine[n];
            V z=r.spine[std::max(0,n-1)]-r.spine[std::min(LastSample,n+1)];
            if(head) z+=r.travel*(.29f*arc);
            z=glm::dot(z,z)<.0001f?r.side:glm::normalize(z);
            const V y=glm::normalize(glm::cross(z,lateral));
            const V x=glm::cross(y,z);
            const float flex=r.age*5.2f-n*.42f;
            const float roll=handed*(head?.19f*arc:.24f*std::sin(flex)+.12f*std::cos(flex*.56f));
            // A local contraction as the player runs through a breach. Shrink
            // longitudinally too, so neither the long tusks nor the tail blade
            // can fill the near plane. Keep the normal matrix invertible.
            const float distance=glm::length(at-eye);
            const float close=head?glm::smoothstep(3.f,7.8f,distance)
                                  :glm::smoothstep(2.6f,5.9f,distance);
            const float taper=head?1.f:girth(i);
            const float breath=head?1.f:1.f+.055f*std::cos(flex*1.3f);
            const float radius=taper*breath;
            const V center=close>.003f?at:at-V(0,20,0);
            M frame(glm::vec4(x,0),glm::vec4(y,0),glm::vec4(z,0),glm::vec4(center,1));
            frame=glm::rotate(frame,roll,V(0,0,1));
            joint[i]=glm::scale(frame,V(radius,radius,1)*std::max(.003f,close));
            visible|=center.y>-(head?5.f:4.f);
        }
        auto hinge=[&](V center,float angle,V axis) {
            return glm::translate(glm::rotate(glm::translate(joint[Skull],center),angle,axis),-center);
        };
        joint[Beak]=hinge({0,.44f,.18f},-.26f*gape,{1,0,0});
        for(int i:{LeftJaw,RightJaw}) {
            const float k=i==LeftJaw?-1.f:1.f;
            const V pivot(k*1.24f,-.56f,.02f);
            const float spread=gape*(.34f+k*.038f*std::cos(r.age*8.f));
            joint[i]=hinge(pivot,spread,glm::normalize(V(.78f,k,.08f*k)));
        }
    }
};

} // namespace silic2
