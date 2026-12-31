// The game itself, without a window: the fire of the first Zeta Metroid of Area 4. On the floor it breathes fire close by, and lets three balls fly at Samus from farther away. On the ceiling comes the arc of
// seven balls, then the slow ones that bounce through its arena, after which it hangs there exhausted; and it can fire three balls from there as well. Which attack is next the test says,
// and where she stands as it begins; the rest is the game.
#include "zeta_in_play.h"
#include "material_colors.h"

#include <cstring>

#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/entity_lists.h"
#include "game/world/scenario.h"
#include "game/world/zeta_fire.h"

namespace {

using Surface = CZetaMovement::Surface;

const char* plays(const CEntity& one) {
    const Action* const action = animation_of(one)->action_in("FullBody");
    return action ? action->name.c_str() : "";
}
bool is_at(const Zeta& it, const char* action) { return std::strcmp(plays(*it.own), action) == 0; }

// What it did since the last part, each once.
std::vector<std::string> did;
void look(uint32_t since) {
    const Zeta it = zeta();
    if (!did.empty() && did.back() == plays(*it.own)) return;
    did.emplace_back(plays(*it.own));
    std::printf("  %u: %s at %.0f %.0f looks %.0f, she %s at %.0f, life %.0f\n", since, did.back().c_str(), double(it.at().x), double(it.at().y), double(it.moves->look.x), plays(her()), double(here().x), double(life_of(her())->life()));
}
bool did_one_of(std::initializer_list<const char*> names) {
    return std::ranges::any_of(did, [&](const std::string& one) { return std::ranges::any_of(names, [&](const char* each) { return one == each; }); });
}
// Its balls since the last part, where each was; and how many times it was thrown back.
struct Flight {
    const CEntity* ball = nullptr;                   // null when it is over: the next may be the same one again
    std::vector<Vector3> places;
    uint32_t turns = 0;
};
std::vector<Flight> flights;
void follow() {
    std::vector<const CEntity*> there;
    for (const EntityPointer& each : game_entities().m_scenario->m_inside)
        if (const CEntity* const one = each.get(); one && !one->is_going && dynamic_cast<const CZetaFireBallMovement*>(one->way(Way::kMovement))) there.push_back(one);
    for (Flight& each : flights)
        if (std::ranges::find(there, each.ball) == there.end()) each.ball = nullptr;
    for (const CEntity* const one : there) {
        auto its = std::ranges::find(flights, one, &Flight::ball);
        if (its == flights.end()) its = flights.insert(its, Flight{one, {}, 0});
        its->places.push_back(one->place.place());
        if (const size_t n = its->places.size(); n > 2) {
            const Vector3 &a = its->places[n - 3], &b = its->places[n - 2], &c = its->places[n - 1];
            if ((b.x - a.x) * (c.x - b.x) < 0 || (b.y - a.y) * (c.y - b.y) < 0) ++its->turns;
        }
    }
}
uint32_t there_now() { return uint32_t(std::ranges::count_if(flights, [](const Flight& each) { return each.ball != nullptr; })); }
uint32_t turned_back() {
    uint32_t all = 0;
    for (const Flight& each : flights) all += each.turns;
    return all;
}
// Once it has begun it makes no other after it.
void only_this(const Zeta& it, const char* begins) {
    if (did_one_of({begins})) it.ai->m_forced_attack = StringId("none");
}
bool did_in_order(std::initializer_list<const char*> names) {
    auto at = did.begin();
    for (const char* const each : names)
        if (at = std::find(at, did.end(), each); at == did.end()) return false;
    return true;
}

void next(const char* attack) {
    did.clear(), flights.clear();
    press({});
    zeta().ai->m_forced_attack = StringId(attack);
    // As if it had just come to that surface: after enough attacks there, or four seconds without one, it would leave it first.
    zeta().ai->m_attacks_here = 0, zeta().ai->m_since_attack_here = 0;
    life_of(her())->set_life(599, false);
}
void stands_before(const Zeta& it, float far) { stands_at(her(), it.at().x + it.moves->look.x * far, 3950); }
bool can_begin(const Zeta& it) { return it.moves->surface == Surface::kFloor && is_at(it, "relax"); }
// It goes to where it is to hang or stand. A wall and the ceiling it leaves only after it has attacked there, so there it may fire, unless it has come to where it `stays`.
void goes_on(const Zeta& it, Surface stays) { it.ai->m_forced_attack = StringId(it.moves->surface == Surface::kFloor || it.moves->surface == stays ? "none" : "FIREBURST"); }
bool hangs(const Zeta& it) { return it.moves->surface == Surface::kCeiling && std::strncmp(plays(*it.own), "relaxceiling", 12) == 0; }

const Part kParts[] = {
    {"in", 1500, [](uint32_t since) {
        press(since % 40 == 30 ? std::vector{kLeft, kFires} : std::vector{kLeft});
        const Zeta it = zeta();
        if (it) press({});
        if (!it || !it.ai->m_fights) return false;
        life_of(her())->set_most(599);
        return true;
    }},
    {"fire close by", 300, [](uint32_t since) {
        const Zeta it = zeta();
        static uint32_t from = 0;
        if (since == 0) next("CLOSEFIRE"), stands_before(it, 450);
        look(since);
        if (did.back() == "attackclosefire" && !from) from = since;
        if (from && (since - from) % 8 == 0) save("zeta_close_fire_" + std::to_string(since - from));
        if (!from || did.back() == "attackclosefire") return false;
        check(life_of(her())->life() < 599 && it.ai->m_attacks_here == 1, "it breathes fire at her, and that hurts");
        std::printf("  her life %.0f\n", double(life_of(her())->life()));
        it.ai->m_forced_attack = StringId("none");
        return true;
    }},
    {"it stands", 900, [](uint32_t) {
        const Zeta it = zeta();
        it.ai->mean(CZetaAIComponent::Means::kToFloor);
        it.ai->m_attacks_here = 0;
        return can_begin(it);
    }},
    {"three balls from the floor", 400, [](uint32_t since) {
        const Zeta it = zeta();
        static uint32_t came = 0;
        if (since == 0) next("GROUNDFIREBURST"), stands_before(it, 1100);
        look(since), follow(), only_this(it, "attackfireburstgroundinit");
        if (flights.size() > came) came = uint32_t(flights.size()), save("zeta_ground_burst_" + std::to_string(came));
        if (!came || did.back() != "relax" || there_now()) return false;
        check(came == 3 && did_in_order({"attackfireburstgroundinit", "attackfireburstgroundcharge", "attackfireburstground"}), "three balls, one after the other");
        check(life_of(her())->life() < 599 && it.ai->m_bursts_here == 1, "they hit her");
        std::printf("  her life %.0f\n", double(life_of(her())->life()));
        it.ai->m_forced_attack = StringId("none");
        return true;
    }},
    {"up to the ceiling", 900, [](uint32_t since) {
        const Zeta it = zeta();
        if (since == 0) did.clear();
        it.ai->mean(CZetaAIComponent::Means::kToCeiling);
        life_of(her())->set_life(599, false);
        look(since);
        if (!hangs(it)) return false;
        check(it.ai->m_fired == 0 && it.ai->m_fires_here == 0, "up there it has fired nothing yet");
        return true;
    }},
    {"the arc", 600, [](uint32_t since) {
        const Zeta it = zeta();
        static uint32_t came = 0;
        static float red = 0, before = 0;
        const float now = color_of(*it.own, "MP_OmegaMtl00_00").value_or(std::array<float, 4>{})[0];
        if (since == 0) next("BOUNCINGFIRE"), before = now;
        if (flights.empty()) red = std::max(red, now);
        if (since == 90) check(hangs(it) && did.size() == 1, "the balls that bounce don't come first"), it.ai->m_forced_attack = StringId("FIREARC");
        life_of(her())->set_life(599, false);
        look(since), follow(), only_this(it, "attackfirearcleftrightinit"), only_this(it, "attackfirearcrightleftinit");
        if (flights.size() > came) came = uint32_t(flights.size()), save("zeta_arc_" + std::to_string(came));
        if (!did_one_of({"attackfirearcleftright", "attackfirearcrightleft"}) || there_now() || did.back().starts_with("attack")) return false;
        check(came == 7 && did_one_of({"attackfirearcleftrightinit", "attackfirearcrightleftinit"}), "first comes the arc, of seven balls");
        check(it.ai->m_fired == 1, "which counts");
        std::printf("  its red was %.2f, %.2f before the first ball, and is %.2f\n", double(before), double(red), double(now));
        check(before < 0.7f && red == 1 && now < 0.7f, "it glowed red before it, and no longer does");
        return true;
    }},
    {"it goes and comes again", 1800, [](uint32_t since) {
        const Zeta it = zeta();
        static bool left = false;
        if (since == 0) did.clear();
        goes_on(it, left ? Surface::kCeiling : Surface::kFloor);
        it.ai->mean(left ? CZetaAIComponent::Means::kToCeiling : CZetaAIComponent::Means::kToFloor);
        life_of(her())->set_life(599, false);
        look(since), follow();
        if (it.moves->surface == Surface::kFloor) left = true;
        if (!left || !hangs(it) || there_now()) return false;
        check(it.ai->m_fires_here == 0 && it.ai->m_fired == 1, "on the ceiling once more it may fire again, and knows that the arc was there");
        return true;
    }},
    {"balls that bounce", 900, [](uint32_t since) {
        const Zeta it = zeta();
        static uint32_t came = 0, tired = 0, rested = 0;
        if (since == 0) next("BOUNCINGFIRE");
        life_of(her())->set_life(599, false);
        look(since), follow();
        if (flights.size() > came) came = uint32_t(flights.size()), save("zeta_bouncing_" + std::to_string(came));
        if (tired && !rested && since % 60 == 0) save("zeta_tired_" + std::to_string(since));
        if (!tired && it.ai->m_exhausted) {
            tired = since;
            check(did.back() == "exhausted" && came >= 5 && there_now() == came && it.ai->m_balls.size() == came, "slow balls, and then it hangs there exhausted while they fly");
        }
        if (tired && !rested && !it.ai->m_exhausted) {
            rested = since;
            std::printf("  %u balls, thrown back %u times, exhausted for %u steps\n", came, turned_back(), since - tired);
            check(since - tired >= 299 && since - tired <= 302 && turned_back() > came && did_in_order({"attackbouncingfire", "exhausted", "attackbouncingfireend"}), "for ten seconds; they are thrown back from the walls all that time");
        }
        if (!rested || there_now()) return false;
        check(since - rested <= 20, "then they are over as well");
        return true;
    }},
    {"it hangs again", 1800, [](uint32_t since) {
        const Zeta it = zeta();
        goes_on(it, Surface::kCeiling);
        it.ai->mean(CZetaAIComponent::Means::kToCeiling);
        life_of(her())->set_life(599, false);
        look(since), follow();
        return hangs(it) && !there_now();
    }},
    {"three balls from the ceiling", 500, [](uint32_t since) {
        const Zeta it = zeta();
        static uint32_t came = 0;
        if (since == 0) next("FIREBURST");
        look(since), follow(), only_this(it, "attackfireburstceilinginit");
        if (flights.size() > came) came = uint32_t(flights.size()), save("zeta_ceiling_burst_" + std::to_string(came));
        if (!came || there_now() || it.ai->m_forced_attack != StringId("none") || std::strncmp(plays(*it.own), "attack", 6) == 0) return false;
        check(came == 3 && did_in_order({"attackfireburstceilinginit", "attackfireburstceilingcharge"}), "three balls from up there");
        check(it.ai->m_attacks_here > 0, "which count as well");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main() {
    void(&alpha), void(&fight_is_on), void(&its_door_is);   // of the other tests
    return play(9000, 15);
}
