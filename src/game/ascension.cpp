#include "game/ascension.h"
#include "engine/spatial_world.h"
#include "game/seed_service.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace silic2 {

const char* toString(AscensionCueKind kind) {
    constexpr const char* names[] = {
        "primary", "windup", "special", "empty", "impact", "bounce", "split", "shock", "mark", "pull",
        "drop", "fading", "pickup", "slide_pickup", "reload", "heal", "air_ready", "air_jump",
        "warning", "burn", "cold", "last", "eclipse_in", "eclipse_out", "reward", "open", "bank", "reroll", "pick"
    };
    static_assert(std::size(names) == int(AscensionCueKind::Pick) + 1);
    return int(kind) < int(std::size(names)) ? names[int(kind)] : "none";
}

void Ascension::load(const std::string& path) {
    auto loaded = std::make_shared<const AscensionRules>(loadAscensionRules(path));
    clear();
    config = std::move(loaded);
}

void Ascension::clear() {
    auto loaded = std::move(config);
    *this = Ascension{};
    config = std::move(loaded);
}

void Ascension::reset(uint64_t runSeed, Loadout weapon) {
    if (weapon >= Loadout::Count) throw std::invalid_argument("Invalid Ascension loadout");
    if (!config) load();
    clear();
    seed = runSeed;
    state.rules = config.get();
    state.loadout = weapon;
    state.charge = config->startCharge;
    state.nextXp = config->xp.front();
    state.nextAt = float(config->seconds.front());
}

void Ascension::cue(AscensionCueKind kind, glm::vec3 position, float value,
                    Augment effect, uint32_t enemyId, glm::vec3 direction) {
    state.cues.push_back({nextCue++, kind, position, direction, value, enemyId, effect});
}

void Ascension::trigger(Augment effect) {
    ++state.stats.effects[int(effect)].triggers;
}

void Ascension::updateRewards() {
    int earned = state.pending + state.picks;
    while (earned < MaxPicks && (state.xp >= config->xp[earned] || elapsed + .00001 >= config->seconds[earned])) {
        state.stats.earnedAt[earned] = state.elapsed;
        ++earned;
        ++state.pending;
        cue(AscensionCueKind::Reward, {}, float(state.pending));
    }
    state.nextXp = earned == MaxPicks ? 0 : config->xp[earned];
    state.nextAt = earned == MaxPicks ? 0 : float(config->seconds[earned]);
}

bool Ascension::openDraft() {
    if (!state.pending || state.drafting) return false;
    if (!haveDraft) {
        state.offers = draftOffers(*config, state.loadout, state.levels, seed, state.picks);
        haveDraft = true;
    }
    cancelFire();
    state.drafting = true;
    state.cues.clear();
    cue(AscensionCueKind::Open);
    return true;
}

bool Ascension::bankDraft() {
    if (!state.drafting) return false;
    state.drafting = false;
    state.cues.clear();
    cue(AscensionCueKind::Bank);
    return true;
}

bool Ascension::reroll() {
    if (!state.drafting || !state.rerolls) return false;
    state.offers = draftOffers(*config, state.loadout, state.levels, seed, state.picks, &state.offers);
    --state.rerolls;
    ++state.stats.rerolls;
    state.cues.clear();
    cue(AscensionCueKind::Reroll);
    return true;
}

bool Ascension::choose(int slot) {
    if (!state.drafting || slot < 0 || slot >= int(state.offers.size())) return false;
    const auto id = state.offers[slot];
    if (!config->eligible(state.loadout, state.levels, id)) return false;
    state.stats.choices[state.picks++] = id;
    --state.pending;
    ++state.levels[int(id)];
    haveDraft = state.drafting = false;
    state.cues.clear();
    cue(AscensionCueKind::Pick, {}, float(state.level(id)), id);
    return true;
}

void Ascension::cancelFire() {
    specialTime = state.windup = 0;
    state.specialWindup = false;
    state.movementScale = 1;
}

namespace {
int shardCount(EnemyType type) {
    switch (type) {
        case EnemyType::Chaser: case EnemyType::Hatchling: return 1;
        case EnemyType::Sentry: case EnemyType::ForkHound: case EnemyType::Harrier: return 2;
        case EnemyType::Anchor: case EnemyType::VeilRay: return 3;
        case EnemyType::HangingCenser: case EnemyType::Spawner: return 4;
        default: return 0;
    }
}

// Crystal is level. Land inside the mineral rim at player clearance, including
// when a flying enemy was over a slanted crystal face instead of walkable floor.
bool findLanding(const SpatialWorld* world, glm::vec3 center, float floorY, glm::vec3& result) {
    center.y = floorY;
    const float distance = glm::length(glm::vec2(center.x, center.z));
    if (distance > 98) {
        center.x *= 98 / distance;
        center.z *= 98 / distance;
    }
    const auto tryPoint = [&](glm::vec3 p) {
        if (p.x*p.x + p.z*p.z > 98.1f*98.1f || (world && !world->isWalkable(p))) return false;
        result = p;
        return true;
    };
    if (tryPoint(center)) return true;
    for (int ring = 1; ring <= 20; ++ring) {
        for (int i = 0; i < 12; ++i) {
            const float theta = i * .52359878f;
            if (tryPoint(center + glm::vec3(std::cos(theta), 0, std::sin(theta)) * (ring * .65f))) return true;
        }
    }
    return false;
}
} // namespace

