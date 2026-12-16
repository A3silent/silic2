#include "game/augment.h"
#include "engine/simple_json.h"
#include "game/seed_service.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace silic2 {
namespace {

constexpr const char* weapons[] = {"needler", "scatter_cannon", "rail_lance"};
constexpr const char* ids[] = {
    "ricochet", "split_core", "heavy_chamber", "aftershock", "slide_loader", "airborne_circuit",
    "redline", "cold_start", "blood_pickup", "last_chamber", "void_mark", "eclipse"
};
constexpr const char* tags[] = {"Projectile", "Impact", "Movement", "Heat", "Risk", "Void"};
constexpr const char* rarities[] = {"common", "rare", "epic"};
static_assert(std::size(weapons) == int(Loadout::Count) && std::size(ids) == AugmentCount &&
              std::size(tags) == int(Tag::Count));

[[noreturn]] void invalid(const std::string& path, const std::string& why) {
    throw std::runtime_error(path + ": " + why);
}
template<size_t N>
int indexOf(const SimpleJson& value, const char* const (&names)[N], const std::string& path) {
    for (size_t i = 0; i < N; ++i) if (value.getString() == names[i]) return int(i);
    invalid(path, "unknown value " + value.toString());
}
std::string label(const SimpleJson& value, size_t length, const std::string& path) {
    const auto& text = value.getString();
    if (text.empty() || text.size() > length ||
        text.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .,!+/-_%") != std::string::npos)
        invalid(path, "expected 1.." + std::to_string(length) + " HUD characters");
    return text;
}

// Remember fields explicitly consumed by this schema, so typos cannot silently
// change the intended tuning or disable a condition.
struct Fields {
    const SimpleJson& data;
    std::string path;
    std::vector<std::string> unused;

    Fields(const SimpleJson& data, std::string path)
        : data(data), path(std::move(path)), unused(data.getKeys()) {
        if (!data.isObject()) invalid(this->path, "expected object");
    }
    const SimpleJson& read(const std::string& key) {
        auto it = std::find(unused.begin(), unused.end(), key);
        if (it == unused.end()) invalid(path + "." + key, "required field");
        unused.erase(it);
        return data[key];
    }
    std::string text(const std::string& key, size_t length = 20) {
        return label(read(key), length, path + "." + key);
    }
    double number(const std::string& key, double lo, double hi) {
        const auto& field = read(key);
        if (!field.isNumber() || field.getNumber() < lo || field.getNumber() > hi)
            invalid(path + "." + key, "expected number in " + std::to_string(lo) + ".." + std::to_string(hi));
        return field.getNumber();
    }
    int integer(const std::string& key, int lo, int hi) {
        const double value = number(key, lo, hi);
        if (std::floor(value) != value) invalid(path + "." + key, "expected integer");
        return int(value);
    }
    const SimpleJson& array(const std::string& key, size_t size) {
        const auto& field = read(key);
        if (!field.isArray() || field.size() != size)
            invalid(path + "." + key, "expected " + std::to_string(size) + " entries");
        return field;
    }
    template<size_t N>
    int mask(const std::string& key, const char* const (&names)[N], bool optional = false) {
        const auto& values = read(key);
        if (!values.isArray() || (!optional && !values.size())) invalid(path + "." + key, "missing entries");
        int result = 0;
        for (size_t i = 0; i < values.size(); ++i) {
            int bit = 1 << indexOf(values[i], names, path + "." + key);
            if (result & bit) invalid(path + "." + key, "duplicate value");
            result |= bit;
        }
        return result;
    }
    void finish() const {
        if (!unused.empty()) invalid(path + "." + unused.front(), "unknown field");
    }
};

void thresholds(Fields& root, const std::string& key, std::array<int, MaxPicks>& values) {
    const auto& array = root.array(key, MaxPicks);
    for (int i = 0; i < MaxPicks; ++i) {
        double n = array[i].getNumber();
        if (n <= (i ? values[i-1] : 0) || n > 1000000 || n != std::floor(n))
            invalid(root.path + "." + key + "[" + std::to_string(i) + "]", "expected increasing positive integers");
        values[i] = int(n);
    }
}

Emission emission(Fields& parent, const std::string& key, bool pulse) {
    Fields f(parent.read(key), parent.path + "." + key);
    Emission e;
    e.damage = f.integer("damage", pulse ? 0 : 1, pulse ? 0 : 100);
    e.count = f.integer("count", pulse ? 0 : 1, pulse ? 0 : 15);
    e.pierce = f.integer("pierce", 0, 4);
    e.speed = f.number("speed", pulse ? 0 : 20, pulse ? 0 : 1200);
    e.spread = f.number("spread", 0, .5);
    e.push = f.number("push", 0, 3);
    e.windup = f.number("windup", 0, 2);
    e.cooldown = f.number("cooldown", key == "primary" ? .02 : .4, 20);
    f.finish();
    return e;
}

void readEmitters(Fields& root, AscensionRules& r) {
    const auto& array = root.array("emitters", std::size(weapons));
    for (size_t i = 0; i < array.size(); ++i) {
        Fields f(array[i], root.path + ".emitters[" + std::to_string(i) + "]");
        int index = indexOf(f.read("id"), weapons, f.path + ".id");
        auto& w = r.emitters[index];
        if (!w.name.empty()) invalid(f.path + ".id", "duplicate emitter");
        w.name = f.text("name");
        w.primaryText = f.text("primaryText", 24);
        w.specialText = f.text("specialText", 24);
        w.tags = f.mask("tags", tags);
        w.cost = f.integer("cost", 1, r.maxCharge);
        w.cycle = f.integer("cycle", 1, 30);
        w.impulse = f.number("impulse", 0, 8);
        w.primary = emission(f, "primary", false);
        w.special = emission(f, "special", index == int(Loadout::RailLance));
        if ((index == int(Loadout::RailLance)) != (w.primary.windup > 0))
            invalid(f.path + ".primary.windup", "only Rail Lance charges its primary");
        if ((index == int(Loadout::ScatterCannon)) != (w.special.windup > 0))
            invalid(f.path + ".special.windup", "only Scatter Cannon charges its special");
        if ((index == int(Loadout::ScatterCannon)) == (w.impulse > 0))
            invalid(f.path + ".impulse", "Needler and Rail Lance must move the player");
        f.finish();
    }
}

void readCards(Fields& root, AscensionRules& r) {
    const auto& array = root.array("cards", AugmentCount);
    for (size_t i = 0; i < array.size(); ++i) {
        Fields f(array[i], root.path + ".cards[" + std::to_string(i) + "]");
        int index = indexOf(f.read("id"), ids, f.path + ".id");
        auto& a = r.cards[index];
        if (!a.name.empty()) invalid(f.path + ".id", "duplicate card");
        a.name = f.text("name");
        a.rarity = Rarity(indexOf(f.read("rarity"), rarities, f.path + ".rarity"));
        a.weight = f.integer("weight", 1, 1000);
        a.tags = f.mask("tags", tags);
        a.requiresAny = f.mask("requiresAny", tags, true);
        a.conflicts = f.mask("conflicts", ids, true);
        if (a.conflicts & (1 << index)) invalid(f.path + ".conflicts", "self conflict");
        const bool stack = Augment(index) == Augment::HeavyChamber || Augment(index) == Augment::BloodPickup ||
                           Augment(index) == Augment::Aftershock;
        a.maxLevel = f.integer("maxLevel", 1, stack ? 2 : 1);
        const auto& core = f.read("core");
        if (!core.isBool()) invalid(f.path + ".core", "expected boolean");
        a.core = core.getBool();
        const auto& description = f.array("description", a.description.size());
        for (size_t line = 0; line < description.size(); ++line)
            a.description[line] = label(description[line], 20, f.path + ".description");
        f.finish();
    }
    for (int i = 0; i < AugmentCount; ++i) {
        for (int j = 0; j < AugmentCount; ++j)
            if (r.cards[i].conflicts & (1 << j)) r.cards[j].conflicts |= 1 << i;
        const int need = r.cards[i].requiresAny;
        if (need && std::none_of(r.emitters.begin(), r.emitters.end(), [need](const auto& w) {
                return w.tags & need;
            })) invalid(root.path + ".cards." + ids[i] + ".requiresAny", "no eligible loadout");
    }
}

int bitCount(int mask) {
    int count = 0;
    for (; mask; mask &= mask - 1) ++count;
    return count;
}

// Prove the pool covers all reachable builds, including banking until the last
// pick. Treat any owned card as maxed, and reserve a slot per conflict pair.
// Then even removing any three previous offers leaves three legal choices.
void validatePools(const AscensionRules& r, const std::string& path) {
    for (int i = 0; i < int(Loadout::Count); ++i) {
        int eligible = 0, matched = 0, core = 0;
        for (int j = 0; j < AugmentCount; ++j) {
            if (!r.eligible(Loadout(i), {}, Augment(j))) continue;
            eligible |= 1 << j;
            if (r.cards[j].tags & r.emitters[i].tags) matched |= 1 << j;
            if (r.cards[j].core) core |= 1 << j;
        }
        for (int owned = 0; owned <= eligible; ++owned) {
            if ((owned & ~eligible) || bitCount(owned) >= MaxPicks) continue;
            int conflicts = 0;
            for (int card = 0; card < AugmentCount; ++card)
                if (owned & (1 << card)) conflicts |= r.cards[card].conflicts;
            if (owned & conflicts) continue;
            int pool = eligible & ~(owned | conflicts);
            int pairs = 0;
            for (int card = 0; card < AugmentCount; ++card)
                if (pool & (1 << card)) pairs += bitCount(pool & r.cards[card].conflicts);
            int preferred = pool & matched;
            if (bitCount(owned) < 2) preferred &= core;
            if (bitCount(pool) - pairs / 2 < 6 || bitCount(preferred) < 4)
                invalid(path + ".cards", std::string(weapons[i]) +
                        " cannot guarantee three choices after reroll; check tags, core, requiresAny and conflicts");
        }
    }
}

void readEffects(Fields& root, AscensionRules& r) {
    Fields f(root.read("effects"), root.path + ".effects");
    r.heavyDamage = f.number("heavyDamage", 1.01, 3);
    r.heavyPush = f.number("heavyPush", 1.01, 3);
    r.heavyRate = f.number("heavyRate", .25, .99);
    r.splitDamage = f.number("splitDamage", .05, 1);
    r.shockRadius = f.number("shockRadius", 1, 12);
    r.shockWindow = f.number("shockWindow", .05, 2);
    r.shockThreshold = f.integer("shockThreshold", 1, 50);
    r.shockDamage = f.integer("shockDamage", 1, 30);
    r.loaderCount = f.integer("loaderCount", 1, 20);
    r.jumpWindow = f.number("jumpWindow", .2, 3);
    r.heatTime = f.number("heatTime", 1, 12);
    r.warningTime = f.number("warningTime", .4, 5);
    r.redlineRate = f.number("redlineRate", 1.01, 2);
    r.redlineSpread = f.number("redlineSpread", .001, .25);
    r.burnDamage = f.number("burnDamage", 1, 20);
    r.coldTime = f.number("coldTime", .5, 10);
    r.coldPush = f.number("coldPush", .1, 3);
    r.bloodRadius = f.number("bloodRadius", .2, .95);
    r.bloodCount = f.integer("bloodCount", 1, 20);
    r.heal = f.number("heal", 1, 20);
    r.lastHp = f.number("lastHp", .1, .7);
    r.markTime = f.number("markTime", .5, 20);
    r.pullRadius = f.number("pullRadius", 1, 12);
    r.pullDistance = f.number("pullDistance", .1, 3);
    r.eclipseRadius = f.number("eclipseRadius", 10, 90);
    r.eclipseDamage = f.number("eclipseDamage", 1.01, 3);
    f.finish();
}

} // namespace

const char* toString(Loadout value) { return value < Loadout::Count ? weapons[int(value)] : "none"; }
const char* toString(Augment value) { return value < Augment::Count ? ids[int(value)] : "none"; }
const char* toString(Tag value) { return value < Tag::Count ? tags[int(value)] : "none"; }
const char* toString(Rarity value) { return value <= Rarity::Epic ? rarities[int(value)] : "none"; }

AscensionRules parseAscensionRules(const std::string& json, const std::string& path) {
    SimpleJson doc;
    try { doc = SimpleJson::parse(json); }
    catch (const std::runtime_error& e) { invalid(path, e.what()); }
    Fields f(doc, path);
    AscensionRules r{};
    f.integer("version", 1, 1);
    thresholds(f, "xp", r.xp);
    thresholds(f, "seconds", r.seconds);
    r.killXp = f.integer("killXp", 1, 1000);
    r.shardXp = f.integer("shardXp", 1, 1000);
    r.maxCharge = f.integer("maxCharge", 1, 100);
    r.startCharge = f.integer("startCharge", 0, r.maxCharge);
    r.shardLife = f.number("shardLife", 3, 30);
    // Compare both authored values at JSON precision before storing floats.
    const double pickupRadius = f.number("pickupRadius", .25, 4);
    r.slideRadius = f.number("slideRadius", pickupRadius, 8);
    r.pickupRadius = pickupRadius;
    r.flowPerShard = f.number("flowPerShard", 1, 100);
    r.flowGrace = f.number("flowGrace", 0, 20);
    r.flowDecay = f.number("flowDecay", 1, 100);
    r.flowHaste = f.number("flowHaste", 0, 3);
    readEffects(f, r);
    readEmitters(f, r);
    readCards(f, r);
    f.finish();
    validatePools(r, path);
    return r;
}

AscensionRules loadAscensionRules(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) invalid(path, "cannot open Crystal Ascension data");
    return parseAscensionRules({std::istreambuf_iterator<char>(file), {}}, path);
}

