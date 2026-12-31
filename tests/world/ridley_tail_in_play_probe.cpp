// The game itself, without a window, with Ridley on the surface and his tail: the pricks in the first stage, the advanced ones with their wave and the sweep in the second, and the circular tail for a Samus who is high up. Each of
// them hits Samus as she stays and misses her as she gets away. The argument is what the random numbers begin with.
#include "ridley_attacks_in_play.h"

namespace {

enum class Does { kStands, kJumps, kSpaceJumps, kStaysHigh, kFalls };   // she jumps over the tail, and over its wave; is over him and then behind him in a Space Jump; is held high up, or let go as he begins

constexpr uint32_t kPrickComes = 43, kSpins = 12;     // steps from the beginning of the attack; and between two jumps in the air

struct Tail {
    const char* name;                                // of the picture and the checks
    const char* only;                                // the one attack he may choose
    const char* action;                              // what its actions begin with
    float ahead;                                     // how far before him she is as it begins
    Does does;
    float high = 0;                                  // above the floor
};

CEntity* his_wave() {
    static const StringId kWave("ridleytailprickshockwave");
    for (CEntity* const one : game_entities().m_stepped.m_entities)
        if (one->actor_class && one->actor_class->name == kWave && !one->is_going) return one;
    return nullptr;
}

bool whips(uint32_t since, const Tail& what) {
    static bool is_ready = false;
    static float lost = 0, way = 1, at = 0;
    static uint32_t began = 0, waves = 0;
    static std::string seen;
    const Ridley it = ridley_now();
    const std::string now = plays(*it.own);
    if (since == 0) is_ready = false;
    const float loses = since ? 1099 - life_of(her())->life() : 0;
    keeps_her_well();
    stays_as_he_is(it);
    if (since == 0) script::call("Game.SetItemAmount", {"Samus", "ITEM_SPACE_JUMP", what.does == Does::kSpaceJumps ? 1.0f : 0.0f});
    if (!is_ready) {
        press(kNone), hold_attacks(it, "none of them");
        if (since < 30 || his_fire() || his_wave() || !rests(it)) return false;
        if (!has_space(it)) return stands_at(her(), kMiddle, kFloor), false;
        if (plays(her()) != "relax") return false;
        way = side_of(it), is_ready = true, began = since, lost = 0, waves = 0, seen.clear();
        at = it.at().x + way * (what.ahead + 40 * float(first_number));
        stands_at(her(), at, kFloor);
        return false;
    }
    hold_attacks(it, seen.empty() ? what.only : "none of them");
    const bool does = now.rfind(what.action, 0) == 0;
    if (what.high > 0 && (seen.empty() || (does && what.does == Does::kStaysHigh))) her().put_at({at, kFloor + what.high, 0});
    if (does && seen.find(now) == std::string::npos) seen += (seen.empty() ? "" : " ") + now;
    const CEntity* const wave = his_wave();
    if (!seen.empty()) lost += std::max(loses, 0.0f);
    if (!seen.empty() && loses > 0) tells("hurt");
    waves += wave != nullptr;
    std::vector<SDL_Scancode> keys;
    const uint32_t steps = since - began;
    const SDL_Scancode away = way > 0 ? kRight : kLeft, back = way > 0 ? kLeft : kRight;
    if (!seen.empty() && what.does == Does::kJumps) {
        if (steps >= kPrickComes && steps < kPrickComes + 40) keys = {away};
        if ((steps >= kPrickComes && steps < kPrickComes + 12) || (wave && std::fabs(wave->place.place().x - here().x) < 650)) keys.push_back(kJumps);
    }
    if (!seen.empty() && what.does == Does::kSpaceJumps) {
        if (steps < 40) keys = {away};
        if (steps > 94) keys = {back};
        if (steps >= kSpins && steps < 90 && (steps - kSpins) % 22 < 12) keys.push_back(kJumps);
    }
    press(keys);
    if (!seen.empty() && (since - began) % 6 == 0) save(std::string(what.name) + "_" + std::to_string(1000 + since - began));
    if (since - began < 1200 && (seen.empty() || does || wave)) return false;
    std::printf("  %s: %s, she lost %.0f in %u steps\n", what.name, seen.c_str(), double(lost), since - began);
    check((waves > 0) == (what.only == std::string("TAILPRICKSADVANCED")), std::string(what.name) + ": whether a wave comes of it");
    const bool hits = what.does == Does::kStands || what.does == Does::kStaysHigh;
    check(!seen.empty() && (lost > 0) == hits, std::string(what.name) + (hits ? ": he hits her as she stays" : ": he misses her as she gets away"));
    hold_attacks(it, "none of them");
    return true;
}
template <const auto& kWhat> bool whip(uint32_t since) { return whips(since, kWhat); }

constexpr Tail kPricks{"pricks", "TAILPRICKS", "attacktailpricks", 600, Does::kStands}, kPricksMiss{"pricks_miss", "TAILPRICKS", "attacktailpricks", 600, Does::kJumps};
constexpr Tail kCircle{"circle", "CIRCULARTAIL", "attackcirculartail", 500, Does::kStaysHigh, 1400}, kCircleMisses{"circle_misses", "CIRCULARTAIL", "attackcirculartail", 500, Does::kFalls, 1400};
constexpr Tail kAdvanced{"advanced", "TAILPRICKSADVANCED", "attacktailpricks", 500, Does::kStands}, kAdvancedMiss{"advanced_miss", "TAILPRICKSADVANCED", "attacktailpricks", 500, Does::kJumps};
constexpr Tail kSweep{"sweep", "TAILSWEEP", "attacktailsweep", 1300, Does::kStands}, kSweepMisses{"sweep_misses", "TAILSWEEP", "attacktailsweep", 1300, Does::kSpaceJumps};

const Part kParts[] = {
    {"goes in", 400, [](uint32_t) { press(std::vector{kRight}); return g_cutscenes.plays(); }},
    {"the scene", 1200, [](uint32_t) { press(kNone); return !g_cutscenes.plays(); }},
    {"pricks", 3000, whip<kPricks>},
    {"and they miss", 3000, whip<kPricksMiss>},
    {"the circular tail", 3000, whip<kCircle>},
    {"and it misses", 3000, whip<kCircleMisses>},
    {"the second stage", 2000, [](uint32_t since) { return changes(since, 1, "airpresetchange"); }},
    {"takes off", 1500, [](uint32_t since) {
        const Ridley it = ridley_now();
        keeps_her_well(), press(kNone), hold_attacks(it, "TAKEOFF");
        if (since == 0) it.ai->m_is_to_for = 0;
        return !is_on_foot(it) && rests(it);
    }},
    {"pricks with a wave", 3000, whip<kAdvanced>},
    {"and they miss", 3000, whip<kAdvancedMiss>},
    {"the sweep", 3000, whip<kSweep>},
    {"and it misses", 3000, whip<kSweepMisses>},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    void(&alpha), void(&fight_is_on), void(&strikes);   // of other tests
    return play(17000, 22);
}
