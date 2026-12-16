#include "game/ascension.h"
#include "enemy/enemy_manager.h"
#include "player/weapon.h"
#include "engine/simple_json.h"
#include "test_support.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>

using namespace silic2;
using namespace silic2::test;

namespace {
// Find the desired build through real drafts and commit it with the normal
// survival awards. No test-only upgrade injection or access to private state.
uint64_t build(Ascension& run, Loadout loadout, std::initializer_list<Augment> cards) {
    run.reset(0, loadout);
    for (uint64_t seed = 0; seed < 10000; ++seed) {
        BuildLevels levels{};
        int pick = 0;
        for (auto card : cards) {
            const auto offers = draftOffers(run.rules(), loadout, levels, seed, pick);
            if (std::find(offers.begin(), offers.end(), card) == offers.end()) break;
            ++levels[int(card)];
            ++pick;
        }
        if (pick != int(cards.size())) continue;
        run.reset(seed, loadout);
        run.advance(float(run.rules().seconds[pick-1]), {});
        for (auto card : cards) {
            require(run.openDraft(), "earned survival choice");
            const auto& offers = run.view().offers;
            const auto index = std::find(offers.begin(), offers.end(), card) - offers.begin();
            require(run.choose(int(index)), "apply drafted card");
        }
        return seed;
    }
    throw std::runtime_error("no seed for expected build");
}

void checkDefinitions() {
    const auto rules = loadAscensionRules();
    require(rules.emitter(Loadout::Needler).primary.speed == 195 &&
            rules.card(Augment::BloodPickup).maxLevel == 2, "Crystal balance table");
    require(rules.heavyRate == .80f &&
            rules.card(Augment::HeavyChamber).description[2] == "20% SLOWER FIRE",
            "Heavy Chamber card matches the per-level rate penalty");
    require(rules.bloodCount == 5 && rules.heal == 3 &&
            rules.card(Augment::BloodPickup).description[0] == "5 SHARDS HEAL 3 HP",
            "Blood Pickup card matches the per-level healing threshold");
    std::ifstream input(AscensionPath);
    const std::string raw{std::istreambuf_iterator<char>(input), {}};
    auto rejects = [&](auto mutate, const std::string& field) {
        auto doc = SimpleJson::parse(raw);
        mutate(doc);
        try { parseAscensionRules(doc.toString(), "custom.json"); }
        catch (const std::runtime_error& e) {
            const std::string message = e.what();
            require(message.find("custom.json") != std::string::npos &&
                    message.find(field) != std::string::npos, "diagnostic missing path or field: " + message);
            return;
        }
        require(false, "invalid " + field + " accepted");
    };
    rejects([](auto& d){ d["emitters"][0]["cost"] = -1.; }, "cost");
    rejects([](auto& d){ d["emitters"][2]["primary"]["speed"] = "FAST"; }, "speed");
    rejects([](auto& d){ d["cards"][0]["id"] = "invalid"; }, "id");
    rejects([](auto& d){ d["cards"][1]["id"] = "ricochet"; }, "id");
    rejects([](auto& d){ d["cards"][1]["tags"][0] = "Magic"; }, "tags");
    rejects([](auto& d){ d["cards"][0]["conflicts"].push_back("missing"); }, "conflicts");
    rejects([](auto& d){ d["cards"][1]["maxLevel"] = 8.; }, "maxLevel");
    rejects([](auto& d){ d["cards"][0]["weight"] = 0.; }, "weight");
    rejects([](auto& d){ d["cards"][1]["rarity"] = "mythic"; }, "rarity");
    rejects([](auto& d){ d["cards"][2]["bogus"] = 0.; }, "bogus");
    rejects([](auto& d){ d["xp"][1] = 1.; }, "xp");
    for (double radius : {.25, 1.2, 1.25, 1.3, 1.4, 4.0}) {
        auto doc = SimpleJson::parse(raw);
        doc["pickupRadius"] = doc["slideRadius"] = radius;
        const auto equal = parseAscensionRules(doc.toString(), "equal.json");
        require(equal.pickupRadius == float(radius) && equal.slideRadius == equal.pickupRadius,
                "identical authored pickup radii are valid before float conversion");
        rejects([&](auto& d) {
            d["pickupRadius"] = radius;
            d["slideRadius"] = std::nextafter(radius, 0.0);
        }, "slideRadius");
    }
}

void checkRewards() {
    const auto rules = loadAscensionRules();
    const auto first = draftOffers(rules, Loadout::Needler, {}, 42, 0);
    require(first == Offers{Augment::LastChamber, Augment::Ricochet, Augment::AirborneCircuit} &&
            draftOffers(rules, Loadout::Needler, {}, 42, 0, &first) ==
                Offers{Augment::Redline, Augment::SplitCore, Augment::VoidMark}, "seed 42 reward stream");
    for (const auto weapon : {Loadout::Needler, Loadout::ScatterCannon, Loadout::RailLance}) {
        std::array<int, AugmentCount> seen{};
        for (uint64_t seed = 0; seed < 10000; ++seed) {
            BuildLevels levels{};
            for (int pick = 0; pick < MaxPicks; ++pick) {
                const auto first = draftOffers(rules, weapon, levels, seed, pick);
                const auto second = draftOffers(rules, weapon, levels, seed, pick, &first);
                if (seed % 101 == 0)
                    require(first == draftOffers(rules, weapon, levels, seed, pick) &&
                            second == draftOffers(rules, weapon, levels, seed, pick, &first), "seeded redraw repeats");
                for (auto card : second)
                    require(std::find(first.begin(), first.end(), card) == first.end(), "redraw excludes all three");
                for (const auto& offers : {first, second}) {
                    bool matched = false, core = false;
                    int mask = 0;
                    for (auto card : offers) {
                        const auto& a = rules.card(card);
                        ++seen[int(card)];
                        require(!(mask & (1 << int(card))) && !(mask & a.conflicts), "distinct nonconflicting offers");
                        require(rules.eligible(weapon, levels, card), "no locked, conflicting or maxed card");
                        matched |= (a.tags & rules.emitter(weapon).tags) != 0;
                        core |= a.core && card != Augment::ColdStart && card != Augment::Redline;
                        mask |= 1 << int(card);
                    }
                    require(matched && (pick >= 2 || core), "tag match and early core guarantee");
                }
                const auto& used = seed % 6 == uint64_t(pick) ? second : first;
                ++levels[int(used[(seed / 6 + pick) % 3])];
            }
        }
        require(*std::min_element(seen.begin(), seen.end()) > 0, "all cards offered");
        std::cout << "Ascension " << toString(weapon) << " 10000 seeds x 6 picks and redraws. Offers";
        for (auto count : seen) std::cout << ' ' << count;
        std::cout << '\n';
    }
}

void checkBanking() {
    Ascension run;
    run.reset(42, Loadout::Needler);
    const auto& view = run.view();
    require(!run.openDraft() && !run.reroll() && !run.choose(0), "no unearned drafts");
    run.advance(17.98f, {});
    require(!view.pending, "first survival reward waits eighteen seconds");
    run.advance(.021f, {});
    require(view.pending == 1 && run.openDraft() && !run.openDraft(), "open earned draft once");
    const auto first = view.offers;
    const auto time = view.elapsed;
    run.advance(100, {});
    require(view.elapsed == time && run.reroll() && !run.reroll() && !view.rerolls,
            "draft freezes simulation and allows one redraw");
    const auto second = view.offers;
    require(second != first && run.bankDraft() && !run.choose(0), "banking does not spend a pick");
    run.advance(190, {});
    require(view.pending == 6 && run.openDraft() && view.offers == second, "bank persists across six awards");
    require(!run.choose(-1) && !run.choose(3) && run.choose(1) && !run.choose(2), "commit once");
    require(view.picks == 1 && view.level(second[1]) == 1 && view.stats.choices[0] == second[1],
            "build and history agree");
    for (int i = 1; i < MaxPicks; ++i) require(run.openDraft() && run.choose(0), "saved reward spendable");
    require(!view.pending && view.picks == MaxPicks && !run.openDraft(), "six choices per run");
    run.reset(42, Loadout::Needler);
    require(!view.elapsed && !view.picks && !view.pending && view.rerolls == 1 &&
            view.levels == BuildLevels{} && view.cues.empty(), "reset clears build and cues");
    run.advance(18, {});
    require(run.openDraft() && view.offers == first && run.reroll() && view.offers == second, "same seed restart");
    run.clear();
    require(!run.openDraft() && !view.rules, "endless clear is inert");
}

void checkShards() {
    Ascension run;
    run.reset(7, Loadout::ScatterCannon);
    const auto& view = run.view();
    constexpr glm::vec3 drop{2, 6, 0};
    run.onKill(EnemyType::Spawner, drop, false);
    require(view.stats.dropped == 4 && view.shards.size() == 1 && view.shards.front().count == 4,
            "four spawner shards travel as a cluster");
    run.advance(.1f, {});
    const auto falling = view.shards.front().position.y;
    require(falling > 1 && falling < 6, "airborne loot falls");
    run.advance(1.f, {});
    require(!view.pending && !view.stats.collected, "ordinary reach cannot claim distant loot");
    AscensionInput input;
    input.rolling = true;
    run.advance(.01f, input);
    require(view.shards.empty() && view.stats.slideCollected == 4 && view.flow == 20 &&
            view.charge == 16 && view.xp == 18, "roll doubles reach and awards pickup XP, Flow and Charge");
    run.onKill(EnemyType::Chaser, drop, false);
    require(view.pending == 1 && run.openDraft(), "two kills unlock first pick");
    run.advance(11, input);
    require(view.shards.front().ttl == 10 && view.flow == 20, "time, pickups and decay freeze");
    run.bankDraft();
    run.advance(2.5f, {});
    requireNear(view.flow, 14, .001f, "Flow decays only after grace");
    run.advance(4.6f, {});
    require(view.shards.front().ttl < 3 && view.cues.back().kind == AscensionCueKind::Fading,
            "loot announces final three seconds");
    run.advance(3, input);
    require(view.shards.empty() && view.stats.expired == 1 && view.flow == 0, "expired loot cannot be collected");
    for (int i = 0; i < 5; ++i) run.onKill(EnemyType::Spawner, drop, false);
    input.rolling = false;
    input.sliding = true;
    run.advance(1.f, input);
    require(view.flow == 100 && view.charge == 24 && view.stats.collected == 24, "slide pickup caps");
    run.reset(7, Loadout::ScatterCannon);
    require(view.shards.empty() && view.charge == 12 && !view.flow && !view.stats.collected,
            "fresh economy after retry");
}

void checkEmitters() {
    Ascension run;
    const auto& view = run.view();
    AscensionInput input;
    for (int fps : {30, 60, 144}) {
        run.reset(77, Loadout::Needler);
        input = {};
        input.primary = true;
        int count = 0;
        for (int i = 0; i < fps * 3; ++i) {
            auto step = run.advance(1.f / fps, input);
            for (const auto& shot : step.shots) {
                require(shot.id == uint64_t(++count) && shot.emission.speed == 195 &&
                        shot.emission.count == 1 && shot.emission.damage == 1, "one tracking bolt");
            }
        }
        require(count == 100, "Needler cadence independent of frame rate");
    }
    input = {};
    input.special = true;
    auto blast = run.advance(.01f, input);
    require(blast.recoil > 0 && blast.shots.size() == 1 && blast.shots.front().emission.count == 11 &&
            view.charge == 6 && view.stats.specials == 1, "Needler burst pays once and recoils");
    require(run.advance(.02f, input).shots.empty() && view.charge == 6, "special cooldown gates burst");
    run.reset(77, Loadout::ScatterCannon);
    input = {};
    input.primary = true;
    const auto scatter = run.advance(.01f, input).shots.front().emission;
    require(scatter.count == 11 && scatter.spread > .1f && scatter.push > 0, "Scatter close blast");
    require(run.advance(.369f, input).shots.empty() && run.advance(.002f, input).shots.size() == 1,
            "Scatter fires again after a 380 ms cooldown");
    input = {};
    input.special = true;
    require(run.advance(.1f, input).shots.empty() && view.specialWindup && view.charge == 12,
            "focus burst winds up before payment");
    run.cancelFire();
    require(run.advance(1, {}).shots.empty() && !view.windup && view.charge == 12,
            "menu cancels focus without an accidental burst");
    run.advance(.1f, input);
    const auto focus = run.advance(.17f, {}).shots.front().emission;
    require(view.charge == 7 && focus.pierce > 0 && focus.spread < scatter.spread / 4,
            "focused special pierces with narrow spread");
    run.reset(77, Loadout::RailLance);
    input = {};
    input.primary = true;
    require(run.advance(.3f, input).shots.empty() && view.windup > .5f && view.movementScale < 1,
            "charged Lance restricts normal movement");
    require(run.advance(.1f, {}).shots.empty() && !view.windup && view.movementScale == 1,
            "release cancels Rail windup");
    require(run.advance(.2f, input).shots.empty(), "recharging starts from zero");
    require(run.advance(.179f, input).shots.empty(), "Rail waits for its full 380 ms windup");
    const auto lance = run.advance(.001f, input).shots.at(0).emission;
    require(lance.speed > 600 && lance.pierce == 3 && !lance.spread, "precision piercing Lance");
    require(run.advance(.12f, input).shots.empty() && !view.windup &&
            run.advance(.379f, input).shots.empty() && run.advance(.001f, input).shots.size() == 1,
            "Rail recovers for 120 ms and then charges the next shot");
    input = {};
    input.strafe = -1; input.special = true;
    auto pulse = run.advance(.01f, input);
    require(pulse.shots.empty() && pulse.sidestep == -5 && view.charge == 8 && view.stats.specials == 1,
            "Rail mobility pulse follows strafe and does not count as a shot");
}

void checkCrystalCombat() {
    Map map;
    require(map.loadFromFile("res/maps/starry_crystal_arena.json"), "load Crystal for power tests");
    const auto world = map.getSpatialWorld();
    Ascension run;
    run.reset(5, Loadout::RailLance);
    const auto& view = run.view();
    auto checkDrop = [&](glm::vec3 position) {
        position.y = 9;
        run.onKill(EnemyType::VeilRay, position, false, world.get(), map.getArenaLayout().floorY);
        require(view.shards.size() == 1, "airborne target drops loot");
        AscensionInput input;
        input.feet = view.shards.front().landing;
        require(world->isWalkable(input.feet), "loot landing has player clearance");
        run.advance(1, input, world.get());
        require(view.shards.empty(), "loot reachable at ground level");
    };
    for (const auto& m : map.getModels()) if (!m.collisionAsset.empty()) checkDrop(m.position);
    for (int i = 0; i < 32; ++i) {
        float angle = 6.2831853f * i / 32;
        checkDrop({100 * std::cos(angle), 0, 100 * std::sin(angle)});
    }
    std::cout << "Crystal accessible loot trials " << view.stats.kills << '\n';
    {
        Weapon weapon;
        Camera camera({0,.9f,60});
        camera.setDirection({0,0,-1});
        run.reset(5, Loadout::RailLance);
        AscensionInput input;
        input.primary = true;
        weapon.updateAscension(.38f, &map, nullptr, run, camera, input);
        require(weapon.getBullets().size() == 1 && weapon.getBullets().front().lifetime == 0,
                "Rail charge completes exactly at the frame boundary");
        weapon.updateAscension(.01f, &map, nullptr, run, camera, {});
        require(weapon.getBullets().size() == 1 && weapon.getBullets().front().lifetime >= .01f,
                "bolt born at the exact end of a frame travels on the next");
    }
    const auto rim = world->raycast({95,.9f,4}, {105,.9f,4});
    require(rim.hit, "rim blocks a real projectile");
    for (int fps : {30, 60, 144}) for (bool ads : {true, false}) {
        Weapon weapon;
        EnemyManager enemies;
        run.reset(5, Loadout::Needler);
        AscensionInput input;
        input.primary = true;
        input.aimed = ads;
        Camera camera(rim.position - glm::vec3(.15f,0,0));
        camera.setDirection({1,0,0});
        require(enemies.spawn(EnemyType::Chaser, camera.getPosition()+glm::vec3(.9f,-.9f,0)), "spawn behind cover");
        auto blocked = weapon.updateAscension(1.f / fps, &map, &enemies, run, camera, input);
        require(!blocked.hits && !weapon.getActiveBulletCount(), "muzzle can't cross rim");
        camera.setPosition({0, .9f, 59});
        camera.setDirection({0, 0, -1});
        require(enemies.spawn(EnemyType::Chaser, {0,0,58.1f}), "spawn close");
        run.reset(5, Loadout::Needler);
        const auto close = weapon.updateAscension(1.f / fps, &map, &enemies, run, camera, input);
        require(close.hits >= 1 && close.hits <= close.shots && view.stats.hits == close.hits,
                "first step hits before crossing target");
    }
    for (auto loadout : {Loadout::Needler, Loadout::ScatterCannon, Loadout::RailLance}) {
        Weapon weapon;
        EnemyManager enemies;
        AscensionInput input;
        input.primary = true;
        input.aimed = true;
        input.feet = {0,0,60};
        Camera camera({0, .9f, 60});
        camera.setDirection({0,0,-1});
        run.reset(300, loadout);
        for (int i = 0; i < 4; ++i)
            require(enemies.spawn(EnemyType::Chaser, {0,0,58.f-2*i}), "spawn aligned group");
        int shots = 0, hits = 0, kills = 0;
        for (int i = 0; i < 60; ++i) {
            auto result = weapon.updateAscension(1.f/60, &map, &enemies, run, camera, input);
            shots += result.shots;
            hits += result.hits;
            kills += result.kills;
            if (loadout == Loadout::RailLance && i == 29)
                require(shots == 1 && hits == 1 && kills == 4 && view.stats.damage == 24,
                        "one piercing bolt hits each target once and counts only removed HP");
            require(result.kills == int(result.killedEnemyTypes.size()), "kill type reconciliation");
        }
        require(hits <= shots && hits == view.stats.hits && shots == view.stats.shots &&
                kills == view.stats.kills && kills >= 1, "real damage and salvo credit");
        if (loadout == Loadout::RailLance)
            require(shots == 2 && hits == 1 && kills == 4 && view.stats.damage == 24,
                    "second Rail bolt in one second cannot score on defeated enemies");
        weapon.reset();
        require(!weapon.getActiveBulletCount(), "all projectiles cleared on retry");
    }
}

void checkActiveCards() {
    Ascension run;
    const auto& v = run.view();
    AscensionInput input;
    input.primary = true;
    for (int level : {1, 2}) {
        if (level == 1) build(run, Loadout::Needler, {Augment::HeavyChamber});
        else build(run, Loadout::Needler, {Augment::HeavyChamber, Augment::HeavyChamber});
        int bonus = 0;
        for (int i = 0; i < 180; ++i)
            for (const auto& shot : run.advance(1.f/60, input).shots) bonus += shot.heavyBonus[0];
        require(v.stats.shots == (level == 1 ? 80 : 64) && bonus == (level == 1 ? 44 : 89),
                "Heavy Chamber stacks rate and fractional damage multiplicatively over three seconds");
    }
    build(run, Loadout::Needler, {Augment::HeavyChamber, Augment::Eclipse});
    int shots = 0, totalHeavy = 0, totalDark = 0;
    for (int i = 0; shots < 200 && i < 1000; ++i) {
        if (shots >= 100) input.feet.x = 65;
        for (const auto& s : run.advance(1.f/60, input).shots) {
            ++shots;
            require(s.eclipse == (shots > 100), "Eclipse activates only in the outer ring");
            totalHeavy += s.heavyBonus[0];
            totalDark += s.eclipseBonus[0];
        }
    }
    require(shots == 200 && totalHeavy == 110 && totalDark == 77 && v.eclipse,
            "fractional 55 percent and 50 percent bonuses survive integer damage");
    run.advance(.2f, {});
    require(!v.eclipse && v.stats.effects[int(Augment::HeavyChamber)].triggers == 200,
            "returning to center restores radar");
    build(run, Loadout::Needler, {Augment::Redline});
    float warned = -1, burned = -1;
    int count = 0;
    input.feet.x = 0;
    for (int i = 0; i < 260; ++i) {
        auto step = run.advance(1.f/60, input);
        if (!step.shots.empty() && v.heat > .95f)
            require(step.shots.front().emission.spread > 0, "Redline trades accuracy for fire rate");
        count += int(step.shots.size());
        for (const auto& c : v.cues) if (c.kind == AscensionCueKind::Warning) warned = i / 60.f;
        if (step.selfDamage) {
            burned = i / 60.f;
            run.recordVitals(0, step.selfDamage);
            break;
        }
    }
    require(warned > 2.7f && burned - warned >= .4f && count > 135 && v.stats.selfDamage == 4,
            "sustained Redline warns before self-damage");
    require(!run.advance(.75f, {}).selfDamage && !v.overheated, "release clears warning");
    require(!run.rules().eligible(v.loadout, v.levels, Augment::ColdStart), "exclusion reverse edge");
    build(run, Loadout::Needler, {Augment::ColdStart, Augment::LastChamber});
    require(!run.rules().eligible(v.loadout, v.levels, Augment::Redline), "exclusion forward edge");
    input.hp = 35;
    run.advance(1.6f, {});
    int index = 0;
    for (int i = 0; i < 18; ++i) for (const auto& shot : run.advance(1.f/60, input).shots) {
        ++index;
        require(shot.cold == (index == 1) && (shot.emission.push > 1) == shot.cold,
                "Cold Start commits only on first shot");
        require(shot.last == (index % 6 == 0) && (shot.emission.pierce == 2) == shot.last,
                "Last Chamber fires on low-HP cycle boundaries");
    }
    input.hp = 36;
    for (int i = 0; i < 20; ++i) for (const auto& shot : run.advance(1.f/60, input).shots)
        require(!shot.last, "healing leaves Last Chamber threshold");

    build(run, Loadout::ScatterCannon, {Augment::SlideLoader, Augment::AirborneCircuit, Augment::BloodPickup});
    input = {};
    input.special = true;
    run.advance(.3f, input);
    require(v.specialCooldown > 2, "focused burst puts special on cooldown");
    input = {};
    input.hp = 90;
    run.onKill(EnemyType::Chaser, {1,1,0}, false);
    run.onKill(EnemyType::Spawner, {1,1,0}, false);
    require(!run.advance(.1f, input).heal && v.shards.size() == 2, "Blood Pickup shortens reach");
    input.sliding = true;
    auto reward = run.advance(.05f, input);
    require(reward.heal == 3 && !v.specialCooldown && v.stats.slideCollected == 5,
            "five sliding shards reset cooldown and heal three HP");
    run.recordVitals(reward.heal, 0);
    require(v.stats.healed == 3, "actual healing tallied");
    input.sliding = false; input.airborne = true;
    run.onKill(EnemyType::Chaser, {4,0,0}, true);
    require(v.airJump && run.consumeAirJump() && !run.consumeAirJump(), "jump refresh spent once");
    run.onKill(EnemyType::Chaser, {4,0,0}, true);
    require(!v.airJump, "extra airborne kill cannot chain jumps");
    run.advance(.01f, {});
    run.onKill(EnemyType::Chaser, {4,0,0}, true);
    run.advance(1.6f, input);
    require(!run.consumeAirJump(), "refresh expires");

    build(run, Loadout::ScatterCannon, {Augment::BloodPickup, Augment::BloodPickup});
    input = {};
    for (int hp : {90, 98}) {
        input.hp = float(hp);
        run.onKill(EnemyType::Spawner, {0,1,0}, false);
        require(!run.advance(.1f, input).heal && v.bloodProgress == 4, "four shards do not heal");
        run.onKill(EnemyType::Chaser, {0,1,0}, false);
        const auto step = run.advance(.1f, input);
        require(step.heal == (hp == 90 ? 6 : 2) && !v.bloodProgress,
                "level two heals six HP per five shards, capped at missing HP");
        run.recordVitals(step.heal, 0);
    }
    require(v.stats.healed == 8, "only actual stacked healing is recorded");
}

void checkStackedPierce() {
    Map map;
    require(map.loadFromFile("res/maps/starry_crystal_arena.json"), "Crystal pierce lane");
    Ascension run;
    const auto& v = run.view();
    struct Trial {
        Loadout loadout;
        int hp;
        bool special;
        int targets, damage, kills, splitDamage, lastDamage, lastKills;
    };
    // Alternate 6 HP and 1 HP targets. Only the center ray reaches the distant
    // lane. The two children pass wide of the next target four meters on.
    const Trial trials[] = {
        {Loadout::Needler,       35, false, 4,  4, 2, 1, 2, 1},
        {Loadout::ScatterCannon, 35, false, 4,  6, 2, 1, 3, 1},
        {Loadout::RailLance,     35, false, 6, 21, 6, 0, 7, 2},
        {Loadout::Needler,       36, false, 2,  2, 1, 1, 0, 0},
        {Loadout::ScatterCannon, 36, false, 2,  3, 1, 1, 0, 0},
        {Loadout::RailLance,     36, false, 4, 14, 4, 0, 0, 0},
        {Loadout::Needler,       35, true,  2,  4, 1, 1, 0, 0},
        {Loadout::ScatterCannon, 35, true,  3,  9, 1, 0, 0, 0},
    };
    for (const auto& t : trials) {
        const auto seed = build(run, t.loadout, {Augment::SplitCore, Augment::LastChamber});
        require(seed == (t.loadout == Loadout::RailLance ? 12u : 1u), "reproduce stacked draft");
        const int cycle = run.rules().emitter(t.loadout).cycle;
        AscensionInput input;
        input.hp = float(t.hp);
        input.primary = input.aimed = true;
        input.feet = {28,0,80};
        for (int i = 0; i < 120 && v.stats.shots < cycle - 1; ++i) {
            for (const auto& shot : run.advance(.01f, input).shots)
                require(!shot.last && shot.emission.pierce == (t.loadout == Loadout::RailLance ? 3 : 1),
                        "ordinary attack preserves native or Split Core penetration");
        }
        require(v.stats.shots == cycle - 1, "next primary ends the cycle");
        run.advance(.5f, {});
        Weapon weapon;
        EnemyManager enemies;
        Camera camera({28,.9f,80});
        camera.setDirection({0,0,-1});
        for (int i = 0; i <= t.targets; ++i) {
            require(enemies.spawn(EnemyType::Chaser, {28,0,-60.f - 4*i}), "aligned pierce target");
            if (i % 2) enemies.damageEnemy(enemies.getEnemies().back().getId(), 5);
        }
        for (int i = 0; i < 100; ++i) {
            input.primary = !t.special && v.stats.shots < cycle;
            input.special = t.special && i == 0;
            weapon.updateAscension(1.f/60, &map, &enemies, run, camera, input);
        }
        require(v.stats.hits == 1 && v.stats.shots == cycle && v.stats.damage == t.damage &&
                v.stats.kills == t.kills && enemies.getEnemies().back().getHp() == (t.targets % 2 ? 1 : 6),
                std::string(toString(t.loadout)) + " stacked salvo hits only the intended targets");
        const auto& split = v.stats.effects[int(Augment::SplitCore)];
        const auto& last = v.stats.effects[int(Augment::LastChamber)];
        // The second target has just one HP, so a granted first penetration
        // always removes one HP and scores exactly one kill.
        require(split.triggers == 1 && split.damage == t.splitDamage && split.kills == int(t.splitDamage > 0),
                "Split Core owns only its first extra penetration");
        require(last.triggers == int(t.lastDamage > 0) && last.damage == t.lastDamage && last.kills == t.lastKills,
                "Last Chamber owns only the final two added penetrations");
        if (t.special) {
            input.primary = true;
            const auto next = run.advance(.01f, input);
            require(next.shots.size() == 1 && next.shots.front().last && next.shots.front().emission.pierce == 3,
                    "special leaves the primary cycle's last shot available");
        }
    }

    // First hit on approach, a fragment to the side and a reflected hit behind
    // the player. Derived hits have their own source even on the boosted shot.
    build(run, Loadout::Needler, {Augment::SplitCore, Augment::LastChamber, Augment::Ricochet});
    AscensionInput input;
    input.hp = 35;
    input.aimed = input.primary = true;
    run.advance(.14f, input);
    run.advance(.1f, {});
    const auto rim = map.getSpatialWorld()->raycast({95,.9f,4}, {105,.9f,4});
    Camera eye(rim.position - glm::vec3(12,0,0));
    eye.setDirection({1,0,0});
    input.feet = eye.getPosition() - glm::vec3(0,.9f,0);
    Weapon weapon;
    EnemyManager enemies;
    for (const auto offset : {glm::vec3(3,0,0), glm::vec3(7,0,.56f), glm::vec3(-4,0,0)})
        require(enemies.spawn(EnemyType::Chaser, input.feet + offset), "mixed penetration lane");
    for (int frame = 0; frame < 24; ++frame) {
        input.primary = frame == 0;
        weapon.updateAscension(.01f, &map, &enemies, run, eye, input);
    }
    const auto& effects = v.stats.effects;
    require(v.stats.hits == 1 && v.stats.damage == 3 && effects[int(Augment::LastChamber)].triggers == 1 &&
            effects[int(Augment::LastChamber)].damage == 0 && effects[int(Augment::Ricochet)].damage == 1 &&
            effects[int(Augment::SplitCore)].damage == 1,
            "reflections and fragments retain separate credit on a boosted shot");
}

void checkDerivedHits() {
    Ascension run;
    const auto& v = run.view();
    Map map;
    require(map.loadFromFile("res/maps/starry_crystal_arena.json"), "Crystal arena combat trial");
    Camera camera({0,.9f,60});
    camera.setDirection({0,0,-1});
    AscensionInput input;
    input.feet = {0,0,60};
    input.aimed = input.primary = true;
    for (auto weaponId : {Loadout::Needler, Loadout::ScatterCannon}) {
        build(run, weaponId, {Augment::SplitCore});
        Weapon weapon;
        EnemyManager enemies;
        enemies.spawn(EnemyType::Chaser, {0,0,58});
        enemies.spawn(EnemyType::Chaser, {0,0,56});
        auto step = weapon.updateAscension(.028f, &map, &enemies, run, camera, input);
        const auto& bullets = weapon.getBullets();
        require(step.hits == 1 && v.stats.effects[int(Augment::SplitCore)].triggers == 1 &&
                std::count_if(bullets.begin(), bullets.end(), [](const auto& b){ return b.fragment; }) == 2,
                "first contact splits once, including weapons without native pierce");
        weapon.updateAscension(.05f, &map, &enemies, run, camera, {});
        require(v.stats.hits == 1 && v.stats.effects[int(Augment::SplitCore)].triggers == 1,
                "children cannot credit a second hit or split again");
    }

    {
        build(run, Loadout::Needler, {Augment::Ricochet});
        Weapon weapon;
        EnemyManager enemies;
        auto rim = map.getSpatialWorld()->raycast({95,.9f,4}, {105,.9f,4});
        Camera eye(rim.position - glm::vec3(1,0,0));
        eye.setDirection({1,0,0});
        enemies.spawn(EnemyType::Chaser, eye.getPosition() - glm::vec3(3,.9f,0));
        for (int i = 0; i < 5; ++i)
            weapon.updateAscension(.01f, &map, &enemies, run, eye, i == 0 ? input : AscensionInput{});
        const auto& bounce = v.stats.effects[int(Augment::Ricochet)];
        require(bounce.triggers == 1 && bounce.damage == 1 && v.stats.hits == 1,
                "one real reflection toward an enemy behind the player");
    }
    {
        build(run, Loadout::RailLance, {Augment::HeavyChamber, Augment::Aftershock, Augment::VoidMark});
        Weapon weapon;
        EnemyManager enemies;
        enemies.spawn(EnemyType::Chaser, {0,0,56});
        enemies.spawn(EnemyType::Chaser, {3,0,56});
        for (int i = 0; i < 48; ++i) weapon.updateAscension(1.f/60, &map, &enemies, run, camera, input);
        const auto& nearby = enemies.getEnemies().at(1);
        require(v.stats.kills == 1 && nearby.getHp() == 3 && nearby.getPosition().x < 3,
                "piercing kill pulls nearby enemy and shock deals actual splash damage");
        require(v.stats.effects[int(Augment::Aftershock)].damage == 3 &&
                v.stats.effects[int(Augment::VoidMark)].triggers == 1 && v.stats.damage == 9,
                "damage attribution conserves actual loss");
    }
}

void checkChains() {
    Map map;
    require(map.loadFromFile("res/maps/starry_crystal_arena.json"), "load Crystal for compound effects");
    const auto rim = map.getSpatialWorld()->raycast({95,.9f,4}, {105,.9f,4});
    auto trial = [&]() {
        std::vector<uint64_t> trace;
        Ascension run;
        build(run, Loadout::Needler, {Augment::Ricochet, Augment::SplitCore, Augment::Aftershock});
        Weapon weapon;
        EnemyManager enemies;
        Camera eye(rim.position - glm::vec3(5,0,0));
        eye.setDirection({1,0,0});
        enemies.spawn(EnemyType::Chaser, rim.position - glm::vec3(1,.9f,0));
        enemies.spawn(EnemyType::Chaser, rim.position - glm::vec3(9,.9f,0));
        enemies.spawn(EnemyType::Chaser, rim.position + glm::vec3(1,-.9f,0));
        const auto& v = run.view();
        uint64_t last = 0;
        for (int frame = 0; frame < 300; ++frame) {
            AscensionInput input;
            input.feet = eye.getPosition() - glm::vec3(0,.9f,0);
            input.aimed = true;
            input.primary = frame < 50;
            const int before = v.stats.derived;
            weapon.updateAscension(1.f/60, &map, &enemies, run, eye, input);
            require(v.stats.derived - before <= 48, "derived effect budget");
            for (const auto& b : weapon.getBullets()) require(b.generation <= 2, "bounded ancestry");
            for (const auto& c : v.cues) {
                require(c.id > last, "unique ordered cue ids");
                last = c.id;
                trace.push_back(c.id * 65536 + int(c.kind) * 256 + c.enemyId);
            }
        }
        for (auto id : {Augment::Ricochet, Augment::SplitCore, Augment::Aftershock})
            require(v.stats.effects[int(id)].triggers > 0, std::string("compound effect triggered ") + toString(id));
        require(enemies.getEnemies().back().getHp() == 6, "no piercing, reflection or shock through wall");
        require(weapon.getBullets().empty(), "derived attacks terminate");
        for (int i = 0; i < 50; ++i) {
            run.reset(UINT64_MAX, Loadout::RailLance);
            require(!v.stats.damage && !v.stats.derived && v.shards.empty() && v.cues.empty() &&
                    v.marks.empty() && v.levels == BuildLevels{}, "restart clears every effect");
        }
        return trace;
    };
    require(trial() == trial(), "compound cues and order repeat");
}
} // namespace

void runAscensionTests() {
    checkStackedPierce();
    checkChains();
    checkDerivedHits();
    checkActiveCards();
    checkCrystalCombat();
    checkEmitters();
    checkShards();
    checkBanking();
    checkRewards();
    checkDefinitions();
    std::cout << "Ascension CPU passed: 3 emitters, 12 augments, ordered effects, bank and restart, "
                 "shard economy, Crystal cover and loot, JSON validation, seeded drafts\n";
}