void Ascension::onKill(EnemyType type, glm::vec3 center, bool airborne,
                       const SpatialWorld* world, float floorY) {
    if (!state.rules || state.drafting || type == EnemyType::Unknown || type >= EnemyType::Count) return;
    ++state.stats.kills;
    state.xp += config->killXp;
    updateRewards();
    if (airborne && state.level(Augment::AirborneCircuit) && !usedAirJump && !state.airJump) {
        airTime = config->jumpWindow;
        state.airJump = true;
        cue(AscensionCueKind::AirReady, center, airTime, Augment::AirborneCircuit);
    }
    glm::vec3 point;
    const int count = shardCount(type);
    if (!count || !findLanding(world, center, floorY, point)) return;
    if (state.shards.size() == 96) {
        state.stats.expired += state.shards.front().count;
        state.shards.erase(state.shards.begin());
    }
    glm::vec3 start(point.x, std::max(point.y + .4f, center.y), point.z);
    state.shards.push_back({nextShard++, start, point, config->shardLife, 0, count});
    state.stats.dropped += count;
    cue(AscensionCueKind::Drop, start, float(count));
}

void Ascension::updateShards(float dt, const AscensionInput& input, const SpatialWorld* world,
                             AscensionStep& step) {
    pickupAge += dt;
    const float decay = std::clamp(pickupAge - config->flowGrace, 0.f, dt);
    state.flow = std::max(0.f, state.flow - decay * config->flowDecay);
    const bool sliding = input.sliding || input.rolling;
    const int blood = state.level(Augment::BloodPickup);
    const float radius = (sliding ? config->slideRadius : config->pickupRadius) *
                         (blood ? config->bloodRadius : 1);
    for (auto& shard : state.shards) {
        shard.ttl -= dt;
        if (shard.ttl <= .0002f) {
            state.stats.expired += shard.count;
            continue;
        }
        shard.position.y = std::max(shard.landing.y + .34f, shard.position.y -
                                     (shard.fallSpeed + 12 * dt) * dt);
        shard.fallSpeed += 24 * dt;
        const glm::vec3 offset = shard.position - input.feet;
        if (offset.x*offset.x + offset.z*offset.z > radius*radius ||
            offset.y < -.75f || offset.y > 1.65f ||
            (world && world->raycast(input.feet + glm::vec3(0,.55f,0), shard.position).hit)) {
            if (shard.ttl < 3 && shard.ttl + dt >= 3)
                cue(AscensionCueKind::Fading, shard.position, float(shard.count));
            continue;
        }

        shard.ttl = 0;
        pickupAge = 0;
        state.stats.collected += shard.count;
        state.xp += config->shardXp * shard.count;
        state.charge = std::min(state.charge + shard.count, config->maxCharge);
        state.flow = std::min(100.f, state.flow + config->flowPerShard * shard.count);
        cue(sliding ? AscensionCueKind::SlidePickup : AscensionCueKind::Pickup, shard.position, float(shard.count));
        if (sliding) state.stats.slideCollected += shard.count;
        if (sliding && state.level(Augment::SlideLoader)) {
            state.loaderProgress += shard.count;
            if (state.loaderProgress >= config->loaderCount) {
                state.loaderProgress %= config->loaderCount;
                state.specialCooldown = 0;
                trigger(Augment::SlideLoader);
                cue(AscensionCueKind::Reload, input.feet, 0, Augment::SlideLoader);
            }
        }
        if (blood) {
            state.bloodProgress += shard.count;
            while (state.bloodProgress >= config->bloodCount) {
                state.bloodProgress -= config->bloodCount;
                const float gain = std::min(config->heal * blood, input.maxHp - input.hp - step.heal);
                if (gain <= 0) continue;
                step.heal += gain;
                trigger(Augment::BloodPickup);
                cue(AscensionCueKind::Heal, input.feet, gain, Augment::BloodPickup);
            }
        }
    }
    auto& shards = state.shards;
    shards.erase(std::remove_if(shards.begin(), shards.end(), [](const auto& s){ return s.ttl <= .0002f; }), shards.end());
}

