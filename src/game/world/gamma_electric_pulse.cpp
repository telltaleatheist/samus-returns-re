#include "game/world/gamma_electric_pulse.h"

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/combat/hit.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/reflection/declare.h"
#include "game/world/attack_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/gamma_ai.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CGammaElectricPulse::s_class = a_class<CGammaElectricPulse, CComponent>("CGammaElectricPulse");

static CFXComponent* effects_of(const CEntity& own) { return dynamic_cast<CFXComponent*>(own.way(Way::kFX)); }

void CGammaElectricPulse::declare(Declare<CGammaElectricPulse>& d) {
    d.field<&CGammaElectricPulse::m_model_name>("m_sBombModelId", "bombmodel");
    d.field<&CGammaElectricPulse::m_particles_name>("m_sBombParticlesId", "bombparticles");
}

void CGammaElectricPulse::pre_begin_play() {
    if (auto* const life = dynamic_cast<CItemLifeComponent*>(entity->way(Way::kLife))) life->m_rule = &m_rule;
}

bool CGammaElectricPulse::breaks(const Hit& hit) {
    CLifeComponent* const life = entity->is_going ? nullptr : life_of(*entity);
    if (!life) return true;
    life->lose(hit.m_damage);
    return !(0 < life->m_life);
}

void CGammaElectricPulse::renew() {
    CComponent::renew();
    m_for = 0;
    m_damage = StringId("");
}

void CGammaElectricPulse::begin_play() {
    const CEntity* const whose = m_whose.get();
    if (auto* const ai = whose ? dynamic_cast<CGammaAIComponent*>(whose->way(Way::kAI)) : nullptr) ai->m_pulse_out = EntityHandle(entity);
    begin_effects();
}

void CGammaElectricPulse::begin_effects() {
    CFXComponent* const effects = effects_of(*entity);
    if (!effects) return;
    for (const StringId* const each : {&m_model_name, &m_particles_name}) {
        effects->enable(*each, true, true);
        effects->activate(*each, true, false);
    }
    m_model = effects->effect(m_model_name);
    m_particles = effects->effect(m_particles_name);
    if (m_model) {
        m_model->set_place(entity->place.place());
        m_model->m_object.set_scale({0, 0, 0});
    }
    if (m_particles) m_particles->set_place(entity->place.place());
}

void CGammaElectricPulse::step(float delta) {
    CComponent::step(delta);
    const float before = m_for, end = canonical(m_waits + m_goes_out_for);
    m_for = canonical(before + delta);
    if (before < end && end <= m_for) {
        hurt_within(m_reach);
        show(1.0f);
    } else if (m_for < end) {
        if (!(m_waits <= m_for)) return;
        const float share = canonical(canonical(m_for - m_waits) / m_goes_out_for), square = canonical(share * share), fourth = canonical(square * square);
        const float eased = canonical(canonical(fourth * 2.0f) / canonical(fourth + 1.0f)), at = eased >= 1.0f ? 1.0f : eased >= 0.0f ? eased : 0.0f;
        hurt_within(canonical(m_reach * at));
        show(at);
    } else {
        game_entities().delete_later(*entity);
        end_effect(m_particles_name, m_particles);
        end_effect(m_model_name, m_model);
    }
}

void CGammaElectricPulse::end_effect(const StringId& name, HeldEffect*& its) {
    if (!its) return;
    its->m_object.set_scale({0, 0, 0});
    if (CFXComponent* const effects = effects_of(*entity)) effects->enable(name, false, false);
    its = nullptr;
}

void CGammaElectricPulse::show(float share) {
    const Vector3 here = entity->place.place(), size{share, share, share};
    if (m_model) {
        m_model->set_place(here);
        m_model->m_object.set_scale(size);
        m_model->m_object.set_alpha(canonical(0.2f + canonical(canonical(1.0f - share) * 0.8f)));
    }
    CFXComponent* const effects = effects_of(*entity);
    if (!effects || !m_particles) return;
    effects->activate(m_particles_name, share < 0.8f, false);
    m_particles->set_place(here);
    m_particles->m_object.set_scale(size);
}

void CGammaElectricPulse::hurt_within(float radius) {
    if (!g_level_shapes) return;
    CircleShape circle;
    circle.m_radius = radius;
    EightTouches touches;
    g_level_shapes->m_space.test_shape(kHittablePlayer, circle, place_and_scale(entity->place.place(), {1, 1, 1}), &touches);
    for (uint32_t i = 0; i < touches.m_count; ++i) {
        const Collider* const met = touches.m_touches[i].m_collider.get();
        const CEntity* const who = met && met->m_whose == Whose::kEntitys && met->m_part ? met->m_part->entity : nullptr;
        CLifeComponent* const life = who ? dynamic_cast<CLifeComponent*>(who->way(Way::kLife)) : nullptr;
        if (!life) continue;
        Hit hit;
        hit.m_damage = attack_damage(m_damage.c_str());
        hit.m_damage_name = m_damage;
        if (life->hit(hit) != HitResult::kNothing) return;
    }
}

}  // namespace msr::game
