#include "game/world/energy_wave.h"

#include <algorithm>

#include "crt/arm_float.h"
#include "game/world/sub_areas.h"
#include "game/combat/guns.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_effect_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/particle_system.h"
#include "game/menus/placement.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/gun_component.h"
#include "game/world/script_component.h"

namespace msr::game {

using crt::canonical;

namespace {

CEntity* samus() { return game_entities().m_first_player.get(); }
CSamusGunComponent* guns_of(const CEntity* who) { return who ? dynamic_cast<CSamusGunComponent*>(who->way(Way::kGun)) : nullptr; }
CFXComponent* effects_of(const CEntity* who) { return who ? dynamic_cast<CFXComponent*>(who->way(Way::kFX)) : nullptr; }

}  // namespace

CAbilityEnergyWave* beam_burst_of_player() {
    static const StringId kAbility("ABILITY"), kBurst("EnergyWave");
    const CEntity* const player = g_game ? game_entities().m_player.get() : nullptr;
    const auto* const part = player ? dynamic_cast<const CAbilityComponent*>(player->part(kAbility)) : nullptr;
    return part ? dynamic_cast<CAbilityEnergyWave*>(part->ability(kBurst)) : nullptr;
}

bool beam_burst_is_on() {
    const CAbilityEnergyWave* const its = beam_burst_of_player();
    return its && its->state() == CAbility::kActive;
}

Color CAbilityEnergyWave::color() const { return {1, 0.6f, 0.1f, 1}; }

bool CAbilityEnergyWave::take_arguments(FunctionCall& given) {
    if (!given.arguments.has_more()) return false;
    for (StringId* const name : {&m_particles_name, &m_model_name, &m_fire_name}) {
        char text[MemoryStream::kText + 1];
        given.arguments.read_text(text);
        *name = StringId(text);
    }
    return true;
}

void CAbilityEnergyWave::begin_active() {
    CAbility::begin_active();
    CEntity& her = whose();
    show(&her);
    if (CScriptComponent* const script = script_of(her); script && m_states.before() != kUnavailable) script->call_own("OnAbilityEWBegin");
    if (CSamusGunComponent* const guns = guns_of(samus())) guns->burst_begins();
}

void CAbilityEnergyWave::end_active() {
    CEntity& her = whose();
    if (CScriptComponent* const script = script_of(her); script && m_states.soon() != kUnavailable) script->call_own("OnAbilityEWEnd");
    if (samus()) {
        if (CSamusGunComponent* const guns = guns_of(samus())) guns->burst_ends();   // FIX (A): without a gun part the original writes through null
        hide(&her, false);
    }
    if (CFXComponent* const effects = effects_of(game_entities().m_second_player.get())) put_out(*effects, m_particles_name), put_out(*effects, m_model_name);
}

void CAbilityEnergyWave::stops_playing(CEntity* next) {
    if (state() != kActive) return;
    if (next && next == samus()) show(next);
    else hide(&whose(), false);
}

void CAbilityEnergyWave::renew() {
    CFXComponent* const effects = effects_of(samus());
    if (!effects) return;
    for (const StringId* const name : {&m_model_name, &m_particles_name, &m_fire_name}) effects->enable(*name, false, false);
}

void CAbilityEnergyWave::show(CEntity* who) {
    const CSamusGunComponent* const guns = guns_of(who);
    const CGun* const gun = guns ? guns->in_use() : nullptr;
    CFXComponent* const effects = effects_of(who);
    if (state() != kActive || who != samus() || !gun || !gun->m_bursts || !effects) return hide(who, false);
    m_particles = effects->effect(m_particles_name);
    if (m_particles && !m_particles->m_object.particles()) m_particles = nullptr;
    m_model = effects->effect(m_model_name);
    m_fire = effects->effect(m_fire_name);
    for (const StringId* const name : {&m_particles_name, &m_model_name, &m_fire_name}) effects->enable(*name, true, false);
    effects->activate(m_particles_name, true, false);
    if (m_particles) m_particles->m_object.restart();          // FIX (A): the original reads these two through null
    if (m_model) m_model->m_object.fade_to(1, 0.3f, 0, true, false);
    color_by(*gun);
}

void CAbilityEnergyWave::hide(const CEntity* who, bool at_once) {
    CFXComponent* const effects = effects_of(samus());
    if (!effects) return;
    for (const StringId* const name : {&m_model_name, &m_particles_name, &m_fire_name}) {
        if (at_once || who != samus()) effects->enable(*name, false, false);
        else put_out(*effects, *name);
    }
}

void CAbilityEnergyWave::put_out(CFXComponent& effects, const StringId& name) const {
    HeldEffect* const its = effects.effect(name);
    if (!its || !its->m_object.m_on) return;
    if (ParticleSystem* const particles = its->m_object.particles()) particles->set_emits(false), its->m_object.end_after_last();
    else if (its->m_object.is_model()) its->m_object.fade_to(0, 0.15f, 1, true, true);
}

void CAbilityEnergyWave::color_by(const CGun& gun) {
    if (!m_fire || state() != kActive) return;
    if (ParticleSystem* const its = m_fire->m_object.particles()) its->set_emits(gun.m_bursts);   // FIX (A): here and below, for one of another kind
    if (auto* const its = m_model ? dynamic_cast<ModelEffectInPass*>(&m_model->m_object) : nullptr) {
        if (const ModelObject* const model = its->m_item->model(); model && !model->m_materials.empty()) {
            const float* const now = model->m_materials[0].m_mix[0];
            its->m_item->set_mix_color(0, 0, {now[0], now[1], now[2], gun.m_bursts ? 1.0f : 0.0f});
        }
        its->set_scale(gun.m_bursts ? Vector3{1, 1, 1} : Vector3{0.75f, 1, 0.75f});
    }
    if (!gun.m_bursts) return;
    m_fire->m_object.restart();
    const Color own = gun.burst_color();
    const float color[4] = {own.r, own.g, own.b, own.a};
    if (ParticleSystem* const its = m_fire->m_object.particles())
        for (uint32_t i = 0; i < 2; ++i) its->set_mix_color(i, 0, color);
}

void CAbilityEnergyWave::gun_taken(const CGun& gun) {
    show(&whose());
    color_by(gun);
}

void CAbilityEnergyWave::pay_for_shot(const CGun& gun) {
    const int32_t most = CTunableSamusGunComponent::s_tunable.boost_burst_rate_of_fire;
    float aeion = gun.burst_cost();
    if (most != gun.m_burst_rate) aeion = canonical(canonical(canonical(float(gun.m_burst_rate) + 1.0f) / canonical(float(most) + 1.0f)) * aeion);
    if (!g_sub_areas || g_sub_areas->crossing() != SubAreas::Crossing::kFaded) m_part->use_aeion(aeion);   // FIX (A): the original makes the sub-areas
}

}  // namespace msr::game
