#include "player/weapon.h"
#include "game/ascension.h"
#include "game/riftspine.h"
#include "enemy/enemy_manager.h"

#include <algorithm>
#include <cmath>

namespace silic2 {
namespace {
using Vec = glm::vec3;
using Kind = AscensionCueKind;
using Hit = EnemyManager::BulletHitResult;

Vec horizontal(Vec v) {
    v.y = 0;
    const float length = glm::length(v);
    return length > .0001f ? v / length : Vec(0);
}

void aim(Bullet& b, Vec direction) {
    b.direction = glm::normalize(direction);
    b.velocity = b.direction * b.speed;
}

void spread(Bullet& b, const AscensionShot& shot, int i, const Camera& camera) {
    const auto& e = shot.emission;
    if (!e.spread || (e.count > 1 && i == 0)) return; // one central crystal
    const float angle = (shot.pattern >> 40) * (6.2831853f / 16777216.f) + i * 2.39996323f;
    const float radius = e.count == 1 ? std::sqrt(float(shot.pattern & 65535) / 65535.f) :
                                     std::sqrt(float(i) / (e.count - 1));
    const Vec axis = camera.getRight() * std::cos(angle) + camera.getUp() * std::sin(angle);
    aim(b, b.direction + axis * radius * e.spread);
}
} // namespace

struct AscensionSalvo {
    AscensionShot shot;
    bool hit = false, split = false;
};

// One deterministic simulation step. The enemy manager owns the precise shape
// tests. Never edit the roster or projectile container during a sweep.
class AscensionCombat {
    Ascension& run;
    AscensionStats& stats;
    WeaponUpdateResult& result;
    const Map* map;
    const SpatialWorld* world;
    EnemyManager* enemies;
    Riftspine* rift;
    bool airborne;

    struct Push { uint32_t id; Vec displacement; };
    std::vector<Push> pushes;

    void killed(const Hit& hit) {
        ++result.kills;
        result.killedEnemyTypes.push_back(hit.enemyType);
        run.onKill(hit.enemyType, hit.center, airborne, world, map ? map->getArenaLayout().floorY : 0);
    }

    struct Area {
        Augment effect;
        uint32_t source;
        Vec center;
        int power;
        unsigned generation;
    };
    std::vector<Area> areas;
    std::vector<Bullet> children;
    static constexpr unsigned MaxDepth = 2, PerStep = 48;
    unsigned budget = PerStep;

    bool reserve(unsigned generation, unsigned count = 1) {
        if (generation > MaxDepth || budget < count) {
            stats.suppressed += count;
            return false;
        }
        budget -= count;
        stats.derived += count;
        return true;
    }

    void queueArea(Augment effect, const Hit& hit, int power, unsigned generation) {
        if (!reserve(generation)) return;
        areas.push_back({effect, hit.id, hit.center, power, generation});
        run.trigger(effect);
        bool shock = effect == Augment::Aftershock;
        run.cue(shock ? Kind::Shock : Kind::Pull, hit.center,
                shock ? run.rules().shockRadius : run.rules().pullRadius, effect, hit.id);
    }

    void area(Area a) {
        const auto& r = run.rules();
        const bool shock = a.effect == Augment::Aftershock;
        const float radius = shock ? r.shockRadius : r.pullRadius;
        // A bounded, stable nearest-first list. Damage never recurses into
        // another shock. An enemy marked earlier can still pull on death.
        struct Target { float distance; uint32_t id; Vec center; };
        std::vector<Target> nearby;
        for (const auto& e : enemies->getEnemies()) {
            if (e.isDead() || e.getId() == a.source) continue;
            const auto center = e.getAABB().getCenter();
            float distance = glm::length(center - a.center);
            if (distance > radius || (world && world->raycast(a.center, center).hit)) continue;
            nearby.push_back({distance, e.getId(), center});
        }
        std::sort(nearby.begin(), nearby.end(), [](const auto& x, const auto& y) {
            return x.distance < y.distance || (x.distance == y.distance && x.id < y.id);
        });
        if (nearby.size() > 8) nearby.resize(8);
        for (const auto& t : nearby) {
            if (!shock) {
                Vec toward = a.center - t.center;
                toward.y = 0;
                float move = std::min(r.pullDistance, glm::length(toward) * .72f);
                pushes.push_back({t.id, horizontal(toward) * move});
                continue;
            }
            const auto hit = enemies->damageEnemy(t.id, a.power);
            if (!hit.hit) continue;
            stats.damage += hit.damage;
            auto& effect = stats.effects[int(a.effect)];
            effect.damage += hit.damage;
            run.cue(Kind::Impact, hit.position, float(hit.damage), a.effect, hit.id);
            if (hit.killed) {
                ++effect.kills;
                killed(hit);
                if (run.mark(hit.id, hit.center, true, false))
                    queueArea(Augment::VoidMark, hit, 0, a.generation + 1);
            }
        }
    }

