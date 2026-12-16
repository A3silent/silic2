#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace silic2 {

class SpatialWorld;

// A single locked crossing. All positions, extents and speeds are in world metres.
// Ages are simulation seconds relative to the first visible warning.
struct RiftspineView {
    bool active = false;
    uint32_t passId = 0; // one-based, stable across warning, breach and withdrawal
    float age = 0, emergeAt = 1.1f, diveAt = 4.1f, endAt = 7.6f;
    // Head centre first. Consecutive samples are 1m apart along the path, including
    // the portions still underground. side points in the direction of the breach.
    std::array<glm::vec3, 57> spine{};
    glm::vec3 emerge{0}, dive{0}, side{1,0,0}, travel{0,0,1};

    // Standing tell at origin, then a finite, moving broken front at front.
    // Each arm spans signed distances along side, omitting the open interval
    // (gap - gapHalfWidth, gap + gapHalfWidth). Both anchors lie on the floor.
    glm::vec3 origin{0}, front{0};
    float halfWidth = 19.f, gap = 6.f, gapHalfWidth = 2.65f;
    float height = .52f, halfDepth = .44f;
    float launchAt = 3.55f, finishAt = 6.f, speed = 15.f;
    bool warning = false, wave = false, struck = false;
    // Cue prediction only. The front keeps its locked speed and direction.
    // Cap a roll or impulse at sprint speed so a brief displacement cannot
    // cancel the approach estimate for a player running with the crest.
    glm::vec3 playerVelocity{0};
    float closingSpeed() const {
        const float along=playerVelocity.x*travel.x+playerVelocity.z*travel.z;
        const float stride=std::isfinite(along) ? std::clamp(along,-10.f,10.f) : 0.f;
        return std::max(1.f,speed-stride);
    }
    // The floor is sampled once at lock. Each strip cuts off at the first
    // wall. Collision and drawing both stop there, even after the crest passes.
    std::array<float, 89> clearance{};
    bool blocked(float lateral, float distance) const {
        const float f = std::clamp(.5f + .5f*lateral/halfWidth,0.f,1.f);
        const float stop = clearance[size_t(f*(clearance.size()-1)+.5f)];
        return stop!=0.f && distance>=stop;
    }

    // A stationary sphere just above the seam. Break before release to cancel
    // the entire front. A broken or spent core is never a target.
    glm::vec3 core{0};
    float coreRadius = 1.2f, hitFlash = 0, breakAge = 99.f; // flash 1..0
    int coreHp = 0, coreMaxHp = 4;
    bool exposed = false, broken = false;

    // Time to the leading edge, for sound and HUD only. Before release the
    // seam stays still while the player can run into a gap or past the seam.
    std::optional<float> incomingAt(glm::vec3 feet) const {
        if (!active || (!warning && !wave) || broken || struck || speed<=0 || halfWidth<=0) return {};
        const auto inPath=[&](float x,float depth) {
            return std::abs(x)<=halfWidth && !(x>gap-gapHalfWidth && x<gap+gapHalfWidth)
                && depth>=0 && depth<=speed*(finishAt-launchAt) && !blocked(x,depth);
        };
        const float x=glm::dot(feet-origin,side);
        const float depth=glm::dot(feet-origin,travel)-halfDepth;
        const float distance=glm::dot(feet-front,travel)-halfDepth;
        if (!inPath(x,depth) || !(distance>=0)) return {};
        const float closing=closingSpeed();
        if (wave) return distance/closing;
        const float wait=std::max(0.f,launchAt-age);
        const float atLaunch=depth+(speed-closing)*wait;
        const float lateral=glm::dot(playerVelocity,side);
        const float shift=std::isfinite(lateral) ? std::clamp(lateral,-10.f,10.f)*wait : 0.f;
        if (!inPath(x+shift,atLaunch)) return {};
        return wait+atLaunch/closing;
    }
};

enum class RiftOutcome : uint8_t { None, Interrupted, Strike, Jump, Gap, Flank, Clear };
const char* toString(RiftOutcome outcome);

struct RiftspineStats {
    int warnings = 0, waves = 0, interruptions = 0, strikes = 0;
    int coreHits = 0, coreDamage = 0;
};

// The fossil itself is intangible. Only the exposed sphere can receive a direct
// shot, and only the two low travelling arms can deal damage.
class Riftspine {
public:
    void reset(uint64_t seed);
    const RiftspineView& view() const { return state; }
    const RiftspineStats& stats() const { return counts; }
    RiftOutcome outcome() const { return resolved; }

    // Sweep ordinary shots against the last visible frame, then advance once.
    // 'delay' handles shots emitted partway through this simulation step.
    float coreFraction(glm::vec3 from, glm::vec3 to, float delay, float duration) const;
    int hitCore(int damage);
    // Returns the attempted damage, once at most for each crossing.
    float advance(float dt, glm::vec3 previousFeet, glm::vec3 feet, glm::vec3 look,
                  const SpatialWorld* world, float floorY);

private:
    RiftspineView state;
    RiftspineStats counts;
    RiftOutcome resolved = RiftOutcome::None, crossing = RiftOutcome::Clear;
    uint64_t seed = 0;
    double clock = 0, warningAt = 4.5;
    glm::vec3 velocity{0};
    std::array<glm::vec3, 97> arc{};
    std::array<float, 97> distance{};
    bool lockPass(glm::vec3 feet, glm::vec3 look, const SpatialWorld* world);
    void pose();
    bool intersects(float fromAge, float toAge, glm::vec3 from, glm::vec3 to);
};

} // namespace silic2
