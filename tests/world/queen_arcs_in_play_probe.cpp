// The game itself, without a window, with the Queen of Area 10 and her arcs of plasma: all fourteen, one after the other, as the test asks. Each is tried on Samus standing where it hits and on one who is out of its way: near the Queen
// for those of a ceiling or a wall, under the ceiling as the Spider Ball for those of the floor. The arc must lie where the original's settings say, stay as long as the combo, and be gone soon after Samus was hit.
// Then her giant bite. The argument is what the random numbers begin with, and moves where Samus stands.
#include "queen_in_play.h"

#include "game/world/attack_component.h"
#include "game/world/queen_plasma_arc.h"

namespace {

constexpr float kShort = 4, kLong = 20;               // seconds that an arc has
constexpr float kFloor = 11201, kCeiling = 12099, kFarWall = 1499;   // where the arcs lie

struct Lies {
    const CTypedObject* which = nullptr;
    Vector2 from;
    Vector3 to;                                      // its last flame
    int32_t flames = 0;
    uint32_t came = 0, gone = 0;                     // steps
};

// A combo of one arc, after which she stands for a while.
struct Pour {
    bool began = false, is_over = false;
    uint32_t at = 0, hit_at = 0;                     // steps
    int32_t number = 0;
    float harm = 0, before = 0, camera = 0, farthest = 0;
    std::vector<Lies> arcs;

