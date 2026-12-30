// The game itself, without a window: how the Omega Metroid of Area 7 beats the floor, so that stalactites come out of the ceiling, stop and fall on Samus, while the camera shows them; and how in its second way
// to fight it lets a pool of plasma spread over the whole floor, which burns along it and hurts her until it dries up, but not while she is in the air. The argument is what the random numbers begin with, and
// moves when she comes and where she stands.
#include "omega_attacks_in_play.h"

#include "game/camera/boss_camera.h"
#include "game/combat/damage_source.h"
#include "game/world/omega_stalactites.h"

namespace {

// Of all its attacks only that one, in both ways to fight.
void only(const Omega& it, const CAttack& attack) {
    for (const CAttack* const each : it.ai->m_attacks)
        if (each != &attack) without(it, {each});
    for (CAttackPreset* const preset : attack.m_its->m_presets) preset->m_enabled = true;
}

struct Fell {
    float x = 0, from = 0, most = 0, least = 1e9f;   // where it came out, how high it was, how high and how low
    bool stopped = false, fell = false, gone = false;
    int32_t steps = 0;
};
std::map<uint32_t, Fell> fell;                       // by a number of its own
float burnt = 0, struck = 0;                         // what the pool and the stalactites took from her
void look_at_stalactites() {
    const Omega it = omega();
    static std::map<const CEntity*, uint32_t> numbers;
    static uint32_t next = 0;
    if (fell.empty()) numbers.clear();
    for (auto& [who, number] : numbers) fell[number].gone = true;
    std::erase_if(numbers, [&](const auto& each) { return std::ranges::find(it.ai->m_falling, each.first) == it.ai->m_falling.end(); });
    for (const CEntity* const each : it.ai->m_falling) {
        const float y = each->place.place().y;
        if (!numbers.contains(each)) numbers[each] = ++next, fell[next].x = each->place.place().x, fell[next].from = y;
        Fell& its = fell[numbers[each]];
        const auto& moves = dynamic_cast<const CStalactiteMovement&>(*each->way(Way::kMovement));
        its.gone = false, its.most = std::max(its.most, y), its.least = std::min(its.least, y), ++its.steps;
        its.stopped |= !moves.m_comes_out, its.fell |= moves.m_velocity.y < -100 && !moves.m_comes_out;
    }
}

const Part kParts[] = {
    {"the first seal", 1500, opens_first_seal},
    {"through the door", 700, comes_in},
    {"it comes", 900, [](uint32_t) { return !g_cutscenes.plays() && omega().ai->m_fights; }},
    {"it beats the floor", 4000, [](uint32_t since) {
        const Omega it = omega();
        static bool shown = false, ended = false;
        static float least_box = 0, had = 0;
        static uint32_t over = 0;
        if (since == 0) begins(), only(it, it.ai->m_quake), had = energy(), fell.clear();
        look(since), look_at_stalactites();
        if (attacks_with(it) == &it.ai->m_quake) {
            if (energy() < had) struck += had - energy();
            if (since % 30 == 0) save("omega_stalactites_" + std::to_string(since));
            if (!it.ai->m_falling.empty()) {
                const Bounds3 box = it.ai->settings().fight_box(*it.own);
                shown = true, least_box = std::max(least_box, box.most.y - it.at().y);
            }
        }
        had = energy();
        ended |= is(plays(*it.own), "attackearthquakeend");
        if (!ended && stands(it) && since % 40 == 0) puts_before(it, 700 + 10 * float(first_number));
        if (!ended || !stands(it) || !it.ai->m_falling.empty()) return false;
        if (++over < 5) return false;
        const float left = it.ai->m_arena_left->x, right = it.ai->m_arena_right->x;
        std::set<int> places;
        int32_t stopped = 0, falling = 0, gone = 0, aside = 0;
        float least = 1e9f, most = 0;
        for (const auto& [number, each] : fell) {
            const float place = (each.x - left - 50) / 100;
            places.insert(int(std::lround(place))), aside += std::fabs(place - std::round(place)) > 0.01f || each.x < left || each.x > right;
            stopped += each.stopped, falling += each.fell, gone += each.gone, least = std::min(least, each.most), most = std::max(most, each.most);
        }
        std::printf("  %zu stalactites at %zu places from %.0f to %.0f; seen %.0f to %.0f high, it stands at %.0f; %d stopped, %d fell; they took %.0f from her\n", fell.size(), places.size(), double(left), double(right), double(least),
                    double(most), double(it.at().y), stopped, falling, double(struck));
        check(fell.size() > 25 && places.size() > 12 && aside == 0, "it beats the floor, and stalactites come down at many places along its arena");
        check(stopped == int32_t(fell.size()) && falling == stopped && gone == stopped, "each comes out of the ceiling, stops, falls, and is gone");
        check(struck > 0, "they hurt her");
        check(shown && least_box >= 800, "while they fall the camera shows the ceiling too");
        tell();
        return true;
    }},
    {"she breaks one", 4000, [](uint32_t since) {
        const Omega it = omega();
        static bool shut = false, open = false;
        if (since == 0) begins(), only(it, it.ai->m_quake), it.ai->m_done.clear(), fell.clear();
        if (since % 40 == 0) puts_before(it, 700);
        for (const CEntity* const each : it.ai->m_falling) {
            auto& moves = dynamic_cast<CStalactiteMovement&>(*each->way(Way::kMovement));
            Hit hit;
            hit.m_damage = 1000, hit.m_kinds = kMissile, hit.m_by = &her();
            if (moves.m_comes_out && !shut) {
                shut = true;
                life_of(*each)->hit(hit);
                check(!each->is_going, "nothing breaks one that still comes out");
            } else if (!moves.m_comes_out && !open) {
                open = true;
                life_of(*each)->hit(hit);
                check(each->is_going, "but one that falls breaks from a missile");
                break;
            }
        }
        return shut && open && stands(it) && it.ai->m_falling.empty();
    }},
    {"the pool", 6000, [](uint32_t since) {
        const Omega it = omega();
        static float had = 0;
        static uint32_t flames = 0, in_air = 0, stood = 0, burning = 0, after = 0;
        static bool ended = false, dies_down = false, was_in_air = false;
        if (since == 0) begins(), it.life->set_life(it.life->m_most * 0.6f, false), only(it, it.ai->m_pool), had = energy(), fell.clear();
        look(since), look_at_stalactites();
        const COmegaPlasmaPoolAttack& pool = it.ai->m_pool;
        const bool pours = attacks_with(it) == &pool;
        if (pours && since % 30 == 0) save("omega_pool_" + std::to_string(since));
        // She stands in it at first, and jumps later.
        static uint32_t begun = 0;
        if (pours && !begun) begun = since;
        const uint32_t past = begun ? since - begun : 0;
        press(pours && past > 110 && past % 50 < 25 ? std::vector{kJumps} : std::vector<SDL_Scancode>{});
        if (pours && pool.m_far > 0) {
            const float lost = had - energy();
            const bool is_burnt = lost > 0 && std::fabs(lost - attack_damage("fDamageOmegaPlasmaPool")) < 1;
            if (is_burnt) burnt += lost, was_in_air ? ++in_air : ++stood;   // a hit throws her up at once, so what counts is where she was before
        }
        had = energy(), was_in_air = here().y > kFloor + 60;
        if (it.ai->m_is_lit) flames = std::max(flames, it.ai->m_light.m_count), ++burning;
        else if (it.ai->m_light.m_count) dies_down = true;
        ended |= is(plays(*it.own), "attackplasmapoolspend");
        if (!ended && stands(it) && since % 40 == 0) puts_before(it, 700 + 10 * float(first_number));
        if (!ended || !stands(it)) return false;
        if (++after < 60) return false;
        std::printf("  the pool: %.0f to each side of %.0f %.0f; %u flames for %u steps; it burnt her %u times while she stood and took %.0f, %zu stalactites\n", double(pool.m_far), double(pool.m_middle.x), double(pool.m_middle.y), flames, burning,
                    stood, double(burnt), fell.size());
        check(pool.m_far == 3300 && std::fabs(pool.m_middle.y - it.at().y) < 400, "its plasma falls on the floor, and the pool spreads over all of it");
        check(flames > 60 && burning > 150 && dies_down && it.ai->m_light.m_count == 0, "flames burn along the whole floor, and die down after it");
        check(stood > 0 && in_air == 0, "it hurts her while she stands there, and not in the air");
        check(fell.size() > 8, "stalactites come down meanwhile");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    void(&alpha), void(&fight_is_on), void(&bites), void(&after_tail);
    return play(20000, 13);
}