    void split(Bullet& b, const Hit& hit) {
        if (b.salvo->split || b.fragment || !reserve(b.generation + 1, 2)) return;
        b.salvo->split = true;
        run.trigger(Augment::SplitCore);
        run.cue(Kind::Split, hit.position, 2, Augment::SplitCore, hit.id, b.direction);
        const auto right = glm::normalize(glm::cross(b.direction,
            std::abs(b.direction.y) > .99f ? Vec(1,0,0) : Vec(0,1,0)));
        for (float sign : {-1.f, 1.f}) {
            auto& c = children.emplace_back(hit.position, b.direction + right * (sign * .14f), b.speed);
            c.salvo = b.salvo;
            c.generation = b.generation + 1;
            c.fragment = true;
            c.damage = std::max(1, int(std::round(b.damage * run.rules().splitDamage)));
            c.pierced[0] = hit.id;
            c.piercedCount = 1;
            c.color = {.20f,.46f,.68f};
            c.length = .48f;
            c.maxLifetime = .55f;
        }
    }

    bool bounce(Bullet& b, const SpatialHit& wall) {
        if (b.reflected || b.fragment || !b.salvo->shot.levels[int(Augment::Ricochet)] ||
            !reserve(b.generation + 1)) return false;
        const auto reflection = glm::reflect(b.direction, wall.normal);
        const auto start = wall.position + reflection * .012f;
        Vec direction = reflection;
        float best = .94f;
        if (enemies) for (const auto& e : enemies->getEnemies()) {
            if (e.isDead()) continue;
            const auto target = e.getAABB().getCenter();
            const auto toward = target - start;
            const float length = glm::length(toward);
            if (length < .05f || length > 36) continue;
            const float score = glm::dot(toward / length, reflection);
            if (score <= best || world->raycast(start, target).hit) continue;
            best = score;
            direction = toward / length;
        }
        ++b.generation;
        b.reflected = true;
        b.position = start;
        b.color = {.24f,.49f,.72f};
        aim(b, direction);
        run.trigger(Augment::Ricochet);
        run.cue(Kind::Bounce, wall.position, 1, Augment::Ricochet, 0, b.direction);
        return true;
    }

    // Credit added damage only, never the overkill part or the same HP twice.
    void credit(const Bullet& b, const Hit& hit) {
        const auto& s = b.salvo->shot;
        const auto& w = run.rules().emitter(run.state.loadout);
        const int nativePierce = s.special ? w.special.pierce : w.primary.pierce;
        Augment source = Augment::Count;
        if (b.fragment) source = Augment::SplitCore;
        else if (b.reflected) source = Augment::Ricochet;
        else if (b.piercedCount > nativePierce) {
            // Split Core fills the missing first penetration before Last
            // Chamber adds its two. Use the build at the instant of emission.
            if (b.piercedCount == 1 && s.levels[int(Augment::SplitCore)]) source = Augment::SplitCore;
            else if (s.last) source = Augment::LastChamber;
        }
        if (source != Augment::Count) {
            auto& e = stats.effects[int(source)];
            e.damage += hit.damage;
            e.kills += hit.killed;
            return;
        }
        int bonus = std::max(0, hit.damage - s.emission.damage);
        if (bonus) {
            auto& heavy = stats.effects[int(Augment::HeavyChamber)];
            auto& dark = stats.effects[int(Augment::Eclipse)];
            int extra = std::min(bonus, s.heavyBonus[b.pellet]);
            heavy.damage += extra;
            dark.damage += bonus - extra;
            if (hit.killed) ++(bonus == extra ? heavy : dark).kills;
        }
    }

    void countHit(AscensionSalvo& salvo) {
        if (!salvo.hit) {
            salvo.hit = true;
            ++result.hits;
            ++stats.hits;
        }
    }

    void impact(Bullet& b, const Hit& hit) {
        const auto& s = b.salvo->shot;
        countHit(*b.salvo);
        stats.damage += hit.damage;
        credit(b, hit);
        run.cue(Kind::Impact, hit.position, float(hit.damage), Augment::Count, hit.id, b.direction);
        if (s.levels[int(Augment::SplitCore)] && b.remaining > 0) split(b, hit);
        if (s.levels[int(Augment::Aftershock)] && run.aftershock(hit.id, hit.damage))
            queueArea(Augment::Aftershock, hit, run.rules().shockDamage * s.levels[int(Augment::Aftershock)],
                      b.generation + 1);
        if (run.mark(hit.id, hit.center, hit.killed, s.levels[int(Augment::VoidMark)] > 0))
            queueArea(Augment::VoidMark, hit, 0, b.generation + 1);
        if (hit.killed) killed(hit);
        else if (s.emission.push > 0) {
            const auto offset = horizontal(b.direction) * s.emission.push;
            auto it = std::find_if(pushes.begin(), pushes.end(), [&](const auto& p){ return p.id == hit.id; });
            if (it == pushes.end()) pushes.push_back({hit.id, offset});
            else it->displacement += offset;
        }
    }

