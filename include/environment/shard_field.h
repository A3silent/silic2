#pragma once

#include "game/ascension.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace silic2 {

// Pure presentation data for the Crystal floor and the short pickup trails.
// The simulation owns every live shard and the exact activation boundary.
class ShardField {
public:
    struct Gem {
        glm::vec4 center; // world position, half height
        glm::vec4 face;   // complex rotation scaled by radius, luminance, glint
    };

    // One cluster per kill, up to four gems and two falling slivers.
    // A short bounded FIFO suffices even when a slide sweeps up many clusters.
    static constexpr std::size_t MaxPickups = 24;
    static constexpr std::size_t MaxGems = (96+MaxPickups)*6;

    const Gem* data() const { return gems.data(); }

    void bind(const AscensionView* state) {
        if (!state || !state->rules) {
            reset();
            return;
        }
        view = state;
    }

    void reset() {
        view = nullptr;
        next = 0;
        count = 0;
        crossedAt = -1;
    }

    void consume(const AscensionView& state, std::uint64_t lastCueId) {
        using Kind = AscensionCueKind;
        for (const auto& cue : state.cues) {
            if (cue.id <= lastCueId) continue;
            if (cue.kind == Kind::Pickup || cue.kind == Kind::SlidePickup) {
                pickups[next] = {cue.position, state.elapsed, state.flow * .01f, cue.kind == Kind::SlidePickup};
                next = (next+1) % pickups.size();
                count = std::min(count+1,pickups.size());
            } else if (cue.kind == Kind::EclipseIn || cue.kind == Kind::EclipseOut) {
                // Preserve continuity even when a player reverses mid-transition.
                const bool inside = cue.kind == Kind::EclipseIn;
                previous = crossedAt < 0 ? float(!inside) : blend(state.elapsed, !inside);
                crossedAt = state.elapsed;
            }
        }
    }

    float radius() const {
        return view && view->level(Augment::Eclipse) ? view->rules->eclipseRadius : 0.f;
    }

    float eclipse() const {
        return radius() > 0 ? blend(view->elapsed,view->eclipse) : 0.f;
    }

    std::size_t build(const glm::mat4& camera, const glm::mat4& projection) {
        used = 0;
        if (!view) return used;
        for (const auto& s : view->shards) {
            // Conservative eye-space bound including the longest falling tail.
            const glm::vec3 p(camera*glm::vec4(s.position,1));
            const float r = 1.f;
            if (s.ttl <= 0 || s.count <= 0 || p.z > r ||
                (std::abs(p.x)-r)*projection[0][0] > -p.z+r ||
                (std::abs(p.y)-r)*projection[1][1] > -p.z+r) continue;
            cluster(s);
        }
        for (std::size_t i=0; i<count; ++i) {
            const auto& pickup = pickups[i];
            const float age = view->elapsed-pickup.time;
            if (age >= 0 && age < .36f) trail(pickup,age,camera);
        }
        return used;
    }

private:
    struct Pickup {
        glm::vec3 origin;
        float time, flow;
        bool sliding;
    };
    const AscensionView* view = nullptr;
    std::array<Pickup,MaxPickups> pickups{};
    std::array<Gem,MaxGems> gems;
    std::size_t used = 0;
    std::size_t next = 0, count = 0;
    float crossedAt = -1, previous = 0;

    float blend(float now, bool active) const {
        if (crossedAt < 0) return float(active);
        const float t = std::clamp((now-crossedAt)/.28f, 0.f, 1.f);
        return previous + (float(active)-previous)*t*t*(3-2*t);
    }

    void add(glm::vec3 p, float h, float r, float spin, float light, float glint) {
        if (used < gems.size())
            gems[used++] = {{p,h},{r*std::cos(spin),r*std::sin(spin),light,glint}};
    }

    void cluster(const ShardView& s) {
        const float age = view->rules->shardLife-s.ttl;
        // Match the Fading cue, which starts three seconds before expiry.
        const float urgency = std::clamp(1.f-s.ttl/3.f,0.f,1.f);
        const float pulse = .5f+.5f*std::cos(urgency*(25.f+12.f*urgency));
        const float light = (1.f-urgency*(.76f-.53f*pulse))*
                            std::clamp(.2f+s.ttl*3.5f,0.f,1.f);
        const float spin = float(s.id%64)*2.4f + age*1.56f;
        const float gap = s.position.y-s.landing.y-.34f;
        const float landing = 1.f-std::clamp(gap*3.f,0.f,1.f);
        const float pulseHeight = .03f*std::sin(spin*2.3f)*landing;
        const auto center = s.position+glm::vec3(0,pulseHeight,0);
        add(center,.238f,.128f,spin,light,.18f+.2f*landing);

        // Additional units are smaller orbiting facets, all close to the same pickup.
        for (int i=1; i<std::min(s.count,5); ++i) {
            const float a = .72f*spin + (i-1)*6.2831853f/(s.count-1);
            const glm::vec3 offset(.232f*std::cos(a),.09f*std::sin(2*a)-.026f,.232f*std::sin(a));
            add(center+offset,.124f,.067f,a,.91f*light,.61f);
        }
        const float tail = std::clamp(std::min(gap,s.fallSpeed*.08f),0.f,1.f);
        if (tail > .05f) {
            add(center+glm::vec3(.042f,.36f*tail,0),.099f*tail,.047f,spin,.8f*light,.1f);
            add(center+glm::vec3(-.07f,.57f*tail,0),.073f*tail,.03f,spin,.62f*light,.05f);
        }
    }

    void trail(const Pickup& pickup, float age, const glm::mat4& camera) {
        // Move fragments from their actual collection point into the lower
        // peripheral view. Keep perspective, occlusion and the aiming area free.
        const glm::vec3 source(camera*glm::vec4(pickup.origin,1));
        const float side = std::clamp(source.x*2.f,-1.f,1.f);
        const glm::vec3 end(.48f*side,-.36f,-.82f);
        const int streams = pickup.sliding ? 6 : 4;
        for (int i=0; i<streams; ++i) {
            const float t = (age+.03f-.016f*i)/.29f;
            if (t < 0 || t >= 1) continue;
            const float arc = 4*t*(1-t);
            glm::vec3 p = glm::mix(source,end,t);
            p.y += (.14f+.056f*(i%3))*arc;
            p.x += (i%2 ? .11f : -.11f)*arc;
            if (p.z > -.18f) continue;
            const float scale = std::min(1.f,-p.z)*(.83f-.37f*t);
            const float light = (.72f+.28f*pickup.flow)*(1-t*t);
            const auto world = glm::transpose(glm::mat3(camera))*(p-glm::vec3(camera[3]));
            add(world,(pickup.sliding?.049f:.035f)*scale,.022f*scale,4*t+i,light,
                pickup.sliding?.9f:.4f);
        }
    }
};
}
