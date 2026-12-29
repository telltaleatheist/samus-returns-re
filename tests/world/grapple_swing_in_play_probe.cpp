// The game itself, without a window: Samus swings from two points in the third level of Area 3 with presses of buttons alone. The beam brings her below the first in a swing that dies down; the stick sideways swings her, to both sides and as high
// as she may; up and down bring her nearer to the point and further from it. With the jump button she flies off, takes hold of the second point in the air, swings on, and lets go of the button to land behind the pool. At last she becomes the ball in the air after a swing, and stands up with her beam of before.
// With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "used_in_play.h"

#include "game/sound/game_sounds.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/grapple_beam.h"
#include "game/world/grapple_point.h"
#include "game/world/gun_component.h"
#include "game/world/samus_movement.h"

namespace {
bool is_in(const char* level) { return std::string(level) == g_game->m_scenario.c_str() && !g_game->m_scenario_is_loading; }
void press(const char* control, bool down) {
    const size_t which = size_t(std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& each) { return std::string(control) == each.name; }) - kControls.begin());
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[which][0]), down);
    SDL_UpdateJoysticks();
}
CSamusMovement& own() { return *static_cast<CSamusMovement*>(who().way(Way::kMovement)); }
const SamusGrapple& its() { return own().m_grapple; }
bool plays(const char* action) { return plays_action(who(), action); }
CSamusGunComponent& gun() { return *dynamic_cast<CSamusGunComponent*>(who().way(Way::kGun)); }
CGrappleBeamComponent& beam() { return *static_cast<CGrappleBeamGun*>(gun().gun_of(StringId("grapplebeam")))->beam(); }
const GrappleSwing& swing() { return its().m_swing; }
bool heard() {                                       // one of the few that it is each time drawn from
    for (int i = 1; i < 6; ++i)
        if (sounds_heard_of(StringId(("weapons/grapple_swing_0" + std::to_string(i) + ".wav").c_str()))) return true;
    return false;
}
bool is_there() { return own().swings_by_grapple() && swing().m_state == GrappleSwing::State::kThere; }

constexpr const char *kLevel = "s036_area3c", *kFirst = "LE_GrappleSwing_013", *kSecond = "LE_GrappleSwing_014";
Vector3 from(const char* point) {                    // the way from it to her
    const Vector3 at = one_called(point)->place.place(), here = who().place.place();
    return {here.x - at.x, here.y - at.y, 0};
}
void aim_at(const char* point) {
    const Vector3 her = from(point);
    const float x = -her.x, y = -her.y - 110, far = std::hypot(x, y);   // out of her gun, not from her feet
    push(x / far, y / far);
}

