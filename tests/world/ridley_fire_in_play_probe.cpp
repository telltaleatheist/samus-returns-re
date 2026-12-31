// The game itself, without a window, with Ridley on the surface and his fire: the five balls out of the air, the big one on the ground, those that follow his swipes, and the sweep. Each of them hits Samus as she stands and
// misses her as she gets away, by the buttons. The argument is what the random numbers begin with.
#include "ridley_attacks_in_play.h"

#include "game/combat/hit.h"

namespace {

enum class Does { kStands, kRuns, kJumps, kJumpsUnder };   // she runs away from him, jumps as a ball comes, or runs under him first

constexpr uint32_t kSweepLasts = 91;                 // steps

struct Fire {
    const char* name;                                // of the picture and the checks
    const char* only;                                // the one attack he may choose
    const char* action;                              // what his action with the fire begins with
    float ahead;                                     // how far before him she stands as it begins
    Does does;                                       // as his fire is there
    size_t balls;                                    // so many at once, with the wave that one sends
};

// No weapon of hers does anything to a small ball: the shot flies on, and so does the ball.
bool withstands_all() {
    CEntity* ball = nullptr;
    for (CEntity* const one : game_entities().m_stepped.m_entities)
        if (one->actor_class && one->actor_class->name == StringId("ridleyfireball")) ball = one;
    if (!ball) return false;
    for (const uint32_t kind : {msr::game::kPowerBeam, msr::game::kIceBeam, msr::game::kPlasmaBeam, msr::game::kMissile, msr::game::kSuperMissile}) {
        Hit hit;
        hit.m_damage = 1000, hit.m_kinds = kind, hit.m_by = &her();
        if (life_of(*ball)->lets_through(kind, nullptr) != Passes::kYes || life_of(*ball)->hit(hit) != HitResult::kFliesOn || ball->is_going || life_of(*ball)->life() < 800) return false;
    }
    return true;
}

// He rests, with much of his room before him; she stands before him, he shoots, and she stands or gets away until the last of his fire is gone.
bool fires(uint32_t since, const Fire& what) {
    static bool is_ready = false;
    static float lost = 0, way = 1;
    static uint32_t began = 0, fired = 0;
    static size_t most = 0;
    static std::string seen;
    const Ridley it = ridley_now();
    const std::string now = plays(*it.own);
    if (since == 0) is_ready = false;
    const float loses = since ? 1099 - life_of(her())->life() : 0;
    keeps_her_well();
    stays_as_he_is(it);
    if (!is_ready) {
        press(kNone), hold_attacks(it, "none of them");
        if (plays(her()) != "relax" || since < 30 || his_fire()) return false;
        if (!has_space(it)) return stands_at(her(), kMiddle, kFloor), false;
        if (!rests(it)) return false;
        way = side_of(it), is_ready = true, began = since, lost = 0, most = 0, seen.clear();
        stands_at(her(), it.at().x + way * (what.ahead + 40 * float(first_number)), kFloor);
        return false;
    }
    const bool ran_far = std::fabs(it.at().x - here().x) > 1500;   // out of a swipe that no ball followed: there he stands and waits, as only the swipe is allowed him
    if (seen.empty() && rests(it) && (ran_far || !has_space(it))) return is_ready = false;   // near the end of his room he doesn't shoot after a swipe
    const bool does = now.rfind(what.action, 0) == 0;
    hold_attacks(it, seen.empty() ? what.only : "none of them");
    if (does && seen.empty()) fired = since;
    if (does && seen.find(now) == std::string::npos) seen += (seen.empty() ? "" : " ") + now;
    const size_t there = his_fire();
    if (there == 5 && most < 5 && what.does == Does::kStands) check(withstands_all(), "her shots do nothing to the balls");
    most = std::max(most, there);
    if (!seen.empty()) lost += std::max(loses, 0.0f);
    std::vector<SDL_Scancode> keys;
    if (!seen.empty() && what.does == Does::kRuns) keys = {way > 0 ? kRight : kLeft};
    if (there && what.does == Does::kJumps) keys = {kJumps};
    if (!seen.empty() && what.does == Does::kJumpsUnder && (since - fired) % kSweepLasts > 36) keys = {way > 0 ? kLeft : kRight};
    if (there && what.does == Does::kJumpsUnder) keys.push_back(kJumps);
    if (seen.empty() && now.rfind("attackswipe", 0) == 0) keys = {way > 0 ? kRight : kLeft};   // out of the swipe before it
    press(keys);
    if (!seen.empty() && (since - began) % 6 == 0) save(std::string(what.name) + "_" + std::to_string(1000 + since - began));
    if (since - began < 1200 && (seen.empty() || does || there)) return false;
    std::printf("  %s: %s, %zu at once, she lost %.0f in %u steps\n", what.name, seen.c_str(), most, double(lost), since - began);
    check(!seen.empty() && most == what.balls, std::string(what.name) + ": so many come");
    check((lost > 0) == (what.does == Does::kStands), std::string(what.name) + (what.does == Does::kStands ? ": he hits her as she stands" : ": he misses her as she gets away"));
    hold_attacks(it, "none of them");
    return true;
}
template <const auto& kWhat> bool fire(uint32_t since) { return fires(since, kWhat); }

constexpr Fire kAir{"air", "FIREBALLSAIR", "attackfireballsair", 600, Does::kStands, 5}, kAirMisses{"air_misses", "FIREBALLSAIR", "attackfireballsair", 600, Does::kRuns, 5};
constexpr Fire kGround{"ground", "FIREBALLSGROUND", "attackfireballsground", 1200, Does::kStands, 1}, kGroundMisses{"ground_misses", "FIREBALLSGROUND", "attackfireballsground", 1200, Does::kJumps, 1};
constexpr Fire kSwipe{"after_swipe", "SWIPE", "attackfireballsground", 600, Does::kStands, 1}, kSwipeMisses{"after_swipe_misses", "SWIPE", "attackfireballsground", 600, Does::kJumps, 1};
constexpr Fire kMega{"after_mega", "MEGASWIPE", "attackfireballsground", 600, Does::kStands, 1}, kMegaMisses{"after_mega_misses", "MEGASWIPE", "attackfireballsground", 600, Does::kJumps, 1};
constexpr Fire kSweep{"sweep", "FIRESWEEP", "attackfiresweep", 400, Does::kStands, 2}, kSweepMisses{"sweep_misses", "FIRESWEEP", "attackfiresweep", 400, Does::kJumpsUnder, 2};

const Part kParts[] = {
    {"goes in", 400, [](uint32_t) { press(std::vector{kRight}); return g_cutscenes.plays(); }},
    {"the scene", 1200, [](uint32_t) { press(kNone); return !g_cutscenes.plays(); }},
    {"balls out of the air", 3000, fire<kAir>},
    {"and they miss", 3000, fire<kAirMisses>},
    {"the second stage", 2000, [](uint32_t since) { return changes(since, 1, "airpresetchange"); }},
    {"the ball on the ground", 3000, fire<kGround>},
    {"and it misses", 3000, fire<kGroundMisses>},
    {"after a swipe", 3000, fire<kSwipe>},
    {"and it misses", 3000, fire<kSwipeMisses>},
    {"the third stage", 2000, [](uint32_t since) { return changes(since, 2, "presetchange"); }},
    {"after the big swipe", 3000, fire<kMega>},
    {"and it misses", 3000, fire<kMegaMisses>},
    {"takes off", 1500, [](uint32_t since) {
        const Ridley it = ridley_now();
        keeps_her_well(), press(kNone), hold_attacks(it, "TAKEOFF");
        if (since == 0) it.ai->m_is_to_for = 0;
        return !is_on_foot(it) && rests(it);
    }},
    {"the sweep of fire", 3000, fire<kSweep>},
    {"and it misses", 1500, [](uint32_t since) {
        if (!fires(since, kSweepMisses)) return false;
        return check(plays(*ridley_now().own) == "attackstompinit", "she drew him to the end of his room, so he stomps instead of another"), true;
    }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    void(&alpha), void(&fight_is_on), void(&strikes);   // of other tests
    return play(15000, 32);
}
