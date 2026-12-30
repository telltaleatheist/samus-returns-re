#include "game/world/recharge_components.h"

#include "game/engine/game_object.h"
#include "game/graphics/held_effect.h"
#include "game/menus/panels_lock.h"
#include "game/reflection/declare.h"
#include "game/world/audio_component.h"
#include "game/world/fx_component.h"

namespace msr::game {

constinit CClass CAmmoRechargeComponent::s_class = a_class<CAmmoRechargeComponent, CUsableComponent>("CAmmoRechargeComponent");
constinit CClass CLifeRechargeComponent::s_class = a_class<CLifeRechargeComponent, CUsableComponent>("CLifeRechargeComponent");

namespace {

template <class Of>
void declare_effects(Declare<Of>& d) {
    d.template field<&Of::m_recharge_effect>("m_sRechargeFX", "recharge");
    d.template field<&Of::m_right_eye_effect>("m_sEyeRFX", "eyeglowr");
    d.template field<&Of::m_left_eye_effect>("m_sEyeLFX", "eyeglowl");
}

// 0x001E472C with 1, 0, 0: the sign is known.
void show_in_legend(const char* sign) { g_game->m_board.set(StringId("Legend").hash(), StringId(sign), int32_t{2}); }

// Each once, from its beginning. FIX (A): the original reads through null for an entity without effects, and for a name that none of them has.
template <class Of>
void show_effects(const Of& part) {
    auto* const effects = dynamic_cast<CFXComponent*>(part.entity->way(Way::kFX));
    if (!effects) return;
    for (const StringId* const name : {&part.m_right_eye_effect, &part.m_left_eye_effect, &part.m_recharge_effect}) {
        HeldEffect* const effect = effects->effect(*name);
        if (!effect) continue;
        effect->set_on(true);
        effect->m_object.restart();
        effect->m_object.end_after_last();
    }
}

}  // namespace

void CAmmoRechargeComponent::declare(Declare<CAmmoRechargeComponent>& d) { declare_effects(d); }
void CLifeRechargeComponent::declare(Declare<CLifeRechargeComponent>& d) { declare_effects(d); }

void CAmmoRechargeComponent::player_comes() { lock_panels({.upper = true}); }
void CLifeRechargeComponent::player_comes() { lock_panels({.upper = true}); }

bool CAmmoRechargeComponent::can_be_used() const {
    if (!m_player.get()) return false;
    show_in_legend("ammorecharge");
    return !is_ammunition_full();
}

bool CLifeRechargeComponent::can_be_used() const {
    if (!m_player.get()) return false;
    show_in_legend("energyrecharge");
    return !is_life_full();
}

void CAmmoRechargeComponent::player_uses_it() {
    static const StringId kFills("props/ammorecharge/ammo_recharge.wav");
    show_effects(*this);
    sound_of(*entity, kFills, {.volume = 1, .near = 5000, .far = 50000, .pitch = 1});
}

void CLifeRechargeComponent::player_uses_it() {
    static const StringId kFills("props/energyrecharge/energy_recharge.wav");
    show_effects(*this);
    sound_of(*entity, kFills, {.volume = 1, .near = 5000, .far = 50000, .pitch = 1});
}

}  // namespace msr::game