bool Ascension::consumeAirJump() {
    if (!state.airJump || state.drafting) return false;
    state.airJump = false;
    jumped = usedAirJump = true;
    trigger(Augment::AirborneCircuit);
    return true;
}

bool Ascension::aftershock(uint32_t target, int damage) {
    auto it = std::find_if(streaks.begin(), streaks.end(), [&](const auto& s){ return s.target == target; });
    if (it == streaks.end())
        it = streaks.insert(it, {target, 0, config->shockWindow});
    it->damage += damage;
    if (it->damage < config->shockThreshold) return false;
    streaks.erase(it);
    return true;
}

bool Ascension::mark(uint32_t target, glm::vec3 center, bool killed, bool apply) {
    auto& marks = state.marks;
    auto it = std::find_if(marks.begin(), marks.end(), [&](const auto& m){ return m.enemyId == target; });
    if (it == marks.end()) {
        if (!apply) return false;
        cue(AscensionCueKind::Mark, center, config->markTime, Augment::VoidMark, target);
        if (!killed) marks.push_back({target, config->markTime});
    } else if (killed) {
        marks.erase(it);
    } else if (apply) {
        it->ttl = config->markTime;
    }
    return killed;
}

void Ascension::recordVitals(float actualHeal, float actualSelfDamage) {
    if (!state.rules || state.drafting) return;
    state.stats.healed += std::max(0.f, actualHeal);
    state.stats.selfDamage += std::max(0.f, actualSelfDamage);
}

