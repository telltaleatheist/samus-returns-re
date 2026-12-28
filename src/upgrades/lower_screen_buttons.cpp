#include "upgrades/lower_screen_buttons.h"

#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/touch_in_play.h"
#include "game/world/entity_lists.h"
#include "game/world/gun_component.h"
#include "game/world/input_component.h"

namespace msr {
namespace {

using namespace game;

constexpr size_t kSuperMissiles = 1;   // of her secondary guns

bool is_played() {
    const auto* const menu = g_game ? static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get()) : nullptr;
    return menu && menu->m_state == CIngameMenu::kPlay && !menu->m_is_changing;
}

CGunComponent* guns_of(const EntityHandle& whose) {
    const CEntity* const one = whose.get();
    return one ? dynamic_cast<CGunComponent*>(one->way(Way::kGun)) : nullptr;
}

// As if the console's button had done it: what she ignores of it at the moment stays ignored.
void give(uint64_t button, InputEvent event) {
    const CEntity* const plays = game_entities().m_player.get();
    if (auto* const input = plays ? dynamic_cast<CInputComponent*>(plays->way(Way::kInput)) : nullptr)
        input->m_listener.take({.m_input = button, .m_event = event, .m_time = g_clock->m_total, .m_value = 1});
}

}  // namespace

// Held, the button readies the Super Missiles as R does the missiles, and let go it leaves the missiles chosen, so that R is theirs alone. Those can only be chosen while they are readied,
// from the step after.
void LowerScreenButtons::step(const Now& now) {
    if (!is_played()) return;
    if (now.ball_pressed) touch_map();
    if (now.switch_beam_pressed) give(kInputR3, InputEvent::kPressed);
    if (now.grapple_pressed) touch_weapon(WeaponButton::kGrappleBeam);

    const CGunComponent* const guns = guns_of(game_entities().m_first_player);
    if (!guns) return;
    const bool plays = game_entities().m_player.get() == game_entities().m_first_player.get();
    const bool has_them = guns->m_seconds.size() > kSuperMissiles && guns->m_seconds[kSuperMissiles]->is_owned();
    if (plays && has_them && now.super_missiles_held) {
        give(kInputR, InputEvent::kHeld);
        if (guns->uses_second() && !super_missiles_chosen_) touch_weapon(WeaponButton::kIceBeam), super_missiles_chosen_ = true;
    } else if (super_missiles_chosen_ && guns->uses_second()) {
        touch_weapon(WeaponButton::kBeams), super_missiles_chosen_ = false;
    }
}

}  // namespace msr
