// The game itself, without a window, with the Queen of Area 10, who bites, is struck back, held by the Grapple Beam and pulled until she is stunned, and then takes the ball in: what the tests of her mouth and of what is in her share.
#pragma once
#include "queen_in_play.h"

#include "game/camera/camera_presets.h"
#include "game/camera/queen_camera.h"
#include "game/engine/game_clock.h"
#include "game/graphics/animation_nodes.h"
#include "game/world/ability_component.h"
#include "game/world/aim_component.h"
#include "game/world/gun_component.h"

namespace {

[[maybe_unused]] bool is_usual() { return !queen().ai->is_grappled(); }
[[maybe_unused]] bool her_camera() { return dynamic_cast<const CQueenGrappleCameraCtrl*>(game_camera(game_entities())->first()); }
[[maybe_unused]] Vector3 mouth() {
    const Collider& its = *dynamic_cast<CCollisionComponent*>(queen().own->way(Way::kCollision))->find(StringId("mouth"));
    return {its.m_place.rows[0][3], its.m_place.rows[1][3], 0};
}
[[maybe_unused]] std::vector<SDL_Scancode> aims() {
    bool in_line = false;
    return aims_at(mouth(), &in_line);
}
[[maybe_unused]] bool in_air() { return movement().in_air; }
[[maybe_unused]] bool takes_hold() { return dynamic_cast<CAimComponent*>(her().way(Way::kAim))->m_takes_hold; }
[[maybe_unused]] void presses(std::vector<SDL_Scancode> keys, std::initializer_list<SDL_Scancode> more) { keys.insert(keys.end(), more), press(keys); }
[[maybe_unused]] float standing() { return 280 + shifted(); }
[[maybe_unused]] bool is_solid() { return dynamic_cast<CCollisionComponent*>(queen().own->way(Way::kCollision))->is_enabled; }

// What she did, each once.
std::vector<std::string> did;
[[maybe_unused]] void look(uint32_t since) {
    if (since == 0) did.clear();
    if (const std::string now = plays(*queen().own); did.empty() || did.back() != now) did.push_back(now);
}
[[maybe_unused]] bool did_all(const std::vector<std::string>& in_order) {
    size_t next = 0;
    for (const std::string& each : did)
        if (next < in_order.size() && each == in_order[next]) ++next;
    if (next < in_order.size()) std::printf("  she never comes to %s\n", in_order[next].c_str());
    return next == in_order.size();
}

[[maybe_unused]] bool beam_for_lock = false;         // struck back, she has the Grapple Beam in hand at once
// Samus walks to where the bite comes; the Queen staggers, bites, and is struck back.
[[maybe_unused]] bool opens(uint32_t since) {
    static bool staggers = false;
    const Queen it = queen();
    if (since == 0) no_attacks(it), staggers = false;
    look(since), keeps_her_well();
    if (!staggers) {
        const float to = standing() + 220;
        if (is_ball() || plays(her()).starts_with("crouch")) press(since % 10 < 5 ? std::vector{kUp} : kNone);
        else if (std::fabs(here().x - to) > 40) press({here().x > to ? kLeft : kRight});
        else if (press(kNone); !in_air()) staggers = true, start_action(*it.own, "staggerinit", kAgain);
        return false;
    }
    const int frame = plays(it, "staggergiantbite") ? animation_of(*it.own)->frame_in("FullBody") : -1;
    if (frame >= 14 && frame < 40 && here().x > standing()) press({kLeft});
    else press(frame >= 48 && frame < 51 ? std::vector{kStrikes} : kNone);
    const auto& guns = *dynamic_cast<CGunComponent*>(her().way(Way::kGun));
    beam_for_lock |= dynamic_cast<CAimComponent*>(her().way(Way::kAim))->m_locked_on.get() == it.own && guns.m_chosen_by == GunChosenBy::kLock && guns.m_gun->m_name == StringId("grapplebeam");
    return plays(it, "attacksynchrofailloop");
}
[[maybe_unused]] bool grabs(uint32_t since) {
    (takes_hold() || queen().ai->is_in_pull()) && since % 20 > 4 ? presses(aims(), {kFires}) : press(aims());
    return queen().ai->is_in_pull();
}

[[maybe_unused]] uint32_t stage_of_pull = 0;         // steps since it began
[[maybe_unused]] bool pulls(uint32_t since) {
    static bool held = false;
    static float x = 0;
    if (since == 0) held = false, look(0), x = here().x;
    look(1), keeps_her_well();
    if (!held) {
        held = grabs(since), stage_of_pull = 0;
        return false;
    }
    if (++stage_of_pull == 25) save("pull");
    press({kFreely, kRight, kFires});
    if (!queen().ai->is_stunned()) return false;
    std::printf("  pulled for %u steps, she went from %.0f to %.0f\n", stage_of_pull, double(x), double(here().x));
    check(did_all({"yankinit", "yankdrag", "stuninit"}) && her_camera(), "a long pull stuns her");
    return true;
}

// Of a test that asks for more: as she took the ball in, and after each step with it inside.
[[maybe_unused]] void (*takes_in)() = nullptr;
[[maybe_unused]] void (*asks)() = nullptr;

// The ball goes in, and how it is in there meanwhile.
struct Inside {
    bool in = false;
    uint32_t at = 0, hits = 0, deep = 0;             // steps since; when the stick was free
    float before = 0, x = 0, most = 0, harm = 0;
    bool goes(uint32_t since) {
        if (since == 0) *this = {};
        look(since);
        if (in) {
            ++at;
            if (asks && ball() && ball()->is_inside_queen()) asks();
            if (energy() < before - 1) harm = before - energy(), ++hits;
            keeps_her_well(), before = energy();
            most = std::min(most, here().x);
            if (!deep && ball() && !ball()->m_is_led_in) deep = at, x = here().x;
            if (at % 20 == 0) save("inside_" + std::to_string(1000 + at));
            return true;
        }
        keeps_her_well(), before = energy();
        if (is_ball()) press({kLeft});
        else press(since % 10 < 5 ? std::vector{kBall} : kNone);
        in = ball() && ball()->is_inside_queen();
        if (in && takes_in) takes_in();
        if (in) check(!is_solid(), "she takes the ball in as it rolls up to her, and then nothing touches her");
        return false;
    }
};
[[maybe_unused]] Inside inside;

}  // namespace