void Ascension::updateEmitter(float dt, const AscensionInput& input, AscensionStep& step) {
    const auto& w = config->emitter(state.loadout);
    const auto& r = *config;
    const auto owns = [&](Augment a) { return state.level(a) > 0; };
    state.movementScale = 1;
    state.lowHp = input.maxHp > 0 && input.hp <= input.maxHp * r.lastHp;
    const bool outer = owns(Augment::Eclipse) &&
        glm::length(glm::vec2(input.feet.x, input.feet.z)) >= r.eclipseRadius;
    if (state.eclipse != outer) {
        state.eclipse = outer;
        cue(outer ? AscensionCueKind::EclipseIn : AscensionCueKind::EclipseOut,
            input.feet, r.eclipseRadius, Augment::Eclipse);
    }

    if (owns(Augment::Redline)) {
        state.heat = std::clamp(state.heat + (input.primary ? dt : -dt * 2) / r.heatTime, 0.f, 1.f);
        if (state.heat < 1) {
            burnTime = 0;
            state.overheated = false;
        } else if (!state.overheated) {
            state.overheated = true;
            cue(AscensionCueKind::Warning, input.feet, r.warningTime, Augment::Redline);
        } else {
            burnTime += dt;
            if (burnTime >= r.warningTime) {
                burnTime -= r.warningTime;
                step.selfDamage = r.burnDamage;
                cue(AscensionCueKind::Burn, input.feet, r.burnDamage, Augment::Redline);
            }
        }
    }

    idle += dt;
    state.coldReady = owns(Augment::ColdStart) && idle >= r.coldTime;
    const int heavy = state.level(Augment::HeavyChamber);
    const float rate = std::pow(r.heavyRate, float(heavy)) * (1 + state.heat * (r.redlineRate - 1));
    auto emit = [&](bool special, float lag) {
        auto& s = step.shots.emplace_back();
        s.id = nextShot++;
        s.pattern = SeedService::deriveSeed(seed ^ s.id, "ascension.pattern");
        s.special = special;
        s.levels = state.levels;
        s.lag = lag;
        auto& e = s.emission;
        e = special ? w.special : w.primary;
        ++state.stats.shots;
        if (!special) cycle = (cycle + 1) % w.cycle;
        s.cold = state.coldReady;
        s.last = !special && cycle == 0 && state.lowHp && owns(Augment::LastChamber);
        s.eclipse = state.eclipse;
        if (s.cold) {
            trigger(Augment::ColdStart);
            cue(AscensionCueKind::Cold, input.feet, r.coldPush, Augment::ColdStart);
            state.coldReady = false;
        }
        // Split Core sets a floor on ordinary penetration. Last Chamber adds
        // two more to that baseline, including on non-piercing emitters.
        if (owns(Augment::SplitCore)) e.pierce = std::max(1, e.pierce);
        if (s.last) {
            e.pierce += 2;
            trigger(Augment::LastChamber);
            cue(AscensionCueKind::Last, input.feet, 2, Augment::LastChamber);
        }
        if (heavy) trigger(Augment::HeavyChamber);
        if (s.eclipse) trigger(Augment::Eclipse);
        if (state.heat > 0) trigger(Augment::Redline);
        e.spread += state.heat * r.redlineSpread;
        e.push = std::min(3.f, (e.push + (s.cold ? r.coldPush : 0.f) + heavy * .035f) *
                                std::pow(r.heavyPush, float(heavy)));
        const double power = e.damage * std::pow(double(r.heavyDamage), heavy);
        auto applyBonus = [](double& carry, double extra) {
            carry += extra;
            const int whole = int(std::floor(carry + .00001));
            carry -= whole;
            return whole;
        };
        for (int i = 0; i < e.count; ++i) {
            if (heavy) s.heavyBonus[i] = applyBonus(heavyCarry[special], power - e.damage);
            if (s.eclipse) s.eclipseBonus[i] = applyBonus(eclipseCarry[special], power * (r.eclipseDamage - 1));
        }
        idle = lag;
    };

    if (input.special && !state.specialWindup) {
        if (state.charge < w.cost || state.specialCooldown > 0) {
            cue(AscensionCueKind::Empty, input.feet, float(w.cost));
        } else {
            state.specialWindup = true;
            specialTime = w.special.windup;
            if (specialTime > 0) cue(AscensionCueKind::Windup, input.feet, specialTime);
        }
    }
    if (state.specialWindup) {
        specialTime -= dt;
        if (specialTime > .000001f) {
            state.windup = 1 - specialTime / w.special.windup;
        } else {
            state.specialWindup = false;
            state.charge -= w.cost;
            ++state.stats.specials;
            state.specialCooldown = w.special.cooldown;
            if (state.loadout == Loadout::RailLance) {
                step.sidestep = w.impulse * (input.strafe < 0 ? -1 : 1);
            } else {
                state.windup = 0;
                step.recoil = w.impulse;
                emit(true, std::max(0.f, -specialTime));
                primaryDelay = std::max(primaryDelay, w.primary.cooldown / rate);
            }
            cue(AscensionCueKind::Special, input.feet, float(w.cost));
        }
        // A dash can run concurrently with Rail charge. Other specials own
        // the emitter until discharge and never double-fire with left-click.
        if (state.loadout != Loadout::RailLance) return;
    }

    if (!input.primary) {
        primaryDelay = std::max(0.f, primaryDelay - dt);
        state.windup = 0;
        return;
    }

    // Preserve the time left after each discharge, so an uneven frame cadence
    // does not silently throttle the tracking weapon or reset Rail timing.
    float remaining = dt;
    while (remaining > .000001f && step.shots.size() < 8) {
        const float wait = std::min(remaining, primaryDelay);
        primaryDelay -= wait;
        remaining -= wait;
        if (remaining <= .000001f) break;
        if (w.primary.windup > 0) {
            const float duration = w.primary.windup / rate;
            if (!state.windup) cue(AscensionCueKind::Windup, input.feet, duration);
            const float needed = duration * (1 - state.windup);
            if (remaining + .000001f < needed) {
                state.windup += remaining / duration;
                state.movementScale = .85f;
                break;
            }
            remaining = std::max(0.f, remaining - needed);
            state.windup = 0;
        }
        emit(false, remaining);
        cue(AscensionCueKind::Primary, input.feet, float(w.primary.count));
        primaryDelay = w.primary.cooldown / rate;
    }
}

AscensionStep Ascension::advance(float dt, const AscensionInput& input, const SpatialWorld* world) {
    AscensionStep result;
    if (!state.rules || state.drafting || dt <= 0 || !std::isfinite(dt)) return result;
    state.cues.clear();
    elapsed += dt;
    state.elapsed = float(elapsed);
    for (auto& s : streaks) s.ttl -= dt;
    streaks.erase(std::remove_if(streaks.begin(), streaks.end(), [](const auto& s){ return s.ttl <= 0; }), streaks.end());
    auto& marks = state.marks;
    for (auto& m : marks) m.ttl -= dt;
    marks.erase(std::remove_if(marks.begin(), marks.end(), [](const auto& m){ return m.ttl <= 0; }), marks.end());
    if (jumped) cue(AscensionCueKind::AirJump, input.feet, 0, Augment::AirborneCircuit);
    jumped = false;
    airTime -= dt;
    if (!input.airborne || airTime <= 0) state.airJump = false;
    if (!input.airborne) usedAirJump = false;
    state.specialCooldown = std::max(0.f, state.specialCooldown - dt * (1 + state.flow * .01f * config->flowHaste));
    updateShards(dt, input, world, result);
    updateRewards();
    updateEmitter(dt, input, result);
    return result;
}

} // namespace silic2