    bool sweep(Bullet& b, float dt, bool justFired) {
        const float step = dt;
        if (justFired) {
            if (world && !b.cameraCentered && world->raycast(b.firingEye, b.position).hit) return false;
            dt = b.salvo->shot.lag;
        }
        if (dt <= 0) return true;
        b.update(dt);
        const SpatialHit wall = world ? world->raycast(b.prevPosition, b.position) : SpatialHit{};
        const float stop = wall.hit ? wall.fraction : 2.f;
        // Only a manually aimed pellet can sever the core. Ricochet lock-on,
        // fragments and secondary areas never select or damage it.
        float core = rift && !b.reflected && !b.fragment && !b.piercedCore
            ? rift->coreFraction(b.prevPosition,b.position,step-dt,dt) : 2.f;
        while (enemies || core < stop) {
            const auto hit = enemies ? enemies->checkBulletHit(b.prevPosition,b.position,b.damage,
                std::min(core,stop),b.pierced.data(),b.piercedCount) : Hit{};
            if (hit.hit) {
                impact(b, hit);
                if (!b.remaining || b.piercedCount >= int(b.pierced.size())) return false;
                b.pierced[b.piercedCount++] = hit.id;
            } else if (core < stop) {
                const int taken = rift->hitCore(b.damage);
                countHit(*b.salvo);
                run.cue(Kind::Impact,glm::mix(b.prevPosition,b.position,core),float(taken),
                        Augment::Count,0,b.direction);
                if (!b.remaining) return false;
                b.piercedCore = true;
                core = 2.f;
            } else break;
            --b.remaining;
        }
        if (wall.hit && !bounce(b, wall)) return false;
        return b.isAlive();
    }

public:
    AscensionCombat(Ascension& run, WeaponUpdateResult& result, const Map* map,
                    EnemyManager* enemies, Riftspine* rift, bool airborne)
        : run(run), stats(run.state.stats), result(result), map(map),
          world(map ? map->getSpatialWorld().get() : nullptr), enemies(enemies), rift(rift), airborne(airborne) {}

    void resolve(std::vector<Bullet>& bullets, size_t existing, float dt) {
        size_t living = 0;
        for (size_t i = 0; i < bullets.size(); ++i) {
            auto& b = bullets[i];
            if (!b.salvo || !sweep(b, dt, i >= existing)) continue;
            if (living != i) bullets[living] = std::move(b);
            ++living;
        }
        bullets.erase(bullets.begin() + living, bullets.end());
        for (auto& child : children) bullets.push_back(std::move(child));
        for (size_t i = 0; i < areas.size(); ++i) area(areas[i]);
        for (const auto& push : pushes) enemies->displaceEnemy(push.id, push.displacement, map);
    }
};

WeaponUpdateResult Weapon::updateAscension(float dt, const Map* map, EnemyManager* enemies,
                                           Ascension& run, const Camera& camera,
                                           const AscensionInput& input, Riftspine* rift) {
    WeaponUpdateResult result;
    if (!run.view().rules || run.view().drafting || dt <= 0 || !std::isfinite(dt)) return result;
    const auto step = run.advance(dt, input, map ? map->getSpatialWorld().get() : nullptr);
    result.shots = int(step.shots.size());
    result.impulse = horizontal(camera.getRight()) * step.sidestep - horizontal(camera.getFront()) * step.recoil;
    result.heal = step.heal;
    result.selfDamage = step.selfDamage;
    const size_t existing = bullets.size();
    for (const auto& shot : step.shots) {
        auto salvo = std::make_shared<AscensionSalvo>();
        salvo->shot = shot;
        const auto& e = shot.emission;
        const auto base = createBullet(camera, input.aimed, e.speed);
        for (int i = 0; i < e.count; ++i) {
            auto& b = bullets.emplace_back(base);
            b.salvo = salvo;
            b.pellet = i;
            b.damage = e.damage + shot.heavyBonus[i] + shot.eclipseBonus[i];
            b.remaining = e.pierce;
            spread(b, shot, i, camera);
            if (run.view().loadout == Loadout::RailLance) {
                b.length = 2.7f;
                b.color = {.29f,.32f,.73f};
            } else if (run.view().loadout == Loadout::ScatterCannon) {
                b.length = .45f;
                b.color = {.18f,.44f,.63f};
            }
            if (shot.special || shot.last || shot.cold) b.color *= 1.35f;
        }
    }
    AscensionCombat(run, result, map, enemies, rift, input.airborne).resolve(bullets, existing, dt);
    return result;
}

} // namespace silic2