bool AscensionRules::eligible(Loadout weapon, const BuildLevels& levels, Augment id) const {
    if (weapon >= Loadout::Count || id >= Augment::Count) return false;
    const auto& a = card(id);
    if (levels[int(id)] >= a.maxLevel || (a.requiresAny && !(a.requiresAny & emitter(weapon).tags))) return false;
    for (int j = 0; j < AugmentCount; ++j)
        if (levels[j] && (a.conflicts & (1 << j))) return false;
    return true;
}

Offers draftOffers(const AscensionRules& r, Loadout weapon, const BuildLevels& levels,
                   uint64_t seed, int pick, const Offers* exclude) {
    if (weapon >= Loadout::Count || pick < 0 || pick >= MaxPicks)
        throw std::invalid_argument("Invalid Ascension draft");
    SeedService rng(SeedService::deriveSeed(seed, std::string("ascension.") + toString(weapon) +
                                            "." + std::to_string(pick) + (exclude ? ".redraw" : ".offer")));
    int blocked = 0;
    if (exclude) for (auto id : *exclude) blocked |= 1 << int(id);
    Offers result{};
    for (int slot = 0; slot < 3; ++slot) {
        int cumulative[AugmentCount], total = 0;
        for (int id = 0; id < AugmentCount; ++id) {
            const auto& card = r.cards[id];
            bool matched = card.tags & r.emitter(weapon).tags;
            if (!(blocked & (1 << id)) && r.eligible(weapon, levels, Augment(id)) &&
                (slot || (matched && (pick >= 2 || card.core))))
                total += card.weight * (matched ? 3 : 2);
            cumulative[id] = total;
        }
        if (!total) throw std::logic_error("Exhausted Ascension pool");
        const int draw = rng.nextInt("rewards", 1, total);
        int id = int(std::lower_bound(std::begin(cumulative), std::end(cumulative), draw) - cumulative);
        blocked |= (1 << id) | r.cards[id].conflicts;
        result[slot] = Augment(id);
    }
    // Avoid teaching a fixed position for the guaranteed matching card.
    for (int i = 2; i > 0; --i) std::swap(result[i], result[rng.nextInt("rewards", 0, i)]);
    return result;
}

} // namespace silic2
