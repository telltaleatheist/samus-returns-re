// The game itself, without a window: the two points of Areas 2 and 2b that Samus hangs from. She aims at one with the Grapple Beam in her hand and fires, is drawn to it through the air and hangs beside it for as long as the
// button is held. The jump button lets her off it, but her action allows no jump there: she falls, as she does with the button let go.
// With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "used_in_play.h"

#include "game/menus/ingame_menu.h"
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
float far_from(const Vector3& there) {
    const Vector3 here = who().place.place();
    return std::hypot(here.x - there.x, here.y - there.y);
}

// One of the two: where it is, and where she stands before it.
struct Place { const char *level, *point, *picture; Vector3 from; float side; };
bool is_told() {                                     // of an item: there is one below the point of Area 2
    const auto* const menu = static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get());
    return menu && menu->m_message.m_is_open;
}
constexpr Place kFirst{"s020_area2", "LE_Grapple_Hang", "area2", {-14990, -2440, 0}, -1}, kSecond{"s025_area2b", "LE_Grapple_Hang_001", "area2b", {-4850, -3140, 0}, 1};
void picture(const Place& of, const char* what) { save((std::string(of.picture) + "_" + what).c_str()); }

void aim_at(const Place& of) {
    const Vector3 at = one_called(of.point)->place.place(), here = who().place.place();
    const float x = at.x - here.x, y = at.y - here.y, far = std::hypot(x, y);
    push(x / far, y / far);
}

bool comes(const Place& of, uint32_t since) {
    if (!since) g_game->ask_for_scenario(String("c10_samus"), String(of.level), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
    if (since < 130 || !is_in(of.level)) return false;
    const CEntity* const it = one_called(of.point);
    const auto* const point = it ? grapple_point_of(*it) : nullptr;
    check(point && point->kind() == GrappleKind::kHang, "there is a point to hang from");
    static_cast<CInventoryComponent*>(who().way(Way::kInventory))->set(StringId("ITEM_WEAPON_GRAPPLE_BEAM"), 1);
    return true;
}
bool aims(const Place& of, uint32_t since) {
    if (since == 0 || since == 50) put(of.from, of.side);   // again, as the floor there is only loaded once she is near
    if (since < 100) return false;
    if (since == 100) press("l", true);
    if (since > 101) aim_at(of);
    if (since < 140) return false;
    picture(of, "aims");
    check(gun().in_use()->m_name == StringId("grapplebeam"), "she aims at it with the beam in her hand");
    press("y", true);
    return true;
}
bool is_drawn(const Place& of, uint32_t since) {
    static uint32_t begun = 0;
    static float before = 0;
    static bool nearer = true, right = true, seen = false;
    aim_at(of);
    if (since > 150) return check(false, "she never comes there"), true;
    if (its().m_hang == GrappleHang::kGoes) {
        if (!begun) begun = since, before = 1e9f, nearer = right = true, seen = false;
        nearer = nearer && far_from(its().m_hangs_at) <= before + 1, before = far_from(its().m_hangs_at);
        right = right && gun().m_is_locked && beam().holds() && !own().m_hittable;
        if (!seen && since > begun + 3) seen = true, picture(of, "drawn");
    }
    if (its().m_hang != GrappleHang::kThere) return false;
    check(begun && since - begun < 90 && nearer, "the beam draws her there, nearer from step to step");
    check(right, "on the way nothing hurts her and no gun changes");
    begun = 0;
    return true;
}
bool hangs(const Place& of, uint32_t since) {
    if (since < 60) return aim_at(of), false;
    picture(of, "hangs");
    check(its().m_hang == GrappleHang::kThere && far_from(its().m_hangs_at) < 1 && plays("grapplehang") && beam().holds(), "she hangs there as long as the button is held");
    push(0, 0);
    return true;
}
bool leaves(const Place& of, uint32_t since, bool jumps) {
    static float highest = 0;
    const float over = who().place.place().y - one_called(of.point)->place.place().y;
    if (!since) highest = over, press(jumps ? "b" : "y", jumps);
    highest = std::max(highest, over);
    if (since == 6) picture(of, jumps ? "off_by_jump" : "falls");
    if (since < 12) return false;
    const bool free = own().m_moves_as == MovesAs::kUsual && !its().m_point.get() && beam().rests() && !gun().m_is_locked;
    check(free && highest < 1 && over < -100 && own().in_air, jumps ? "the jump button lets her off it, and she falls without a jump" : "with the button let go she falls");
    press("b", false), press("y", false), press("l", false);
    return true;
}
bool lands(uint32_t since) {
    if (since < 120 || is_told()) return press("a", since % 40 < 5 && is_told()), false;
    return press("a", false), true;
}
#define AT(place) \
    {place.level, 900, [](uint32_t since) { return comes(place, since); }}, {"she aims", 200, [](uint32_t since) { return aims(place, since); }}, \
    {"she is drawn", 200, [](uint32_t since) { return is_drawn(place, since); }}, {"she hangs", 100, [](uint32_t since) { return hangs(place, since); }}, \
    {"the jump button", 100, [](uint32_t since) { return leaves(place, since, true); }}, {"she lands", 900, lands}, {"she aims again", 200, [](uint32_t since) { return aims(place, since); }}, \
    {"she is drawn again", 200, [](uint32_t since) { return is_drawn(place, since); }}, {"she hangs again", 100, [](uint32_t since) { return hangs(place, since); }}, \
    {"the button let go", 100, [](uint32_t since) { return leaves(place, since, false); }}, {"she lands again", 900, lands}

const std::vector<Part> kParts = {AT(kFirst), AT(kSecond)};
const std::vector<Part>& parts() { return kParts; }
void each_step() {                                   // what grows and lives there doesn't matter
    if (g_game && game_entities().m_player.get() && !g_game->m_scenario_is_loading) life().m_life = 99;
}
}  // namespace

int main() { return play("grapple-hang-in-play", 6000, 23); }
