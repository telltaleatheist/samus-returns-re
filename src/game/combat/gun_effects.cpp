// What a gun of Samus's shows at its muzzle, as it fires and while a charge grows, and the color that her arm cannon has with it. docs/shots.md, "At the muzzle".
#include "game/combat/guns.h"

#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/menus/placement.h"
#include "game/world/fx_component.h"
#include "game/world/script_component.h"

namespace msr::game {

namespace {

constexpr Color kPaleViolet{0.5f, 0.2f, 1, 1};

CFXComponent* effects_of(const CEntity& entity) { return dynamic_cast<CFXComponent*>(entity.way(Way::kFX)); }

void tint_all(HeldEffect* effect, const Color& color) {
    if (effect) effect->m_object.set_mix_color(0, {color.r, color.g, color.b, color.a});
}

}  // namespace

// While she charges.
Color CGun::charge_color() const { return {1, 1, 1, 1}; }
Color CPowerBeamGun::charge_color() const { return {0.57f, 0.3f, 0.08f, 1}; }
Color CIceBeamGun::charge_color() const { return {0, 1, 1, 1}; }
Color CWaveBeamGun::charge_color() const { return kPaleViolet; }
Color CPlasmaBeamGun::charge_color() const { return {0, 1, 0, 1}; }
Color CSpazerBeamGun::charge_color() const { return kPaleViolet; }
Color CGrappleBeamGun::charge_color() const { return {0.5f, 0.5f, 1, 1}; }

void CGun::take_burst(const std::string& name) {
    if (name.empty()) return;
    m_bursts_of[0] = StringId((name + "0").c_str());
    m_bursts_of[1] = StringId((name + "1").c_str());
}

HeldEffect* CGun::begin_effect(const StringId& name, bool restarts) const {
    CFXComponent* const effects = effects_of(*m_entity);
    HeldEffect* const its = effects ? effects->effect(name) : nullptr;
    if (!its) return nullptr;
    effects->enable(name, true, restarts);
    effects->activate(name, true, false);
    its->m_object.m_with_scene = m_entity->drift_factor != 1.0f;
    its->m_object.m_least_speed = m_entity->drift_factor;
    return its;
}

void CGun::end_effect(const StringId& name, bool after_last) const {
    CFXComponent* const effects = effects_of(*m_entity);
    if (!effects || name.empty()) return;
    if (!after_last) return effects->enable(name, false, false);
    HeldEffect* const its = effects->effect(name);
    if (!its || its->m_marks >> 24 != HeldEffect::kOfParticles >> 24) return;   // FIX (A): the original goes on through null
    let_emit(*its, false);
    its->m_object.end_after_last();
}

void CGun::show_fired(const FireKind& how) {
    constexpr float kBurstLasts = 0.1f;
    if (m_bursts_of[0].empty()) return;
    HeldEffect* its = nullptr;
    if (!how.m_charged) {
        its = begin_effect(m_bursts_of[m_second_burst], true);
        m_second_burst = !m_second_burst;
    } else if (how.m_kind == FireKind::kBurst) {
        its = begin_effect(m_boosted_burst, false);
        if (its) its->m_object.m_until_turned = kBurstLasts, its->m_object.m_turned_on = false;   // FIX (A): the original writes through null without one
    } else {
        its = begin_effect(m_charged_burst, true);
    }
    if (its) its->m_object.end_after_last();
}

void CGun::charge_shows(int32_t kind) const {
    if (m_charges && !m_charge_effect.empty() && kind != FireKind::kBurst) tint_all(begin_effect(m_charge_effect, true), charge_color());
}

void CGun::charge_is_full(int32_t kind) const {
    if (!m_charges || m_full_effect.empty() || !m_entity->way(Way::kFX)) return;
    end_effect(m_charge_effect, false);
    if (kind == FireKind::kBurst) begin_effect(m_boost_effect, true);
    else tint_all(begin_effect(m_full_effect, true), charge_color());
    if (CScriptComponent* const script = script_of(*m_entity)) script->call_own("OnAbilityChargeCharged", {});
    if (kind == FireKind::kBurst) begin_effect(m_boosted_burst, false);
}

void CGun::charge_ends(int32_t kind) const {
    if (m_charges) end_effect(m_charge_effect, false), end_effect(m_full_effect, false);
    if (kind != FireKind::kBurst) return;
    end_effect(m_boost_end_effect, true);
    end_effect(m_boost_effect, false);
    end_effect(m_boosted_burst, false);
}

void CGun::end_bursts() const {
    for (const StringId* const each : {&m_bursts_of[0], &m_bursts_of[1], &m_charged_burst, &m_boosted_burst}) end_effect(*each, false);
}

void color_cannon(CComponent* model, const float (&color)[4]) {
    static const StringId kCannon("MP_SamusMtl00_31");   // @ 0x00708958
    if (DrawnModel* const drawn = model ? model->drawn_model() : nullptr) drawn->set_mix_color(kCannon, 0, color);
}

void CGun::show_taken(const CGunComponent&) {
    if (m_colors_cannon) color_cannon(m_entity->way(Way::kModelUpdater), m_color);
}

}  // namespace msr::game
