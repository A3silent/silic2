#include "game/riftspine.h"
#include "game/seed_service.h"
#include "engine/spatial_world.h"

#include <algorithm>
#include <cmath>
#include <glm/glm.hpp>

namespace silic2 {
namespace {
using Vec = glm::vec3;
constexpr float Pi = 3.14159265359f;
constexpr Vec Up{0,1,0};

Vec horizontal(Vec v) { return {v.x,0,v.z}; }

Vec rotated(Vec v, float radians) {
    const float c = std::cos(radians), s = std::sin(radians);
    return {c*v.x-s*v.z, 0, s*v.x+c*v.z};
}

// Predict only at the instant the seam appears. A sustained tangent near the
// rim is much more likely to bend around the centre than continue off the map.
Vec lead(Vec feet, Vec velocity, float seconds) {
    const Vec radial = horizontal(feet);
    const float radius = glm::length(radial), speed = glm::length(velocity);
    if (speed < .4f) return {};
    if (speed > 10.f) velocity *= 10.f / speed;
    if (radius > 13.f && std::abs(glm::dot(radial,velocity)) < .46f*radius*glm::length(velocity)) {
        const float turn = seconds*glm::dot(rotated(radial,Pi*.5f),velocity)/(radius*radius);
        return rotated(radial,turn) - radial;
    }
    return velocity * seconds;
}

// Clip a linear, relative trajectory to one slab, returning the time interval
// still inside every slab seen so far. This catches slides, rolls and impulses
// that can travel farther than the entire width of the front in one update.
bool clip(float a, float b, float low, float high, float& enter, float& leave) {
    if (std::abs(b-a) < 1.e-7f) return a >= low && a <= high;
    float t0=(low-a)/(b-a), t1=(high-a)/(b-a);
    if (t0>t1) std::swap(t0,t1);
    enter=std::max(enter,t0);
    leave=std::min(leave,t1);
    return enter<=leave;
}
} // namespace

const char* toString(RiftOutcome outcome) {
    switch (outcome) {
        case RiftOutcome::Interrupted: return "interrupted";
        case RiftOutcome::Strike: return "strike";
        case RiftOutcome::Jump: return "jump";
        case RiftOutcome::Gap: return "gap";
        case RiftOutcome::Flank: return "flank";
        case RiftOutcome::Clear: return "clear";
        case RiftOutcome::None: return "none";
    }
    return "none";
}

void Riftspine::reset(uint64_t runSeed) {
    *this = Riftspine{};
    seed = runSeed;
}

bool Riftspine::lockPass(Vec feet, Vec look, const SpatialWorld* world) {
    const bool first = !counts.warnings;
    const auto bits = SeedService::deriveSeed(seed+counts.warnings,"ascension.riftspine");
    const auto unit = [bits](int shift) { return float((bits>>shift)&255) / 255.f; };
    const float sign = first || (bits&1) ? 1.f : -1.f;
    RiftspineView v;
    if (!first) {
        v.launchAt = 2.25f + unit(8)*.5f;
        v.speed = 16.f + unit(16)*2.f;
        v.halfWidth = 22.f;
        v.gapHalfWidth = 2.3f;
        v.gap = (bits&2 ? -1.f : 1.f) * (6.5f+unit(24)*3.5f);
    }

    // The first seam teaches both the target and the gap. Wait for an open
    // sightline if looking into a wall or directly up/down. In a shorter lane
    // place it in front of cover instead of swinging it behind the camera.
    if (first && std::abs(look.y)>.32f) return false;
    look = horizontal(look);
    if (glm::length(look)<.001f) look={0,0,-1};
    look=glm::normalize(look);
    const auto prediction = lead(feet,velocity,first ? 2.8f : v.launchAt+.75f);
    const Vec aim = glm::normalize(look + prediction*(first ? .007f : .014f));
    float depthLimit = 45.f;
    if (first && world) {
        const Vec eye=feet+Up*1.58f;
        const auto obstruction=world->raycast(eye,eye+look*48.f,.3f);
        if (obstruction.hit) depthLimit=48.f*obstruction.fraction-2.5f;
        if (depthLimit<std::max(15.f,glm::dot(velocity,look)*1.8f+3.f)) return false;
    }
    // A stationary first player sees the whole arch in the starting 45 degree
    // vertical lens. Around the central crystal or at the rim, prefer a clear
    // nearby bearing to spawning a target inside or behind a solid surface.
    bool found = false;
    for (float yaw : {0.f, .48f,-.48f, .94f,-.94f, 1.46f,-1.46f, 2.05f,-2.05f, 2.68f,-2.68f, Pi}) {
        const Vec ahead = rotated(aim,sign*yaw);
        v.travel = -ahead;
        v.side = sign*glm::cross(ahead,Up);
        const float depth = std::min(depthLimit,24.f + std::clamp(glm::dot(ahead,prediction)*.67f,-7.f,20.f));
        const float offset = std::clamp(glm::dot(v.side,prediction)*.77f,-17.f,17.f);
        v.origin = feet + ahead*depth + v.side*offset;
        // The wake may lead a long lateral sprint by several body lengths.
        // Leave its core on the near side of that same seam, within view.
        const float towardEye=std::abs(offset)<5.f ? (yaw<0 ? 5.f : -5.f)
            : -std::copysign(std::max(5.f,std::abs(offset)-2.f),offset);
        v.core = v.origin + Up*1.58f + v.side*towardEye;
        if (first && glm::dot(look,glm::normalize(horizontal(v.core-feet)))<.89f) continue;
        if (world) {
            const Vec eye = feet + Up*1.58f;
            if (world->intersectsSweep(eye,v.core,.15f) ||
                world->intersectsSweep(v.core,v.core+Up*.01f,v.coreRadius) ||
                world->intersectsSweep(feet+Up*.35f,v.origin+Up*.35f,.2f)) continue;
        }
        v.finishAt = v.launchAt + (depth + 12.f) / v.speed;
        if (std::abs(v.gap-towardEye)<v.gapHalfWidth+v.coreRadius+.5f) v.gap=-v.gap;
        found = true;
        break;
    }
    if (!found) return false;

    if (world) {
        const float reach=(v.finishAt-v.launchAt)*v.speed;
        for (size_t i=0; i<v.clearance.size(); ++i) {
            const float x=(2.f*float(i)/float(v.clearance.size()-1)-1.f)*v.halfWidth;
            const Vec source=v.origin+v.side*x+Up*(v.height*.5f);
            const auto hit=world->raycast(source,source+v.travel*reach);
            if (hit.hit) {
                const float stop=hit.fraction*reach-v.halfDepth;
                v.clearance[i]=stop>0 ? stop : -1.f;
            }
        }
    }

    // One arch-length table per crossing. The path leans in depth and changes
    // pitch along its length. The head slows at the crest and dives faster.
    const float span = first ? 20.f : 18.f+unit(32)*5.f;
    const float height = first ? 10.8f : 10.f+unit(40)*4.f;
    const float bend = first ? 1.8f : 2.f+unit(48)*2.f;
    for (size_t i=0; i<arc.size(); ++i) {
        const float u = float(i)/float(arc.size()-1), angle = Pi*u;
        const float rise = std::sin(angle);
        arc[i] = v.origin - v.side*(span*std::cos(angle))
            + Up*(height*rise*(1.f+.08f*std::sin(2*angle)))
            - v.travel*(8.f-bend*std::sin(2*angle)-1.2f*std::cos(angle));
        if (i) distance[i] = distance[i-1] + glm::length(arc[i]-arc[i-1]);
    }
    v.emerge=arc.front();
    v.dive=arc.back();
    v.dive.y=v.emerge.y;
    v.endAt=std::max(v.finishAt+.5f,v.diveAt + 64.f*(v.diveAt-v.emergeAt)/(1.25f*distance.back()));
    v.active=v.exposed=v.warning=true;
    v.passId=++counts.warnings;
    v.coreHp=v.coreMaxHp;
    state=v;
    resolved=RiftOutcome::None;
    crossing=RiftOutcome::Clear;
    return true;
}

void Riftspine::pose() {
    auto& v=state;
    const float phase=(v.age-v.emergeAt)/(v.diveAt-v.emergeAt);
    const float progress = phase<0 ? phase*1.25f : phase>1 ? 1.f+(phase-1.f)*1.25f :
        phase + .25f*std::sin(2.f*Pi*phase)/(2.f*Pi);
    // Extending the entry and exit tangents keeps all frames well-defined,
    // including samples below the floor during emergence and withdrawal.
    size_t next=distance.size()-1;
    for (size_t i=0; i<v.spine.size(); ++i) {
        const float s=progress*distance.back()-float(i);
        while (next>1 && distance[next-1]>s) --next;
        const float t=(s-distance[next-1])/(distance[next]-distance[next-1]);
        v.spine[i]=glm::mix(arc[next-1],arc[next],t);
    }
}

float Riftspine::coreFraction(Vec from, Vec to, float delay, float duration) const {
    const auto& v=state;
    if (!v.exposed) return 2.f;
    const Vec delta=to-from, q=from-v.core;
    const float a=glm::dot(delta,delta), b=glm::dot(q,delta);
    const float c=glm::dot(q,q)-v.coreRadius*v.coreRadius;
    const float disc=b*b-a*c;
    if (a<1.e-10f || disc<0.f) return 2.f;
    const float t=c<=0 ? 0.f : (-b-std::sqrt(disc))/a;
    if (t<0 || t>1 || v.age+delay+duration*t>=v.launchAt) return 2.f;
    return t;
}

int Riftspine::hitCore(int damage) {
    auto& v=state;
    if (!v.exposed || damage<=0) return 0;
    const int taken=std::min(v.coreHp,damage);
    v.coreHp-=taken;
    v.hitFlash=1;
    counts.coreDamage+=taken;
    ++counts.coreHits;
    if (!v.coreHp) {
        ++counts.interruptions;
        v.broken=true;
        v.exposed=v.warning=false;
        v.breakAge=0;
        resolved=RiftOutcome::Interrupted;
    }
    return taken;
}

bool Riftspine::intersects(float fromAge, float toAge, Vec from, Vec to) {
    const auto& v=state;
    float enter=0, leave=1;
    if (!clip(fromAge,toAge,v.launchAt,v.finishAt,enter,leave)) return false;
    const float a=glm::dot(from-v.origin,v.travel) - v.speed*(fromAge-v.launchAt);
    const float b=glm::dot(to-v.origin,v.travel) - v.speed*(toAge-v.launchAt);
    if (!clip(a,b,-v.halfDepth,v.halfDepth,enter,leave)) return false;
    const float x=glm::dot(from-v.origin,v.side), y=glm::dot(to-v.origin,v.side);
    const float low=v.gap-v.gapHalfWidth, high=v.gap+v.gapHalfWidth;
    const float feet=glm::mix(from.y,to.y,enter);
    const float side=glm::mix(x,y,enter);
    if (std::abs(side)>v.halfWidth) crossing=RiftOutcome::Flank;
    else if (side>low && side<high) crossing=RiftOutcome::Gap;
    else if (feet>v.origin.y+v.height) crossing=RiftOutcome::Jump;
    if (!clip(from.y,to.y,v.origin.y-.1f,v.origin.y+v.height,enter,leave)) return false;
    auto arm = [&](float start, float end) {
        float t=enter, last=leave;
        if (!clip(x,y,start,end,t,last)) return false;
        // Cover on this strip of the floor shields the far side. The fossil
        // passes through stone, but a wave hidden behind the spire cannot hit.
        return !v.blocked(glm::mix(x,y,t),v.speed*(glm::mix(fromAge,toAge,t)-v.launchAt));
    };
    return arm(-v.halfWidth,low) || arm(high,v.halfWidth);
}

float Riftspine::advance(float dt, Vec previousFeet, Vec feet, Vec look,
                         const SpatialWorld* world, float floorY) {
    if (dt<=0 || !std::isfinite(dt)) return 0;
    clock+=dt;
    const Vec motion=horizontal(feet-previousFeet)/dt;
    velocity=glm::mix(velocity,motion,1.f-std::exp(-dt*4.f));
    auto& v=state;
    if (!v.active) {
        if (clock<warningAt) return 0;
        if (!lockPass({feet.x,floorY,feet.z},look,world)) {
            warningAt=clock+.25;
            if (warningAt>35. && warningAt<52.) warningAt=52.;
            return 0;
        }
    }
    const float fromAge=v.age;
    v.playerVelocity=velocity;
    v.age=float(clock-warningAt);
    v.hitFlash=std::max(0.f,v.hitFlash-dt*7.f);
    if (v.broken) v.breakAge+=dt;
    const bool released=v.age>=v.launchAt;
    if (v.warning && released) ++counts.waves;
    v.warning=v.exposed=!v.broken && !released;
    v.front=v.origin+v.travel*(v.speed*std::clamp(v.age-v.launchAt,0.f,v.finishAt-v.launchAt));
    float damage=0;
    if (released && resolved==RiftOutcome::None) {
        if (intersects(fromAge,v.age,previousFeet,feet)) {
            v.struck=true;
            resolved=RiftOutcome::Strike;
            ++counts.strikes;
            damage=v.passId==1 ? 8.f : 12.f;
        } else if (v.age>=v.finishAt) resolved=crossing;
    }
    v.wave=released && resolved==RiftOutcome::None;
    if (v.age<v.endAt) pose();
    else {
        const auto rhythm=SeedService::deriveSeed(seed+v.passId,"ascension.breach.interval");
        const double variation=(rhythm&65535)/65535.;
        const double period=v.passId==1 ? 19.+variation*3. : 25.+variation*10.-std::min(6.,clock/30.);
        warningAt+=period;
        // Leave the 45s transformation and its aftermath free of crossings.
        if (warningAt>35. && warningAt<52.) warningAt=52.+variation*4.;
        v={};
    }
    return damage;
}

} // namespace silic2
