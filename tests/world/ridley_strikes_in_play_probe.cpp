// The game itself, without a window, with Ridley on the surface as he attacks: his stomp in the first stage, his change to the second, in which he comes down, then the swipes, the take-off and the landing there, and the mega swipe in
// the third. Each of them hits Samus as she stands and misses her as she runs away, by the buttons. When he comes down and goes up, and what forces him to. The argument is what the random numbers begin with.
#include "ridley_in_play.h"
#include "game/engine/game_object.h"

#include "game/world/enemy_movement.h"
#include "game/world/input_component.h"

namespace {

constexpr float kMiddle = -8500, kFloor = 2027;       // of his room; she stands there
using State = CEnemyMovement::State;

State state_of(const Ridley& it) { return dynamic_cast<CEnemyMovement*>(it.own->way(Way::kEnemyMovement))->state; }
float side_of(const Ridley& it) { return it.turned() > 0 ? 1.0f : -1.0f; }
bool is_on_foot(const Ridley& it) { return state_of(it) == State::kWalking; }
bool rests(const Ridley& it) {
    const std::string now = plays(*it.own);
    return now == "relax" || now == "airrelax" || now == "walk" || now == "back";
}
// So far from the end of his room that he looks to; and she runs that way.
bool has_space(const Ridley& it) { return std::fabs((side_of(it) > 0 ? it.ai->m_room.most.x : it.ai->m_room.least.x) - it.at().x) > 3000; }
void hold_attacks(const Ridley& it, const char* only) { it.ai->m_forced_attack = StringId(only), it.ai->m_forced_preset = it.ai->m_preset; }
void stays_as_he_is(const Ridley& it) {              // in the first stage he always flies
    if (it.ai->m_preset > 0) it.ai->m_moves_so_for = 0, it.ai->m_is_to_for = 100;
}

struct Strike {
    const char* name;                                // of the picture and the checks
    const char* only;                                // the one attack he may choose, or all he has
    const char* action;                              // what its actions begin with
    float ahead;                                     // how far before him she stands as it begins
    bool runs, hits;                                 // she runs away from him; she is hurt
};

// He rests, with much of his room before him; she stands before him, he strikes, and she stands or runs.
bool strikes(uint32_t since, const Strike& what) {
    static bool is_ready = false;
    static float lost = 0, way = 1;
    static uint32_t began = 0;
    static std::string seen;
    const Ridley it = ridley_now();
    const std::string now = plays(*it.own);
    if (since == 0) is_ready = false;
    const float loses = since ? 1099 - life_of(her())->life() : 0;
    keeps_her_well();
    stays_as_he_is(it);
    if (!is_ready) {
        press(kNone), hold_attacks(it, "none of them");
        if (plays(her()) != "relax" || since < 30) return false;
        if (!has_space(it)) return stands_at(her(), kMiddle, kFloor), false;
        if (!rests(it)) return false;
        way = side_of(it), is_ready = true, began = since, lost = 0, seen.clear();
        stands_at(her(), it.at().x + way * (what.ahead + 40 * float(first_number)), kFloor);
        return false;
    }
    hold_attacks(it, what.only);
    const bool does = now.rfind(what.action, 0) == 0;
    if (does && seen.find(now) == std::string::npos) seen += (seen.empty() ? "" : " ") + now;
    lost += std::max(loses, 0.0f);
    press(does && what.runs ? std::vector{way > 0 ? kRight : kLeft} : kNone);
    if (does && (since - began) % 6 == 0) save(std::string(what.name) + "_" + std::to_string(1000 + since - began));
    if (since - began < 400 && (seen.empty() || now.rfind("attack", 0) == 0)) return false;
    std::printf("  %s: %s, she lost %.0f in %u steps, he then at %.0f\n", what.name, seen.c_str(), double(lost), since - began, double(it.at().x));
    check(!seen.empty() && (lost > 0) == what.hits, std::string(what.name) + (what.hits ? ": he hits her as she stands" : ": he misses her as she runs"));
    hold_attacks(it, "none of them");
    return true;
}
template <const auto& kWhat> bool strike(uint32_t since) { return strikes(since, kWhat); }

constexpr Strike kStomp{"stomp", "", "attackstomp", 60, false, true}, kStompMisses{"stomp_misses", "", "attackstomp", 60, true, false};
constexpr Strike kSwipe{"swipe", "", "attackswipe", 600, false, true}, kSwipeMisses{"swipe_misses", "", "attackswipe", 600, true, false};
constexpr Strike kMega{"mega", "MEGASWIPE", "attackmegaswipe", 600, false, true}, kMegaMisses{"mega_misses", "MEGASWIPE", "attackmegaswipe", 640, true, false};

// The next stage begins as his life is down to its border. She can do nothing until he has shown it, and nothing hurts her.
bool changes(uint32_t since, int stage, const char* action) {
    static float at = 0;
    static uint32_t could_not = 0, slow = 0;
    const Ridley it = ridley_now();
    if (since == 0) {
        keeps_her_well(), press(kNone);
        hold_attacks(it, "none of them");
        it.life->set_life(it.ai->settings().preset_from(stage) * it.life->most() + 1, false);
        hits(it, kPlasmaBeam, 1000, "head");
        could_not = slow = 0;
        return check(it.ai->m_preset == stage && plays(*it.own) == action && life_of(her())->m_only_reacts, std::string(action) + ": he cries out, and nothing hurts her"), false;
    }
    if (since == 5) at = here().x;
    press(std::vector{kRight});
    const bool is_deaf = dynamic_cast<CInputComponent*>(her().way(Way::kInput))->is_input_ignored();
    could_not += is_deaf, slow += game_speed() == 0.2f;
    if (since % 6 == 0) save(std::string(action) + "_" + std::to_string(1000 + since));
    if (is_deaf && since > 5 && std::fabs(here().x - at) > 60) check(false, "she runs meanwhile"), at = here().x;
    if (since < 200) return false;
    tells("changed");
    press(kNone);
    std::printf("  she could do nothing for %u steps\n", could_not);
    check(could_not > 60 && could_not < 90 && !is_deaf && !life_of(her())->m_only_reacts, std::string(action) + ": she could do nothing for a while, and now she can");
    check(is_on_foot(it) && std::fabs(it.at().y - it.ai->m_room.least.y) < 350 && it.ai->m_wants == State::kWalking, std::string(action) + ": he is on foot");
    check(slow == 26 && game_speed() == 1, std::string(action) + ": time goes at a fifth for 26 steps, which were " + std::to_string(slow));
    if (stage == 1) check(it.ai->m_is_to_for >= 20 && it.ai->m_is_to_for <= 25, "for 20 to 25 seconds");
    return true;
}

// His time on foot or in the air is over: he goes up, or comes down on her.
bool goes_over(uint32_t since, bool up, bool runs) {
    static uint32_t began = 0;
    static float lost = 0, way = 1;
    static std::string seen;
    const Ridley it = ridley_now();
    const std::string now = plays(*it.own), name = up ? "takeoff" : runs ? "landing_misses" : "landing";
    const float loses = since ? 1099 - life_of(her())->life() : 0;
    keeps_her_well();
    if (since == 0) began = 0;
    if (!began) {
        press(kNone), hold_attacks(it, "none of them");
        if (since == 0 && up != is_on_foot(it)) check(false, name + ": he isn't as he should be");
        stays_as_he_is(it);
        if (plays(her()) != "relax" || since < 30) return false;
        if (!has_space(it)) return stands_at(her(), kMiddle, kFloor), false;
        if (!rests(it)) return false;
        way = side_of(it), began = since, lost = 0, seen.clear();
        stands_at(her(), it.at().x + way * (900 + 40 * float(first_number)), kFloor);
        it.ai->m_moves_so_for = 99;                  // of 100 seconds
        return false;
    }
    hold_attacks(it, it.ai->m_moves_so_for > 99 ? "none of them" : "");
    const bool does = now.rfind("attack", 0) == 0;
    if (does && seen.find(now) == std::string::npos) seen += (seen.empty() ? "" : " ") + now;
    lost += std::max(loses, 0.0f);
    press(does && runs ? std::vector{way > 0 ? kRight : kLeft} : kNone);
    if (does && (since - began) % 6 == 0) save(name + "_" + std::to_string(1000 + since - began));
    if (since - began < 400 && (seen.empty() || does)) return false;
    std::printf("  %s: %s, she lost %.0f in %u steps\n", name.c_str(), seen.c_str(), double(lost), since - began);
    check(seen == (up ? "attacktakeoff" : "attacklandinginit attacklandingend") && since - began >= 30 && is_on_foot(it) != up, name + ": he does as his time is over");
    check((lost > 0) == (!up && !runs), name + ": whether he hits her");
    hold_attacks(it, "none of them");
    return true;
}

const Part kParts[] = {
    {"goes in", 400, [](uint32_t) { press(std::vector{kRight}); return g_cutscenes.plays(); }},
    {"the scene", 1200, [](uint32_t) { press(kNone); return !g_cutscenes.plays(); }},
    {"stomp", 1500, strike<kStomp>},
    {"stomp misses", 1500, strike<kStompMisses>},
    {"the second stage", 300, [](uint32_t since) { return changes(since, 1, "airpresetchange"); }},
    {"swipe", 1500, strike<kSwipe>},
    {"swipe misses", 1500, strike<kSwipeMisses>},
    {"takes off", 1500, [](uint32_t since) { return goes_over(since, true, false); }},
    {"no stomp in the middle", 1500, [](uint32_t since) {
        const Ridley it = ridley_now();
        static uint32_t near = 0;
        static bool stomps = false;
        if (since == 0) near = 0, stomps = false;
        keeps_her_well(), press(kNone), stays_as_he_is(it), hold_attacks(it, "STOMP");
        it.ai->m810 = 0;
        if (since % 60 == 0) stands_at(her(), kMiddle, kFloor);
        near += std::fabs(it.at().x - kMiddle) < 1200, stomps |= plays(*it.own) == "attackstompinit";
        if (near < 200) return false;
        check(!stomps, "in the second stage he doesn't stomp in the middle of his room");
        it.ai->m810 = 3;                             // turns he has made after her
        stands_at(her(), it.at().x + side_of(it) * 100, kFloor);
        return true;
    }},
    {"three turns", 200, [](uint32_t since) {
        const Ridley it = ridley_now();
        keeps_her_well(), press(kNone), stays_as_he_is(it), hold_attacks(it, "none of them");
        if (plays(*it.own) != "attackstompinit") return false;
        check(it.ai->m810 == 0, "but he does as he has turned three times and she is still under him");
        return true;
    }},
    {"lands", 1500, [](uint32_t since) { return goes_over(since, false, false); }},
    {"she is high up", 400, [](uint32_t since) {
        const Ridley it = ridley_now();
        static uint32_t up = 0;
        keeps_her_well(), press(kNone), hold_attacks(it, "");
        if (since == 0) up = 0, stays_as_he_is(it), hold_attacks(it, "none of them");
        if (!rests(it) && !up && plays(*it.own) != "attacktakeoff") return false;
        if (!up) stands_at(her(), it.at().x + side_of(it) * 1500, it.ai->m_room.least.y + it.ai->settings().m_high_from + 300);
        if (!up && is_on_foot(it)) return false;
        if (!up) check(it.ai->m_forced_up && since >= 15, "she is above him for a while: he goes up after her before his time"), up = since;
        hold_attacks(it, "none of them");
        if (it.ai->m_wants != State::kWalking) return false;
        check(!it.ai->m_forced_up && it.ai->m_is_to_for - it.ai->m_moves_so_for >= it.ai->settings().m_walks_after_forced - 1, "and wants to come down as she is down");
        return true;
    }},
    {"lands, she runs", 1500, [](uint32_t since) { return goes_over(since, false, true); }},
    {"the third stage", 300, [](uint32_t since) { return changes(since, 2, "presetchange"); }},
    {"mega swipe", 1500, strike<kMega>},
    {"mega swipe misses", 1500, strike<kMegaMisses>},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    void(&alpha), void(&fight_is_on);                // of the first Metroid's
    return play(9000, 26);
}
