// World-space cues in the existing depth-tested character batch. Never draw
// entities on a second pass over scenery or over the reticle.
namespace {
using Point=glm::vec3;
const Point Rise{0,1,0}, Frost{.45f,.89f,1.f}, VoidLight{.78f,.43f,1.f};
Point radialXZ(float angle) { return {std::cos(angle),0,std::sin(angle)}; }
}

void CharacterPresentation::ascensionGroundCues(const CharacterView& c) {
    using namespace crystalCombat;
    const bool windup=c.attackPhase==AttackPhase::Windup;
    const bool diving=c.type==EnemyType::Harrier && c.attackPhase==AttackPhase::Attack;
    if(c.type==EnemyType::Harrier && c.attackPhase==AttackPhase::Recovery) {
        // Recovery begins at actual touchdown, even on a miss. A cold spray
        // collapses immediately; never leave an orange hit zone behind.
        const float age=c.attackProgress*HarrierRecovery;
        if(age<.19f) drawPulse({PulseKind::Break,c.lockedTarget+Rise*.10f,{},HarrierRadius,.19f,age});
    }
    if(!windup && !diving) return;
    const float progress=saturate(c.attackProgress);
    if(c.type==EnemyType::Spawner) {
        // Two cracks heave out of the slate. These are possible births, not
        // blast areas: no orange ring and no phantom hatch if play cancels it.
        for(const auto& point:{c.attackStart,c.attackEnd}) {
            for(int i=0;i<6;++i) {
                const Point r=radialXZ(i*Pi/3), side=glm::cross(r,Rise);
                const Point foot=point+r*.31f+Rise*.04f;
                const Point tip=foot-r*(.16f+.13f*progress)+Rise*(.08f+.19f*progress);
                triangle(foot+side*.089f,tip,foot-side*.089f,glm::mix(Point(.41f,.23f,.58f),VoidLight,progress),1);
                triangle(foot+side*.064f,foot-side*.064f,foot+r*(.19f+.21f*progress),VoidLight,1);
            }
        }
        return;
    }
    const bool anchor=c.type==EnemyType::Anchor;
    const bool bite=c.type==EnemyType::Hatchling;
    const float radius=anchor?AnchorRadius:bite?HatchlingRadius:HarrierRadius;
    const int sectors=anchor?3:bite?4:2;
    const int slices=anchor?36:24;
    const float charge=c.type!=EnemyType::Harrier ? progress :
           (diving?HarrierWindup+HarrierDiveTime*progress:HarrierWindup*progress)/(HarrierWindup+HarrierDiveTime);
    const auto center=c.lockedTarget+Rise*.044f;
    const float width=anchor?.16f:.115f;
    const auto lift=Rise*(.058f+.030f*charge);
    // Fixed radius and a low vertical skirt remain visible when crossing at
    // grazing angles. The inner teeth point into the danger zone. Only their
    // brightness and length progress; the outer edge is always authoritative.
    for(int i=0;i<slices;++i) {
        const float a=i*2*Pi/slices, b=(i+.954f)*2*Pi/slices;
        const auto r=radialXZ(a),s=radialXZ(b);
        const auto p=center+radius*r,q=center+radius*s;
        const auto u=p+lift-width*r,v=q+lift-width*s;
        const auto light=float(i%(slices/sectors))/(slices/sectors)<charge ? Hot : Warm;
        triangle(p,q,q+lift,Warm,1); triangle(p,q+lift,p+lift,Warm,1);
        triangle(u,p+lift,q+lift,light,1); triangle(u,q+lift,v,light,1);
        if(i%(slices/sectors)==0) {
            const auto normal=glm::normalize(r+s);
            const auto tangent=glm::cross(normal,Rise);
            const auto start=center+normal*(radius-width)+lift;
            const float tooth=(anchor?.41f:.24f)+.27f*charge;
            triangle(start+tangent*width*1.8f,start-tangent*width*1.8f,start-normal*tooth,Hot,1);
        }
    }
    // Distinct centre silhouettes remain visible from the side: three upright
    // pulse shards, two descending barbs or a small pair of closing jaws.
    for(int i=0;i<sectors;++i) {
        const auto r=radialXZ(i*2.f*Pi/sectors+.51f),s=glm::cross(r,Rise);
        const Point at=center+r*(radius*(.33f-.18f*charge));
        const float high=anchor?.33f:bite?.16f:.57f;
        const Point end=at-r*.18f+Rise*(high*(1-charge)+.095f);
        triangle(at+s*.123f,at-s*.123f,end,Hot,1);
        triangle(at+r*.13f,at-r*.13f,end,Warm,1);
    }
}

