#include "game/world/return_area.h"

#include <string>

#include "crt/arm_float.h"
#include "game/engine/game_steps.h"
#include "game/graphics/model_in_pass.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/world/action_tags.h"
#include "game/world/entity_lists.h"
#include "game/world/scenario.h"

namespace msr::game {

using crt::canonical;

constinit CClass CReturnAreaSmartObjectComponent::s_class = a_class<CReturnAreaSmartObjectComponent, CSmartObjectComponent>("CReturnAreaSmartObjectComponent");

namespace {

const StringId& around() { static const StringId kIt("MP_FlowAdditiveAlphaClipMtl00_00"); return kIt; }   // @ 0x00708930
const StringId& of_use() { static const StringId kIt("MP_FlowAdditiveAlphaClipMtl00_01"); return kIt; }   // @ 0x00708934

// FIX (A): null too without the part for it, which the original reads through null.
DrawnModel* drawn_model_of(const CEntity& entity) {
    CComponent* const updater = entity.way(Way::kModelUpdater);
    return updater ? updater->drawn_model() : nullptr;
}

}  // namespace

void CReturnAreaSmartObjectComponent::show(float seconds, Glow which, bool full) {
    DrawnModel* const drawn = drawn_model_of(*entity);
    if (!drawn) return;
    const StringId& material = which == Glow::kAround ? around() : of_use();
    drawn->set_mix_color(material, 1, {1, 1, 1, full ? 1.0f : 0.0f});
    drawn->change_mix_color(material, 0, full ? m_full : m_none, seconds);
}

void CReturnAreaSmartObjectComponent::begin_play() {
    find_usable();
    DrawnModel* const drawn = drawn_model_of(*entity);
    if (!drawn) return;
    float color[4]{1, 1, 1, 1};
    for (const StringId* const material : {&around(), &of_use()}) {
        drawn->mix_color(*material, 0, color);
        color[3] = 0;
        drawn->set_mix_color(*material, 0, color);
    }
}

// The original asks first whether it is in use, in a way that is always answered with yes.
void CReturnAreaSmartObjectComponent::step(float) {
    constexpr float kNearly = 0.001f;
    const DrawnModel* const drawn = drawn_model_of(*entity);
    if (!drawn) return;
    float color[4]{1, 1, 1, 1};
    drawn->mix_color(around(), 0, color);
    const float left = canonical(1 - color[3]);
    if (canonical(left - kNearly) <= 0 && 0 <= canonical(left + kNearly)) show(2.5f, Glow::kAround, false);
}

void CReturnAreaSmartObjectComponent::use(const StringId& action) {
    CEntity* const player = game_entities().m_player.get();
    CGrabComponent* const holds = player ? grab_of(*player) : nullptr;
    if (!holds) return;
    if (!*action.c_str()) {
        m_hold.m_action = action;
    } else {
        if (!*m_begin_action.c_str()) return;
        m_hold.m_action = m_begin_action;
        show(0.25f, Glow::kAround, true);
    }
    m_hold.m_seconds = m_interpolation_time;
    m_hold.m_ends_shots = false;
    holds->ask(m_hold, *entity);
}

// As long as she does neither of the two that go with it, it isn't.
bool CReturnAreaSmartObjectComponent::is_in_use() const {
    const CEntity* const player = game_entities().m_player.get();
    return !player || !player->way(Way::kAnimation) || plays_action(*player, "systemmechbackin") || plays_action(*player, "systemmechbackout");
}

void CReturnAreaSmartObjectComponent::ride_begins() {
    if (const auto* const scenario = static_cast<const Scenario*>(game_entities().m_scenario)) script::call((std::string(scenario->m_name.c_str()) + ".OnReturnAreaUse").c_str());   // FIX (A): without a level the original reads through null
}

void CReturnAreaSmartObjectComponent::player_uses_it() {
    show(0.75f, Glow::kOfUse, true);
    CSmartObjectComponent::player_uses_it();
}

}  // namespace msr::game
