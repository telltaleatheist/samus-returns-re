// What the tests of Ridley's attacks in the game itself share: that he does the one that a test asks for, beside a Samus who stands or runs, and the way from one stage to the next.
#pragma once
#include "ridley_in_play.h"
#include "game/engine/game_object.h"

#include <algorithm>
#include <iterator>

#include "game/world/actor_class.h"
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

// How much there is of his balls of fire and of their waves.
size_t his_fire() {
    static const StringId kThey[] = {StringId("ridleyfireball"), StringId("ridleyfireballbig"), StringId("ridleyfiresweepball"), StringId("floorshockwave")};
    size_t there = 0;
    for (const CEntity* const one : game_entities().m_stepped.m_entities) there += one->actor_class && std::ranges::find(kThey, one->actor_class->name) != std::end(kThey);
    return there;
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
        if (plays(her()) != "relax" || since < 30 || his_fire()) return false;
        if (!has_space(it)) return stands_at(her(), kMiddle, kFloor), false;
        if (!rests(it)) return false;
        way = side_of(it), is_ready = true, began = since, lost = 0, seen.clear();
        stands_at(her(), it.at().x + way * (what.ahead + 40 * float(first_number)), kFloor);
        return false;
    }
    hold_attacks(it, what.only);
    const bool does = now.rfind(what.action, 0) == 0;
    if (does && seen.find(now) == std::string::npos) seen += (seen.empty() ? "" : " ") + now;
    if (does) lost += std::max(loses, 0.0f);         // what follows is another attack
    press(does && what.runs ? std::vector{way > 0 ? kRight : kLeft} : kNone);
    if (does && (since - began) % 6 == 0) save(std::string(what.name) + "_" + std::to_string(1000 + since - began));
    if (since - began < 400 && (seen.empty() || does)) return false;
    std::printf("  %s: %s, she lost %.0f in %u steps, he then at %.0f\n", what.name, seen.c_str(), double(lost), since - began, double(it.at().x));
    check(!seen.empty() && (lost > 0) == what.hits, std::string(what.name) + (what.hits ? ": he hits her as she stands" : ": he misses her as she runs"));
    hold_attacks(it, "none of them");
    return true;
}

// The next stage begins as his life is down to its border. She can do nothing until the camera has shown it, and nothing hurts her; then its scene plays (more of both in ridley_beaten_in_play).
bool changes(uint32_t since, int stage, const char* action) {
    static float at = 0;
    static uint32_t could_not = 0, slow = 0, over = 0;
    static bool had_scene = false;
    const Ridley it = ridley_now();
    if (since == 0) {
        keeps_her_well(), press(kNone);
        hold_attacks(it, "none of them");
        it.life->set_life(it.ai->settings().preset_from(stage) * it.life->most() + 1, false);
        hits(it, kPlasmaBeam, 1000, "head");
        could_not = slow = over = 0, had_scene = false;
        return check(it.ai->m_preset == stage && plays(*it.own) == action && life_of(her())->m_only_reacts, std::string(action) + ": he cries out, and nothing hurts her"), false;
    }
    if (since == 5) at = here().x;
    if (g_cutscenes.plays()) return press(kNone), had_scene = true, false;
    if (had_scene && !over) over = since;
    press(over ? kNone : std::vector{kRight});
    const bool is_deaf = dynamic_cast<CInputComponent*>(her().way(Way::kInput))->is_input_ignored();
    could_not += is_deaf, slow += game_speed() == 0.2f;
    if (since % 6 == 0) save(std::string(action) + "_" + std::to_string(1000 + since));
    if (is_deaf && since > 5 && std::fabs(here().x - at) > 60) check(false, "she runs meanwhile"), at = here().x;
    if (!over || since < over + 60) return false;
    tells("changed");
    press(kNone);
    std::printf("  she could do nothing for %u steps\n", could_not);
    check(could_not > 60 && could_not < 90 && !is_deaf && !life_of(her())->m_only_reacts, std::string(action) + ": she could do nothing for a while, and now she can");
    check(is_on_foot(it) && std::fabs(it.at().y - it.ai->m_room.least.y) < 350 && it.ai->m_wants == State::kWalking, std::string(action) + ": he is on foot");
    check(slow == 26 && game_speed() == 1, std::string(action) + ": time goes at a fifth for 26 steps, which were " + std::to_string(slow));
    if (stage == 1) check(it.ai->m_is_to_for >= 20 && it.ai->m_is_to_for <= 25, "for 20 to 25 seconds");
    return true;
}

}  // namespace