void CharacterPresentation::drawMark(const CharacterView& c) {
    // Three orbiting fragments form a violet broken seal around the marked
    // body. It follows live identity, including moving and flying targets.
    const float yaw=std::atan2(c.heading.x,c.heading.z);
    const auto center=c.position+Rise*(c.dimensions.y*.47f);
    const auto point=[&](float a) {
        const auto r=radialXZ(a);
        const auto h=Point(r.x*(c.dimensions.x*.52f+.067f),.097f*std::sin(2*a),
                           r.z*(c.dimensions.z*.52f+.067f));
        return center+Point(h.x*std::cos(yaw)+h.z*std::sin(yaw),h.y,h.z*std::cos(yaw)-h.x*std::sin(yaw));
    };
    for(int i=0;i<3;++i) {
        const float base=time*2.7f+2*Pi*i/3+c.phase;
        for(int j=0;j<5;++j) {
            const auto a=point(base+.235f*j),b=point(base+.235f*(j+1));
            const auto thickness=Rise*(.021f+.009f*j);
            triangle(a-thickness,a+thickness,b+thickness,VoidLight,1);
            triangle(a-thickness,b+thickness,b-thickness,VoidLight,1);
        }
    }
}

void CharacterPresentation::drawPulse(const Pulse& p) {
    const float t=saturate(p.age/p.duration);
    const float f=1.f-t;
    const float scale=1-f*f;
    const auto center=p.position;
    const auto cool=glm::mix(Point(.19f,.33f,.65f),Frost,f);
    const auto violet=glm::mix(Point(.34f,.16f,.58f),VoidLight,f);
    auto thorn=[&](Point a,Point b,float width,Point color) {
        const auto axis=directionOr(b-a,Rise);
        const auto x=directionOr(glm::cross(axis,Rise),Point(1,0,0))*width;
        const auto z=glm::cross(x,axis);
        const auto ridge=glm::mix(a,b,.32f);
        triangle(a,ridge+x,b,color,1);triangle(a,ridge-x,b,color*.78f,1);
        triangle(a,ridge+z,b,color,1);triangle(a,ridge-z,b,color*.85f,1);
    };
    if(p.kind==PulseKind::Bounce || p.kind==PulseKind::Split) {
        const bool split=p.kind==PulseKind::Split;
        const auto axis=directionOr(p.direction,{0,0,1});
        const auto side=glm::normalize(glm::cross(axis,std::abs(axis.y)>.99f?Point(1,0,0):Rise));
        for(float k:{-1.f,1.f}) {
            const auto out=glm::normalize(axis+side*(k*(split?.14f:.67f)));
            thorn(center+out*(t*.16f),center+out*p.radius*(.41f+.59f*scale),.056f*f,split?cool:violet);
        }
        if(!split) thorn(center,center+axis*(1.2f*scale+.13f),.084f*f,cool);
        return;
    }
    const bool pull=p.kind==PulseKind::Pull;
    const bool shock=p.kind==PulseKind::Shock;
    const bool ground=p.kind==PulseKind::Pulse || p.kind==PulseKind::Bite || p.kind==PulseKind::AirJump;
    if(pull || shock || ground) {
        const float radius=p.radius*(pull?f:.16f+.84f*scale);
        const int n=shock||pull?24:16;
        for(int i=0;i<n;++i) {
            const auto a=radialXZ((i+.03f)*2.f*Pi/n+t*.66f);
            const auto b=radialXZ((i+.86f)*2.f*Pi/n+t*.66f);
            const auto eye=center+Rise*(ground?.073f:.046f*std::sin(4.f*i));
            const auto edge=eye+a*radius;
            const auto inset=eye+b*radius;
            const auto y=Rise*(f*(shock?.115f:.072f));
            triangle(edge+y,inset,edge-y,pull?violet:cool,1);
            triangle(edge,inset,eye+a*(radius-.12f*f),pull?violet:cool,1);
            if(i%3==0) {
                if(pull) thorn(edge+a*(.11f*radius),eye+a*radius*.72f-Rise*.13f,.085f*f,violet);
                else thorn(edge,edge+Rise*(f*(shock?.55f:.24f)),.052f*f,cool);
            }
        }
        return;
    }
    // Break / hatch / initial mark: a compact spray of asymmetric mineral fins.
    const bool mark=p.kind==PulseKind::Mark;
    for(int i=0;i<9;++i) {
        const auto axis=radialXZ(i*2.4f)+Rise*(.16f+.55f*std::sin(i*1.35f));
        const auto a=center+axis*(p.radius*scale);
        thorn(a,a+axis*(.37f*f)+Rise*.14f,.070f*f,mark?violet:cool);
    }
}
