// The game itself, without a window, with the mouth of the Queen of Area 10: a bite that is struck back leaves it open, the Grapple Beam holds it, a long pull stuns her, and the ball rolls in, is hurt in there and is spat out once its time is
// over. All with the keys; only that she staggers, after which she bites, is asked for. The argument is what the random numbers begin with, and moves where Samus stands. A second one: tests/world/ball_in_queen.py asks.
#include "queen_in_play.h"

#include "game/camera/camera_presets.h"
#include "game/camera/queen_camera.h"
#include "game/engine/game_clock.h"
#include "game/graphics/animation_nodes.h"
#include "game/world/ability_component.h"
#include "game/world/aim_component.h"

namespace {

bool is_usual() { return !queen().ai->is_grappled(); }
bool her_camera() { return dynamic_cast<const CQueenGrappleCameraCtrl*>(game_camera(game_entities())->first()); }
Vector3 mouth() {
    const Collider& its = *dynamic_cast<CCollisionComponent*>(queen().own->way(Way::kCollision))->find(StringId("mouth"));
    return {its.m_place.rows[0][3], its.m_place.rows[1][3], 0};
}
std::vector<SDL_Scancode> aims() {
    bool in_line = false;
    return aims_at(mouth(), &in_line);
}
bool in_air() { return movement().in_air; }
bool takes_hold() { return dynamic_cast<CAimComponent*>(her().way(Way::kAim))->m_takes_hold; }
void presses(std::vector<SDL_Scancode> keys, std::initializer_list<SDL_Scancode> more) { keys.insert(keys.end(), more), press(keys); }
float standing() { return 280 + shifted(); }
bool is_solid() { return dynamic_cast<CCollisionComponent*>(queen().own->way(Way::kCollision))->is_enabled; }

// What she did, each once.
std::vector<std::string> did;
void look(uint32_t since) {
    if (since == 0) did.clear();
    if (const std::string now = plays(*queen().own); did.empty() || did.back() != now) did.push_back(now);
}
bool did_all(const std::vector<std::string>& in_order) {
    size_t next = 0;
    for (const std::string& each : did)
        if (next < in_order.size() && each == in_order[next]) ++next;
    if (next < in_order.size()) std::printf("  she never comes to %s\n", in_order[next].c_str());
    return next == in_order.size();
}

bool rests(uint32_t since) {
    static bool offered = false;
    const Queen it = queen();
    if (since == 0) no_attacks(it), offered = false, abilities_of(her())->unlock_ability("ScanningPulse", true), abilities_of(her())->unlock_ability("EnergyShield", true), static_cast<CInventoryComponent*>(her().way(Way::kInventory))->set(StringId("ITEM_WEAPON_GRAPPLE_BEAM"), 1), stands_at(her(), standing(), 11330);
    keeps_her_well(), press(aims());
    offered |= takes_hold();
    if (since < 90) return false;
    check(!offered && is_usual(), "at rest her mouth is nothing for the Grapple Beam");
    return true;
}
// Samus walks to where the bite comes; the Queen staggers, bites, and is struck back.
bool opens(uint32_t since) {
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
    return plays(it, "attacksynchrofailloop");
}
bool grabs(uint32_t since) {
    (takes_hold() || queen().ai->is_in_pull()) && since % 20 > 4 ? presses(aims(), {kFires}) : press(aims());
    return queen().ai->is_in_pull();
}

uint32_t stage_of_pull = 0;                          // steps since it began
bool lets_go(uint32_t since) {
    static bool held = false, saw = false;
    if (since == 0) held = saw = false, look(0);
    look(1), keeps_her_well();
    if (!held) {
        held = grabs(since), stage_of_pull = 0;
        return false;
    }
    ++stage_of_pull;
    if (stage_of_pull == 20) save("held"), saw = her_camera() && plays(*queen().own) == "yankinit";
    stage_of_pull < 20 ? presses(aims(), {kFires}) : press(aims());
    if (stage_of_pull < 40) return false;
    check(saw, "the beam holds her, and a camera of its own shows it");
    check(is_usual() && !her_camera() && did_all({"attacksynchrofailloop", "yankinit", "yankrecover"}), "let go at once she stays as she was");
    return true;
}
bool breaks_free(uint32_t since) {                   // for Samus only holds on
    static bool held = false;
    if (since == 0) held = false, look(0);
    look(1), keeps_her_well();
    if (!held) {
        held = grabs(since), stage_of_pull = 0;
        return false;
    }
    if (++stage_of_pull; !is_usual()) return presses(aims(), {kFires}), false;
    press(kNone), save("breaks");
    check(did_all({"yankinit", "yank", "yankbreak"}) && std::abs(int(stage_of_pull) - 153) < 4 && !her_camera(), "held without a pull she breaks free after five seconds");
    return true;
}
bool breaks_off(uint32_t since) {                    // for Samus pulls and then doesn't
    static bool held = false;
    static uint32_t pulls = 0;
    if (since == 0) held = false, look(0), pulls = 0;
    look(1), keeps_her_well();
    if (!held) {
        held = grabs(since), stage_of_pull = 0;
        return false;
    }
    const Queen it = queen();
    if (++stage_of_pull; !is_usual()) {
        pulls += it.ai->m_drags;
        return presses(it.ai->m_dragged_for < 0.25f ? std::vector{kFreely, kRight} : aims(), {kFires}), false;
    }
    press(kNone);
    check(did_all({"yankinit", "yankdrag", "yankbreak"}) && !her_camera() && pulls < 25, "a pull that stops too soon frees her");
    return true;
}
bool pulls(uint32_t since) {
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

bool lies_there(uint32_t since) {
    press(kNone), keeps_her_well(), look(since);
    static uint32_t end = 0;
    if (since == 0) end = 0;
    if (queen().ai->is_stunned()) return false;
    if (!end) end = since;
    if (since < end + 5) return false;
    std::printf("  over after %u steps, her camera %d\n", end, her_camera());
    check(std::abs(int(end) - 180) < 4 && did_all({"stuninit", "stun", "stunend"}) && !her_camera(), "left alone she is stunned for six seconds");
    return true;
}
const CAbilityComponent& abilities() { return *abilities_of(her()); }
bool may_scan() {
    const CAbility* const its = abilities().ability(StringId("ScanningPulse"));
    return its && its->m_is_available;
}

// For tests/world/ball_in_queen.py: how the ball stood before this step of the game and how it does now, all as bits. Then the test may ask how the ball's action moves it from a time on for so long, until it says "go".
bool is_asked = false;
struct Stood {
    Vector3 at;
    bool was_in, is_led_in;
    float comes_down, seconds;
    void look() {
        at = here(), was_in = ball()->m_was_in, is_led_in = ball()->m_is_led_in, comes_down = ball()->m_comes_down, seconds = animation_of(her())->seconds_in("FullBody");
    }
    void say() const {
        for (const float each : {at.x, at.y, at.z, comes_down, seconds}) std::printf(" %x", std::bit_cast<uint32_t>(each));
        std::printf(" %d %d", was_in, is_led_in);
    }
};
void answers(Stood& before) {
    std::printf("inside");
    before.say(), before.look(), before.say();
    std::printf(" %x %x %x\n", std::bit_cast<uint32_t>(ball()->m_way.x), std::bit_cast<uint32_t>(animation_of(her())->action_in("FullBody")->seconds), std::bit_cast<uint32_t>(g_clock->m_delta));
    std::fflush(stdout);
    char what[8];
    for (uint32_t from = 0, seconds = 0; std::scanf("%7s", what) == 1 && what[0] != 'g';) {
        if (std::scanf("%x %x", &from, &seconds) != 2) return;
        const Matrix moves = animation_of(her())->motion_from(std::bit_cast<float>(from), std::bit_cast<float>(seconds), false, false, 2);
        std::printf("moves %x %x %x\n", std::bit_cast<uint32_t>(moves.rows[0][3]), std::bit_cast<uint32_t>(moves.rows[1][3]), std::bit_cast<uint32_t>(moves.rows[2][3]));
        std::fflush(stdout);
    }
}

// The ball goes in, and once it is as deep as it is led, `then` says what it is held to.
struct Inside {
    bool in = false;
    uint32_t at = 0, hits = 0, deep = 0;             // steps since; when the stick was free
    float before = 0, x = 0, most = 0, harm = 0;
    Stood stood{};
    bool goes(uint32_t since) {
        if (since == 0) *this = {};
        look(since);
        if (in) {
            ++at;
            if (is_asked && ball() && ball()->is_inside_queen()) answers(stood);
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
        static int times = 0;
        if (in && is_asked && ++times == 2) ball()->m_comes_down = -20;   // as if it had been higher up
        if (in) stood.look();
        if (in) check(!is_solid(), "she takes the ball in as it rolls up to her, and then nothing touches her");
        return false;
    }
};
Inside inside;

// The stick takes it deeper and back, but not to the mouth.
bool rolls_about(uint32_t since) {
    static bool armor = false, thrown = false;
    static uint32_t shaken = 0;
    static float back = 0;
    if (since == 0) armor = thrown = false, back = 0, shaken = 0;
    if (!inside.goes(since)) return false;
    if (inside.at == 30) armor = abilities().m_chosen && abilities().m_chosen->m_kind->m_name == StringId("EnergyShield") && !may_scan();
    press(inside.at < 40 ? std::vector{kRight} : inside.at < 100 ? std::vector{kLeft} : inside.at < 200 ? std::vector{kRight} : inside.at % 10 < 5 ? std::vector{kUp, kJumps} : std::vector{kFires});
    if (inside.at == 199) back = here().x;
    thrown |= !is_ball();
    if (!shaken && camera_is_shaken(StringId("QUEEN_INSIDE_MAX_TIME"))) shaken = inside.at;
    if (inside.at < 260) return false;
    std::printf("  led for %u steps to %.0f, at most to %.0f, back to %.0f, %u hits of %.1f\n", inside.deep, double(inside.x), double(inside.most), double(back), inside.hits, double(inside.harm));
    check(inside.deep > 60 && inside.x < queen().ai->entity->place.place().x, "her throat takes it deep in, whatever the stick says");
    check(inside.most < inside.x - 200 && std::fabs(back - inside.x) < 60, "from there the stick takes it deeper and back, but not out");
    check(inside.hits == inside.at / 16 && inside.harm > 0, "it is hurt in there, every half second");
    check(std::abs(int(shaken) - 231) < 4, "2.3 seconds before she spits it out all shakes");
    check(armor && !thrown, "of the abilities only the Lightning Armor is there meanwhile, and Samus can't get up");
    return true;
}
bool is_spat_out(uint32_t since) {
    static bool scene = false;
    static uint32_t began = 0, over = 0;
    if (since == 0) scene = false, over = 0;
    if (!scene) {
        inside.goes(since + 1), press({kLeft});
        if (inside.at > 200 && inside.at % 40 == 0) save("deep_" + std::to_string(1000 + inside.at));
        if (!g_cutscenes.plays()) return false;
        scene = true, began = since;
        std::printf("  spat out after %u steps\n", inside.at);
        check(std::abs(int(inside.at) - 300) < 6, "after ten seconds she spits it out");
        return false;
    }
    press(kNone), keeps_her_well();
    if ((since - began) % 15 == 0) save("spit_" + std::to_string(1000 + since - began));
    if (g_cutscenes.plays()) return false;
    if (!over) over = since;
    press({kRight});
    if (since < over + 40) return false;
    tells("after the scene");
    check(is_ball() && !ball()->is_inside_queen() && !is_ignored() && here().x > 0, "after the scene the ball is before her, and rolls on");
    check(is_solid() && may_scan() && is_usual() && !queen().ai->m_inside.get()->on && !her_camera() && is_at(queen(), 0), "and she is as before");
    return true;
}
bool dies_inside(uint32_t since) {
    static uint32_t weak = 0, died = 0;
    if (since == 0) weak = died = 0;
    if (!weak) {
        if (inside.goes(since) && inside.at == 20) life_of(her())->set_life(1, false), weak = since;
        return false;
    }
    press(kNone);
    if (!died) {
        if (!life_of(her())->is_dead()) return false;
        died = since;
        save("dead"), tells("dead");
        check(!is_ball() && since < weak + 20 && !queen().ai->is_stunned(), "Samus can die in there, and then she is let go");
    }
    if (menu().m_state == CIngameMenu::kAfterDeath && !menu().m_is_changing) {
        WidgetEvent yes;
        menu().on_activated(yes);
    }
    if (since < died + 200 || life_of(her())->is_dead()) return false;
    tells("again");
    return true;
}
bool is_new(uint32_t since) {
    static bool rolls = false;
    if (since == 0) rolls = false;
    press(!is_ball() ? (since % 10 < 5 ? std::vector{kBall} : kNone) : std::vector{kRight});
    rolls |= is_ball() && movement().speed.x > 100;
    if (since < 60) return false;
    check(rolls && is_solid() && is_usual() && !queen().ai->m_inside.get()->on && !her_camera() && may_scan() && !is_ignored(), "after that the fight begins anew, with nothing left of it");
    return true;
}

#define FALLS_IN \
    {"falls in", 400, [](uint32_t) { return press(here().x < 852 && here().y > 12000 ? std::vector{kRight} : kNone), g_cutscenes.plays(); }}, \
    {"the scene", 1200, [](uint32_t) { return press(kNone), !g_cutscenes.plays(); }}
#define RESTS {"she rests", 900, goes_back}
#define OPENS {"struck back", 600, opens}
const Part kParts[] = {
    FALLS_IN,
    RESTS, {"aimed at", 200, rests},
    OPENS, {"let go", 200, lets_go},
    RESTS, OPENS, {"held", 400, breaks_free},
    RESTS, OPENS, {"pulled too short", 300, breaks_off},
    RESTS, OPENS, {"pulled", 300, pulls}, {"left alone", 300, lies_there},
    RESTS, OPENS, {"pulled again", 300, pulls}, {"in there", 600, rolls_about}, {"spat out", 600, is_spat_out},
    RESTS, OPENS, {"and once more", 300, pulls}, {"dies in there", 1500, dies_inside},
    FALLS_IN, RESTS, {"anew", 100, is_new},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    is_asked = count > 2;
    void(&alpha), void(&fight_is_on), void(&strike);  // of the first Metroid's
    return play(9000, 22);
}
