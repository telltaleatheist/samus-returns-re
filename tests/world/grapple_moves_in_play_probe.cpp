// The game itself, without a window: Samus moves a block with the Grapple Beam in Area 3, with presses of buttons alone. She drags it one tile, and it is seen to glide there; a second tile has no room; and after another level it is where she left it.
// With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "used_in_play.h"

#include "game/collision/collider.h"
#include "game/graphics/held_effect.h"
#include "game/menus/ingame_menu.h"
#include "game/world/collision_component.h"
#include "game/world/fx_component.h"
#include "game/world/grapple_beam.h"
#include "game/world/grapple_point.h"
#include "game/world/gun_component.h"
#include "game/world/interpolation_component.h"
#include "game/world/model_component.h"
#include "game/world/samus_movement.h"

namespace {
bool is_in(const char* level) { return std::string(level) == g_game->m_scenario.c_str() && !g_game->m_scenario_is_loading; }
void press(const char* control, bool down) {
    const size_t which = size_t(std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& each) { return std::string(control) == each.name; }) - kControls.begin());
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[which][0]), down);
    SDL_UpdateJoysticks();
}
CSamusMovement& own() { return *static_cast<CSamusMovement*>(who().way(Way::kMovement)); }
CSamusGunComponent& gun() { return *dynamic_cast<CSamusGunComponent*>(who().way(Way::kGun)); }
CGrappleBeamComponent& beam() { return *static_cast<CGrappleBeamGun*>(gun().gun_of(StringId("grapplebeam")))->beam(); }

constexpr const char *kLevel = "s030_area3", *kName = "LE_GrappleMov_003";
CEntity& block() { return *one_called(kName); }
float collider_from() {                              // where the one that she takes hold of begins
    Collider& its = *static_cast<CCollisionComponent*>(block().way(Way::kCollision))->find(StringId("CollisionHitLeft"));
    if (its.m_bounds_are_old) its.find_bounds();
    return its.m_bounds.least.x;
}
int32_t kept() {
    int32_t its = 0;
    g_game->m_board.get(section_of_level(), StringId((std::string("entity_") + kName + "_used").c_str()), &its);
    return its;
}
bool is_at(float x) { return block().place.place().x == x && collider_from() == x - 50; }

float seen() {                                       // where its model is
    return static_cast<CModelUpdaterComponent*>(block().way(Way::kModelUpdater))->drawn_model()->m_place.place().x;
}

bool goes_there(uint32_t since) {
    if (!since) g_game->ask_for_scenario(String("c10_samus"), String(kLevel), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
    if (since < 130 || !is_in(kLevel)) return false;
    static_cast<CInventoryComponent*>(who().way(Way::kInventory))->set(StringId("ITEM_WEAPON_GRAPPLE_BEAM"), 1);
    return true;
}
// She stands on the platform to the right of it, and drags for as long as it takes.
bool drags(uint32_t since) {
    if (since == 0 || since == 30) put({3780, 15600, 0}, -1);
    if (since < 60) return false;
    const uint32_t step = since - 60;
    if (step == 25) press("l", true);
    if (step == 60) press("y", true);
    if (step > 26 && step < 80) push(-1, 0);
    if (step >= 80) push(1, 0);
    if (step < 150) return false;
    press("l", false), press("y", false), push(0, 0);
    return true;
}
bool moves(uint32_t since) {
    static float before = 0;
    static uint32_t moved = 0;
    static bool dust = false, glides = true;
    static float last = 0;
    if (!since) before = block().place.place().x, check(before == 3250 && is_at(before) && kept() == 0, "a block is where the level has it");
    if (since == 118) save("aims");
    if (since == 135) check(beam().holds() && is_at(before), "the beam holds it, and it stays where it is"), save("holds");
    dust |= !moved && static_cast<CFXComponent*>(block().way(Way::kFX))->effect(StringId("dust"))->m_object.m_on;
    if (since == 155) save("drags");
    if (!moved && block().place.place().x != before) moved = since, last = before;
    if (moved && since < moved + 12) {
        const float now = seen();
        glides &= now > last && now < before + 100;
        last = now;
        if (since == moved + 2) save("glides");
    }
    if (!drags(since)) return false;
    check(moved && dust && is_at(before + 100), "she drags it one tile toward her, and what is touched of it goes along");
    check(glides && last > before + 99.9f, "it is seen to glide there");
    check(kept() == 1 && beam().rests() && own().m_moves_as == MovesAs::kUsual, "the save keeps it, and she is free again"), save("moved");
    return true;
}
bool stays(uint32_t since) {
    static bool dragged = false, finished = false;
    dragged |= since > 110 && own().m_grapple.m_stage == 1;
    finished |= dragged && own().m_grapple.m_has_finished;
    if (!drags(since)) return false;
    check(finished && is_at(3350) && std::abs(seen() - 3350) < 0.01f && kept() == 1, "a second time she drags it as long, but there is no room, and it stays");
    return true;
}
bool leaves(uint32_t since) {
    if (!since) g_game->ask_for_scenario(String("c10_samus"), String("s028_area2c"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
    return since > 130 && is_in("s028_area2c");
}
bool is_back(uint32_t since) {
    if (since == 0 || since == 30) put({3780, 15600, 0}, -1);    // nothing begins before she is near
    if (since == 90) save("back");
    if (since < 100) return false;
    check(is_at(3350) && grapple_point_of(block())->m_at_first.x == 3250, "after another level it is still where she left it");
    return true;
}
const std::vector<Part> kParts = {{kLevel, 900, goes_there}, {"she moves it", 300, moves}, {"no room", 300, stays}, {"another level", 900, leaves}, {"back", 900, goes_there}, {"where it was", 300, is_back}};
const std::vector<Part>& parts() { return kParts; }
void each_step() {                                   // what grows and lives there doesn't matter
    if (g_game && game_entities().m_player.get() && !g_game->m_scenario_is_loading) life().m_life = 99;
}
}  // namespace

int main() { return play("grapple-moves-in-play", 4000, 8); }
