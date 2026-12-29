#include "game/menus/touch_in_play.h"

#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/menu_manager.h"
#include "game/world/ball_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/gun_component.h"
#include "game/world/input_component.h"
#include "game/world/samus_movement.h"

namespace msr::game {
namespace {

// The original's panels are locked while a message is there (+0x24C2).
const CIngameMenu* menu_of_play_if_free() {
    const auto* const menu = g_game ? static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get()) : nullptr;
    return menu && menu->m_state == CIngameMenu::kPlay && !menu->m_message.m_is_open ? menu : nullptr;
}

}  // namespace

void touch_map() {
    if (!menu_of_play_if_free() || cutscene_is_playing()) return;
    CEntity* const plays = game_entities().m_player.get();
    if (!plays || !plays->on || !plays->in_play()) return;
    const auto* const input = dynamic_cast<const CInputComponent*>(plays->way(Way::kInput));
    if (!input || input->is_input_ignored()) return;
    CComponent* const movement = plays->way(Way::kPlayerMovement);
    if (auto* const hers = dynamic_cast<CSamusMovement*>(movement)) {
        if (hers->enabled()) hers->asks_for_ball = true;
    } else if (auto* const balls = dynamic_cast<CMorphBallMovement*>(movement)) {
        if (balls->enabled() && balls->moves_as != BallWay::kHolds) balls->asks_for_samus = StandsUp::kUpright;
    }
}

void touch_weapon(WeaponButton button) {
    const CIngameMenu* const menu = menu_of_play_if_free();
    if (!menu || menu->m_is_changing || g_menus->m_pauses_game_too) return;
    const CEntity* const samus = game_entities().m_first_player.get();
    auto* const guns = samus ? dynamic_cast<CGunComponent*>(samus->way(Way::kGun)) : nullptr;
    if (!guns || guns->m_is_locked) return;
    const size_t which = static_cast<size_t>(button);
    if (!guns->uses_second()) {
        if (which < guns->m_groups.size() && !guns->m_groups[which].empty()) guns->select(guns->m_groups[which][0]->m_name);
    } else if (button != WeaponButton::kGrappleBeam && which < guns->m_seconds.size()) {
        guns->select_second(guns->m_seconds[which]->m_name);
    }
}

}  // namespace msr::game