    void asks(CAttack& attack, float lasts, float stands_for, bool ends_when_hit = false) {
        const Queen it = queen();
        QueenCombos& all = it.ai->m_combos;
        *this = {}, no_attacks(it), keeps_her_well();
        all.create(0, "test")->m_can_repeat = true;
        CQueenComboAttack* const first = all.add(0, "test", &attack, nullptr);
        first->m_seconds = lasts, first->m_abort_when_hit = ends_when_hit;
        all.add(0, "test", &it.ai->m_nothing, first)->m_seconds = stands_for;
        before = energy(), camera = it.ai->m_camera_ahead;
    }
    // Whether it is over, and the last arc gone.
    bool goes_on(const char* picture) {
        const Queen it = queen();
        if (!began) {
            if (!plays(it, "attackplasmaarc")) return keeps_her_well(), before = energy(), false;
            began = true, number = it.ai->m_combos.m_count;
        }
        if (energy() < before && !hit_at) hit_at = at, harm = before - energy();
        if (hit_at) keeps_her_well();                // for the next hits
        before = energy();
        farthest = std::max(farthest, it.ai->m_camera_ahead);
        for (const ObjectRef& each : it.ai->m_arcs) {
            const auto* const its = dynamic_cast<const CQueenPlasmaArcCollision*>(each.get());
            const auto* const seen = its ? dynamic_cast<const CQueenPlasmaArcComponent*>(its->m_seen.get()) : nullptr;
            if (!seen) continue;
            auto known = std::ranges::find_if(arcs, [&](const Lies& one) { return one.which == its && !one.gone; });
            if (known == arcs.end()) known = arcs.insert(arcs.end(), {its, seen->m_began, {}, 0, at, 0});
            if (seen->m_last + 1 > known->flames) known->flames = seen->m_last + 1, known->to = seen->m_all[seen->m_last].m_at;
        }
        for (Lies& one : arcs)
            if (!one.gone && std::ranges::none_of(it.ai->m_arcs, [&](const ObjectRef& each) { return each.get() == one.which; })) one.gone = at;
        if (at % 5 == 0) save(std::string(picture) + "_" + std::to_string(1000 + at));
        ++at;
        if (!is_over && (it.ai->m_combos.m_count != number || !it.ai->m_combos.m_combo)) is_over = true, no_attacks(it);
        return is_over && it.ai->m_arcs.empty();
    }
    void tell() const {
        std::printf("  %u steps, %.0f harm at %u\n", at, double(harm), hit_at);
        for (const Lies& one : arcs) std::printf("  %d flames from %.0f %.0f to %.0f %.0f, there from %u to %u\n", one.flames, double(one.from.x), double(one.from.y), double(one.to.x), double(one.to.y), one.came, one.gone);
    }
};
Pour pour;
bool near(float a, float b, float by = 60) { return std::fabs(a - b) < by; }

float arc_harm() { return attack_damage("fDamageQueenPlasmaArc") / 2; }   // for her suit

// She stands there, and is hit.
bool hits_her(uint32_t since, CAttack& attack, const char* picture) {
    if (since == 0) pour.asks(attack, kLong, 3, true), stands_at(her(), 1000 + shifted(), 11330);
    press(kNone);
    static bool thrown = false;
    thrown = since > 0 && (thrown || is_thrown());
    if (!pour.goes_on(picture)) return false;
    pour.tell();
    check(pour.harm == arc_harm() && thrown, "it hurts who stands far from her, and throws");
    check(std::ranges::all_of(pour.arcs, [](const Lies& one) { return one.gone < pour.hit_at + 50; }), "and soon after she stops and her arcs are gone");
    return true;
}

// Where an arc must have begun, and where its last flame.
struct Way { Vector2 from, to; };
bool lie(std::initializer_list<Way> ways) {
    if (pour.arcs.size() != ways.size()) return false;
    size_t i = 0;
    for (const Way& each : ways) {
        const Lies& one = pour.arcs[i++];
        // One on a level begins somewhere before her.
        const bool begins = one.from.y == each.from.y || near(one.from.y, each.from.y);
        if (!begins || !near(one.from.x, each.from.x, 120) || !near(one.to.x, each.to.x) || !near(one.to.y, each.to.y)) return false;
    }
    return true;
}
constexpr float kBefore = -190;
constexpr Way kOnFloor{{kBefore, kFloor}, {1456, kFloor}}, kUnderCeiling{{kBefore, kCeiling}, {kFarWall, kCeiling}}, kUpWall{{kFarWall, kFloor}, {kFarWall, 12063}}, kDownWall{{kFarWall, kCeiling}, {kFarWall, 11230}};
constexpr Way kFloorAndUp{kOnFloor.from, kUpWall.to}, kCeilingAndDown{kUnderCeiling.from, kDownWall.to};

void check_way(std::initializer_list<Way> ways) {
    pour.tell();
    check(pour.harm == 0, "who is out of its way isn't hurt");
    check(lie(ways), "its arcs lie where they should");
    if (ways.size() == 2 && pour.arcs.size() == 2) check(near(float(pour.arcs[0].gone - pour.arcs[0].came), 30 * (kShort + 1), 5) && pour.arcs[0].gone + 60 < pour.arcs[1].gone, "the first goes out after its seconds, and the wall's stays");
    check(pour.farthest > pour.camera, "the camera goes further ahead while one is there");
}
// She stands near the Queen, under the plasma.
bool misses_her(uint32_t since, CAttack& attack, const char* picture, std::initializer_list<Way> ways) {
    if (since == 0) pour.asks(attack, ways.size() == 2 ? kShort : kLong, 3), stands_at(her(), 500 + shifted(), 11330);
    press(kNone);
    if (!pour.goes_on(picture)) return false;
    check_way(ways);
    return true;
}
// As the Spider Ball she goes up the far wall and under the ceiling, and holds on there.
bool holds_on(uint32_t since, bool ceiling, float over) {
    keeps_her_well();
    if (since == 0) script::call("Game.SetItemAmount", {"Samus", "ITEM_SPIDER_BALL", 1.0f}), no_attacks(queen()), stands_at(her(), 1300, 11330);
    press(since < 5 && !is_ball() ? std::vector{kBall} : since < 30 ? kNone : std::vector{kFreely, kRight});
    const bool there = ball() && ball()->moves_as == BallWay::kHolds && (ceiling ? here().y > 12050 && here().x < 1000 - 2 * shifted() : here().y > over);
    if (there) press({kFreely});
    return there;
}
bool under_ceiling(uint32_t since) { return holds_on(since, true, 0); }
bool under_it(uint32_t since, CAttack& attack, const char* picture, std::initializer_list<Way> ways) {
    if (since == 0) pour.asks(attack, ways.size() == 2 ? kShort : kLong, 3);
    press({kFreely});
    if (!pour.goes_on(picture)) return false;
    check_way(ways);
    return true;
}
bool stands_up(uint32_t since) { return press(since % 20 < 5 ? std::vector{kUp} : kNone), !is_ball() && plays(her()) == "relax"; }

// The one that comes only when she is where it goes.
bool hits_ball(uint32_t since, CAttack& attack, const char* picture) {
    if (since == 0) pour.asks(attack, kLong, 3, true);
    press(pour.hit_at ? kNone : std::vector{kFreely});
    if (!pour.goes_on(picture)) return false;
    pour.tell();
    check(pour.harm == arc_harm(), "it hurts who holds on there");
    return true;
}
bool bites(uint32_t since, float stands, float harm) {
    const Queen it = queen();
    if (since == 0) strike = {}, no_attacks(it), keeps_her_well(), stands_at(her(), stands, 11330), start_action(*it.own, "staggergiantbite");
    if (!strike.goes_on("staggergiantbite", kNone, harm > 0 ? "bite" : "bite_miss")) return false;
    strike.tell();
    check(strike.harm() == harm && strike.thrown == (harm > 0), harm > 0 ? "her giant bite hits who stands before her" : "who stands further off isn't hit");
    return true;
}

#define RESTS {"she rests", 900, goes_back}
#define HITS(which) RESTS, {"hit by " #which, 1500, [](uint32_t since) { return hits_her(since, queen().ai->which, "hit_" #which); }}
#define MISSES(which, ...) RESTS, {"near her at " #which, 1500, [](uint32_t since) { return misses_her(since, queen().ai->which, #which, {__VA_ARGS__}); }}

const Part kParts[] = {
    {"falls in", 400, [](uint32_t) { return press(here().x < 852 && here().y > 12000 ? std::vector{kRight} : kNone), g_cutscenes.plays(); }},
    {"the scene", 1200, [](uint32_t) { return press(kNone), !g_cutscenes.plays(); }},
    HITS(m_floor), HITS(m_floor_single), HITS(m_floor_slow), HITS(m_floor_to_wall), HITS(m_floor_to_wall_floor_goes), HITS(m_wall_up), HITS(m_wall_down), HITS(m_ceiling_to_wall), HITS(m_ceiling_to_wall_ceiling_goes),
    MISSES(m_ceiling, kUnderCeiling), MISSES(m_wall_up, kUpWall), MISSES(m_wall_down, kDownWall),
    MISSES(m_ceiling_to_wall, kCeilingAndDown), MISSES(m_ceiling_to_wall_ceiling_goes, kUnderCeiling, kDownWall),
    RESTS, {"goes under the ceiling", 900, under_ceiling},
    {"under the ceiling at m_floor", 1500, [](uint32_t since) { return under_it(since, queen().ai->m_floor, "m_floor", {kOnFloor}); }},
    {"at m_floor_slow", 1500, [](uint32_t since) { return under_it(since, queen().ai->m_floor_slow, "m_floor_slow", {kOnFloor}); }},
    {"at m_floor_to_wall", 1500, [](uint32_t since) { return under_it(since, queen().ai->m_floor_to_wall, "m_floor_to_wall", {kFloorAndUp}); }},
    {"at m_floor_to_wall_floor_goes", 1500, [](uint32_t since) { return under_it(since, queen().ai->m_floor_to_wall_floor_goes, "m_floor_to_wall_floor_goes", {kOnFloor, kUpWall}); }},
    {"lets go over an arc", 1500, [](uint32_t since) {
        if (since == 0) pour.asks(queen().ai->m_floor, kLong, 4);
        const bool pours = !pour.began || plays(queen(), "attack");
        press(pours ? std::vector{kFreely} : kNone);
        if (!pour.goes_on("falls")) return false;
        pour.tell();
        check(pour.harm == arc_harm() && here().y < 11500, "who falls on the arc that lies there is hurt by it");
        return true;
    }},
    {"stands up", 300, stands_up},
    RESTS, {"goes under the ceiling", 900, under_ceiling},
    {"goes to the wall when the floor is free", 1500, [](uint32_t since) {
        static bool stood = false;
        if (since == 0) stood = false, pour.asks(queen().ai->m_floor_to_wall_floor_goes, kShort, 10);
        const bool free = pour.arcs.size() == 2 && pour.arcs[0].gone && pour.at > pour.arcs[0].gone + 60;
        press(!free ? std::vector{kFreely} : here().y > 11300 && is_ball() ? kNone : std::vector{kRight});
        stood |= free && here().y < 11300 && !pour.hit_at;
        if (!pour.goes_on("wall_stays")) return false;
        pour.tell();
        check(stood && pour.harm == arc_harm(), "the floor is free again, and the arc on the wall still hurts");
        return true;
    }},
    {"stands up", 300, stands_up},
    RESTS, {"goes under the ceiling", 900, under_ceiling},
    {"hit there by m_ceiling_single", 1500, [](uint32_t since) { return hits_ball(since, queen().ai->m_ceiling_single, "m_ceiling_single"); }},
    {"stands up", 300, stands_up},
    RESTS, {"goes up the wall", 900, [](uint32_t since) { return holds_on(since, false, 11600 + 5 * shifted()); }},
    {"hit there by m_wall_up_single", 1500, [](uint32_t since) { return hits_ball(since, queen().ai->m_wall_up_single, "m_wall_up_single"); }},
    {"stands up", 300, stands_up},
    RESTS, {"goes up the wall a bit", 900, [](uint32_t since) { return holds_on(since, false, 11350 + 2 * shifted()); }},
    {"hit there by m_wall_down_single", 1500, [](uint32_t since) { return hits_ball(since, queen().ai->m_wall_down_single, "m_wall_down_single"); }},
    {"stands up", 300, stands_up},
    RESTS, {"spins in the air at m_ceiling_to_wall_single", 1500, [](uint32_t since) {
        if (since == 0) script::call("Game.SetItemAmount", {"Samus", "ITEM_SPACE_JUMP", 1.0f}), pour.asks(queen().ai->m_ceiling_to_wall_single, kLong, 3, true), stands_at(her(), 900 + shifted(), 11330);
        std::vector<SDL_Scancode> keys{since / 40 % 2 ? kLeft : kRight};
        if (!pour.began && (here().y < 11500 || since % 24 < 6)) keys.push_back(kJumps);
        press(pour.began ? kNone : keys);
        if (!pour.goes_on("m_ceiling_to_wall_single")) return false;
        pour.tell();
        check(!pour.arcs.empty() && pour.arcs[0].from.y == kCeiling, "it comes at her Space Jump");
        return true;
    }},
    RESTS, {"her giant bite", 400, [](uint32_t since) { return bites(since, 250 + shifted(), attack_damage("fDamageQueenGiantBite") / 2); }},
    RESTS, {"and misses", 400, [](uint32_t since) { return bites(since, 560 + shifted(), 0); }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    void(&alpha), void(&fight_is_on);                // of the first Metroid's
    return play(30000, 56);
}