bool comes(uint32_t since) {
    if (!since) g_game->ask_for_scenario(String("c10_samus"), String(kLevel), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
    if (since < 130 || !is_in(kLevel)) return false;
    for (const char* const each : {kFirst, kSecond}) {
        const CEntity* const it = one_called(each);
        const auto* const point = it ? grapple_point_of(*it) : nullptr;
        check(point && point->kind() == GrappleKind::kSwing, "there is a point to swing from");
    }
    static_cast<CInventoryComponent*>(who().way(Way::kInventory))->set(StringId("ITEM_WEAPON_GRAPPLE_BEAM"), 1);
    static_cast<CInventoryComponent*>(who().way(Way::kInventory))->set(StringId("ITEM_MORPH_BALL"), 1);
    return true;
}
bool aims(uint32_t since) {
    if (since == 0 || since == 50) put({7760, 2850, 0}, 1);   // again, as the floor there is only loaded once she is near
    if (since < 100) return false;
    if (since == 100) press("l", true);
    if (since > 101) aim_at(kFirst);
    if (since < 140) return false;
    save("aims");
    check(gun().in_use()->m_name == StringId("grapplebeam"), "she aims at it with the beam in her hand");
    press("y", true);
    return true;
}
bool arrives(uint32_t since) {
    static uint32_t there = 0;
    static bool swung = false, by_then = true;
    static float right = 0, left = 0;
    if (since < 10) return aim_at(kFirst), false;
    press("l", false), push(0, 0);
    if (since > 400) return check(false, "she never comes to rest"), true;
    if (own().swings_by_grapple()) by_then = by_then && beam().holds() && own().in_air;
    if (!is_there()) return false;
    if (!there) there = since, check(since < 60, "the beam draws her below it"), swung = swing().m_swings;
    if (since == there + 6) save("arrives");
    right = std::max(right, from(kFirst).x), left = std::min(left, from(kFirst).x);
    if (since < there + 240) return false;
    check(swung && by_then && right > 100 && left < -50, "she comes there in a swing, which goes past the point and back");
    check(!swing().m_swings && std::abs(from(kFirst).x) < 10 && std::abs(own().speed.x) < 30, "without the stick it dies down, and she hangs below the point");
    save("hangs");
    return true;
}
bool swings(uint32_t since) {
    static float right, left, fastest, highest;
    static bool turned, held, sounds;
    if (!since) right = left = fastest = highest = 0, turned = sounds = false, held = true;
    const float to = since < 60 ? -1.0f : since < 130 ? 1.0f : -1.0f;
    push(to, 0);
    const float x = from(kFirst).x, length = CTunableSamusGrappleMovementState::s_tunable.swing_long_distance;
    right = std::max(right, x), left = std::min(left, x), fastest = std::max(fastest, std::abs(own().speed.x));
    highest = std::max(highest, from(kFirst).y + length), turned = turned || who().place.angles().y < -1;
    sounds = sounds || heard();
    held = held && std::abs(std::hypot(x, from(kFirst).y) - length) < 25;
    if (since == 20) save("swings_left");
    if (since == 78) save("swings_right");
    if (since < 220) return false;
    std::printf("  right %.0f left %.0f fastest %.0f highest %.0f\n", right, left, fastest, highest);
    check(right > 150 && left < -150, "the stick swings her to both sides");
    check(fastest > 400 && fastest < 1500 && highest < 150, "neither faster nor higher than she may");
    check(turned && held, "she turns to where the stick goes, and stays as far from the point as the long way is");
    check(sounds, "the swing is heard");
    return true;
}
bool shortens(uint32_t since) {
    static bool near = false;
    const auto& says = CTunableSamusGrappleMovementState::s_tunable;
    const float far = std::hypot(from(kFirst).x, from(kFirst).y);
    if (since < 200) return push(0, 0), false;
    if (since < 240) push(0, 1);
    else if (since < 270) push(0, 0);
    else push(0, since < 310 ? -1.0f : 0.0f);
    if (since == 260) near = swing().m_length == SwingLength::kShort && std::abs(far - says.swing_short_distance) < 10, save("short");
    if (since < 340) return false;
    check(near, "the stick up brings her nearer to the point");
    check(swing().m_length == SwingLength::kLong && std::abs(far - says.swing_long_distance) < 10, "and down as far as before");
    return true;
}
bool jumps(uint32_t since) {
    static uint32_t off = 0;
    static float x = 0, y = 0;
    const auto& says = CTunableSamusGrappleMovementState::s_tunable;
    if (since > 300) return check(false, "she never gets off"), true;
    if (!off) push(1, 0);
    if (!off && since > 6 && from(kFirst).x > 100 && own().speed.x > 100) off = since, press("b", true);
    if (!off) return false;
    if (since < off + 40 && x == 0 && !own().swings_by_grapple()) {
        x = own().speed.x, y = own().speed.y;
        std::printf("  off at %.0f %.0f, %.0f\n", x, y, says.swing_exit_impulse_min_velocity_y);
        check(x >= says.swing_exit_impulse_min_speed_x && x <= says.swing_exit_impulse_max_speed_x && y > says.swing_exit_impulse_min_velocity_y - 200, "the jump button lets her off in a jump, as fast as it has to be");
        check(plays("spinjumpinit"), "she spins");
    }
    if (x == 0) return false;
    press("b", false), press("y", false);
    if (since == off + 8) save("off");
    return since > off + 9;
}
bool goes_on(uint32_t since) {                       // she takes hold of the next in the air
    if (since == 0) press("l", true);
    if (since < 30 && !own().swings_by_grapple()) aim_at(kSecond);
    if (since == 6) press("y", true);
    if (since > 200) return check(false, "she never comes to the second point"), true;
    if (!own().swings_by_grapple()) return false;
    press("l", false), push(1, 0);
    if (!is_there()) return false;
    save("second");
    check(its().m_point.get() == grapple_point_of(*one_called(kSecond)), "the beam takes hold of the second point in the air, and she swings on");
    return true;
}
bool lets_go(uint32_t since) {
    static uint32_t off = 0;
    push(1, 0);
    if (since > 400) return check(false, "she never lands behind it"), true;
    if (!off && from(kSecond).x > 140) off = since, press("y", false);
    if (off && since == off + 4) save("over");
    if (!off || since < off + 10 || own().in_air || !beam().rests()) return false;
    push(0, 0);
    std::printf("  lands at %.0f %.0f\n", from(kSecond).x, from(kSecond).y);
    check(from(kSecond).x > 350 && from(kSecond).y > -600, "with the button let go she jumps too, and lands behind the pool");
    check(own().m_moves_as == MovesAs::kUsual && !its().m_point.get() && beam().rests() && !gun().m_is_locked, "all is as before");
    save("lands");
    return true;
}
bool becomes_ball(uint32_t since) {                  // from the first point again, and into the ball before she lands
    static uint32_t off = 0, ball = 0;
    static StringId before;
    const auto is_ball = [] { return game_entities().m_player.get() != game_entities().m_first_player.get(); };
    if (since == 0) before = gun().m_gun->m_name;
    if (since == 0 || since == 50) put({7760, 2850, 0}, 1);
    if (since < 100) return false;
    if (since > 500) return check(false, "she never becomes the ball and stands up again"), true;
    if (since == 100) press("l", true);
    if (since > 101 && !off && !own().swings_by_grapple()) aim_at(kFirst);
    if (since == 140) press("y", true);
    if (!off && since > 140 && own().swings_by_grapple()) press("l", false), push(1, 0);
    if (!off && since > 140 && is_there() && from(kFirst).x > 60) off = since, press("y", false);
    if (!off) return false;
    if (!ball && is_ball()) {
        ball = since;
        check(before != StringId("grapplebeam") && static_cast<CGunComponent*>(game_entities().m_first_player.get()->way(Way::kGun))->m_gun->m_name == before, "she becomes the ball in the air after a swing, and her beam of before is back");
    }
    if (!ball) return push(0, since > off + 6 && (since - off) % 4 < 2 ? -1.0f : 0.0f), false;
    if (since < ball + 60) return push(0, 0), false;
    push(0, is_ball() && (since - ball) % 10 < 3 ? 1.0f : 0.0f);
    if (is_ball() || since < ball + 90) return false;
    save("stands");
    check(gun().in_use()->m_name == before, "she stands up with that one in her hand");
    return true;
}
const std::vector<Part> kParts = {{kLevel, 900, comes}, {"she aims", 200, aims}, {"she arrives", 500, arrives}, {"the stick sideways", 300, swings}, {"the stick up and down", 400, shortens},
                                  {"the jump button", 400, jumps}, {"the second point", 300, goes_on}, {"the button let go", 500, lets_go},
                                  {"the ball", 600, becomes_ball}};
const std::vector<Part>& parts() { return kParts; }
void each_step() {                                   // what grows and lives there doesn't matter
    if (g_game && game_entities().m_player.get() && !g_game->m_scenario_is_loading) life().m_life = 99;
}
}  // namespace

int main() { return play("grapple-swing-in-play", 4600, 20); }
