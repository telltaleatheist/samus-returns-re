#include "game/world/ship_recharge_component.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/menus/ingame_menu.h"
#include "game/reflection/declare.h"
#include "game/sound/game_sounds.h"
#include "game/world/action_tags.h"
#include "game/world/audio_component.h"
#include "game/world/input_component.h"
#include "game/world/movement.h"
#include "game/world/script_component.h"
#include "game/world/sound_there.h"

namespace msr::game {

constinit CClass CCharClassShipRechargeComponent::s_class = a_class<CCharClassShipRechargeComponent, CCharClassUsableComponent>("CCharClassShipRechargeComponent");
constinit CClass CShipRechargeComponent::s_class = a_class<CShipRechargeComponent, CUsableComponent>("CShipRechargeComponent");

void CCharClassShipRechargeComponent::declare(Declare<CCharClassShipRechargeComponent>& d) {
    d.field<&CCharClassShipRechargeComponent::m_save_question>("m_sSaveUseQuestionID", "");
    d.field<&CCharClassShipRechargeComponent::m_save_success>("m_sSaveUseSuccessMessage", "");
}

// FIX (A): without such settings the original reads past their end.
const CCharClassShipRechargeComponent* CShipRechargeComponent::own() const {
    return settings && is_a(*settings, &CCharClassShipRechargeComponent::s_class) ? static_cast<const CCharClassShipRechargeComponent*>(settings) : nullptr;
}

String CShipRechargeComponent::question() const {
    if (!m_asked_to_save) return CUsableComponent::question();
    return own() ? own()->m_save_question : String();
}

String CShipRechargeComponent::success_text() const {
    if (!m_asked_to_save) return CUsableComponent::success_text();
    return own() ? own()->m_save_success : String();
}

void CShipRechargeComponent::ask_to_save() {
    if (m_asked_to_save) return;
    m_asked_to_save = true;
    show_dialog("ShowDialogChoice", question());
}

// FIX (A): where the save fails, the use ends as if the player had declined; the original's goes on for good. And the ship may be gone by the time it is told.
void CShipRechargeComponent::was_accepted() {
    go_on_using();
    const auto finished = [ship = EntityHandle(entity)](bool good) {     // @ 0x003B0400
        CEntity* const its = ship.get();
        auto* const part = its ? dynamic_cast<CShipRechargeComponent*>(its->part(StringId("USABLE"))) : nullptr;
        if (!part) return;
        if (good) part->m_has_saved = true;
        else if (part->state() == kIsUsed) part->end_use(false);
    };
    const bool is_asked = g_game->save(String(entity->name.c_str()), String("ST_SamusShip"), true, finished);
    static const StringId kSaves("props/savestation/savestation_loop.wav");
    goes_on_with(kSaves);
    if (!is_asked) end_use(false);
}

void CShipRechargeComponent::goes_on_with(const StringId& sound) {
    if (!sound_is_heard(m_sound)) m_sound = sound_of(*entity, sound, {.volume = 0.6f, .near = 500, .far = 5000, .pitch = 1, .fade_in = 0.25f, .loops = true});
}

void CShipRechargeComponent::use_ends() { end_sound(*entity, m_sound, 0.25f); }

void CShipRechargeComponent::use_begins() {
    if (!m_player.get() || m_asked_to_save) return;
    if (is_all_full()) {
        show_dialog("ShowDialogCanNotUse", can_not_use_text());
        return;
    }
    static const StringId kFills("props/savestation/savestation_recharge.wav");
    goes_on_with(kFills);
    fill_life();
    fill_special_energy();
    fill_ammunition();
}

void CShipRechargeComponent::use_steps(float delta) {
    if (!m_asked_to_save) CUsableComponent::use_steps(delta);
    else if (m_has_saved) end_use(true);
}

void CShipRechargeComponent::end_ends() {
    if (!m_asked_to_save || m_has_saved) CUsableComponent::end_ends();
}

void CShipRechargeComponent::player_comes() { lock_panels({.upper = true}); }

bool CShipRechargeComponent::leave(CEntity* player, const String& to) {
    if (!player) return false;
    m_only_waits = false;
    if (CScriptComponent* const script = script_of(*entity)) script->call_own("OnLevelChangeUse", {to.c_str(), player->name.c_str()});
    m_player = EntityHandle(player);
    if (*to.c_str()) {
        play_with_hud_again(g_game->m_menu_of_play);
        lock_panels();
        start_actions(kLeaves);
    } else {
        m_only_waits = true;
    }
    ask(kLeaves);
    m_leaves_for = 0;
    return true;
}

void CShipRechargeComponent::leave_steps(float delta) {
    CEntity* const player = m_player.get();
    if (!m_only_waits) {
        m_leaves_for = crt::canonical(m_leaves_for + delta);
        const bool are_over = actions_are_over();
        auto* const input = player ? dynamic_cast<CInputComponent*>(player->way(Way::kInput)) : nullptr;
        if (are_over && plays_action(*player, use_action(kLeaves).c_str()) && start_actions(kIdle) && input) input->ignore_all(true, false);
        if (CScriptComponent* const script = script_of(*entity); are_over && !waits_for_arrival_music(m_leaves_for) && input && input->is_input_ignored() && script) {
            script->call_own("OnLevelChangeUseEnd", {player->name.c_str()});
            input->ignore_all(false, false);
        }
    }
    // FIX (A): without a player, as when one use ends by another level that follows, the original reads through null.
    const auto* const movement = player ? dynamic_cast<const CMovementComponent*>(player->way(Way::kMovement)) : nullptr;
    if (movement && std::bit_cast<int32_t>(std::fabs(movement->real_speed.x)) > std::bit_cast<int32_t>(0.005f)) ask(kIdle);
}

}  // namespace msr::game
