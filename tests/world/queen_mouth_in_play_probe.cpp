// The game itself, without a window, with the mouth of the Queen of Area 10: a bite that is struck back leaves it open, the Grapple Beam holds it, a long pull stuns her, and the ball rolls in, is hurt in there and is spat out once its time is
// over. All with the keys; only that she staggers, after which she bites, is asked for. The argument is what the random numbers begin with, and moves where Samus stands. A second one: tests/world/ball_in_queen.py asks.
#include "queen_in_mouth.h"

#include "game/world/queen_inside.h"

namespace {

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
    check(beam_for_lock, "as the bite is struck back Samus has the Grapple Beam in hand");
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

// The same for a wave of energy that leaves the ball as its action goes on, one after the other: how it stood, and stands after a step of its own.
void answers_wave() {
    static CEntity entity;
    static CEnergyWaveQueenMovement wave;
    static CCharClassProjectileMovement settings;
    if (wave.entity != &entity) wave.entity = &entity, wave.settings = &settings, wave.m_leaves_ball = false;
    if (!wave.m_leaves_ball) wave.renew(), wave.origin = here();
    const uint32_t delta = std::bit_cast<uint32_t>(g_clock->m_delta);
    const auto say = [](std::initializer_list<float> all) {
        for (const float each : all) std::printf(" %x", std::bit_cast<uint32_t>(each));
    };
    Vector3 to = wave.origin;
    const CAnimationComponent& plays = *animation_of(her());
    const Action* const action = plays.action_in("FullBody");
    std::printf("wave"), say({here().x, here().y, here().z, plays.seconds_in("FullBody"), wave.origin.x, wave.origin.y, wave.origin.z, wave.m_ahead, action->seconds}), std::printf(" %x", delta);
    wave.go_on(g_clock->m_delta, to);
    say({to.x, to.y, to.z, wave.m_velocity.x, wave.m_velocity.y, wave.m_velocity.z, wave.m_ahead}), std::printf(" %d\n", wave.m_leaves_ball);
    std::fflush(stdout);
    wave.origin = to;
    char what[8];
    for (uint32_t at = 0; std::scanf("%7s", what) == 1 && what[0] != 'g';) {
        if (std::scanf("%x", &at) != 1) return;
        Matrix its = scale_matrix(1, 1, 1);
        plays.joint_in(std::bit_cast<float>(at), action, StringId("DC_RootMotion"), &its);
        std::printf("joint"), say({its.rows[0][3], its.rows[1][3], its.rows[2][3]}), std::puts("");
        std::fflush(stdout);
    }
}

Stood stood{};
void looks() {
    static int times = 0;
    if (++times == 2) ball()->m_comes_down = -20;    // as if it had been higher up
    stood.look();
}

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
    static bool rolls = false, to_left = false;
    if (since == 0) rolls = false, to_left = here().x > 1200;   // she may stand at the wall by now
    press(!is_ball() ? (since % 10 < 5 ? std::vector{kBall} : kNone) : std::vector{to_left ? kLeft : kRight});
    rolls |= is_ball() && std::fabs(movement().speed.x) > 100;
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
    if (count > 2) takes_in = looks, asks = [] { answers(stood), answers_wave(); };
    void(&alpha), void(&fight_is_on), void(&strike);  // of the first Metroid's
    return play(9000, 23);
}
