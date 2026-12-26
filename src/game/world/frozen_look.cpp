// How a frozen creature looks: the ice on it, its colors, and the effects. docs/freezing.md, "Its look".
#include <iterator>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/scene_layers.h"
#include "game/graphics/shared_effects.h"
#include "game/graphics/surroundings.h"
#include "game/math/interpolate.h"
#include "game/math/unit.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/entity.h"
#include "game/world/frozen_component.h"
#include "game/world/fx_component.h"
#include "game/world/model_component.h"
#include "game/world/model_joint.h"

namespace msr::game {

using crt::canonical;

namespace {

using Color = CFrozenComponent::Color;

constexpr const char* kIceJoint = "DC_Ice";

Color color_of(float r, float g, float b, float a) { return {{unit(r), unit(g), unit(b), unit(a)}}; }

const StringId& cold() {
    static const StringId kCold("Frozen");
    return kCold;
}

CFXComponent* effects_of(const CEntity& entity) { return dynamic_cast<CFXComponent*>(entity.way(Way::kFX)); }

DrawnModel* drawn_of(const CEntity& entity) {
    CComponent* const updater = entity.way(Way::kModelUpdater);
    DrawnModel* const drawn = updater ? updater->drawn_model() : nullptr;
    return drawn && drawn->model() ? drawn : nullptr;
}

void set_all(DrawnModel& drawn, const Color& color) {   // @ 0x0057D2A8
    for (uint32_t i = 0; i < drawn.model()->m_materials.size(); ++i) drawn.set_mix_color(i, 1, color.of);
}

}  // namespace

CFrozenComponent::CFrozenComponent() : m_color(colors(Shade::kUsual).model), m_extra_color{{1, 1, 1, 1}} {}

CFrozenComponent::~CFrozenComponent() {
    for (uint32_t which = 0; which < std::size(m_ice); ++which) show_ice(which, false);
}

void CFrozenComponent::show_ice(uint32_t which, bool shown) {
    HeldModel*& ice = m_ice[which];
    if (!shown) {
        if (g_frame_drawing) {
            if (ice) delete_held(ice, pass_of(ice->m_marks));
        } else {
            delete ice;                              // FIX (A): the scene went first, which the original's never does
        }
        ice = nullptr;
        return;
    }
    const CCharClassFrozenComponent* const its = own();
    if (ice || !its || !g_frame_drawing) return;
    static const StringId kNone("");
    const StringId& file = which ? its->m_charged_ice_model : its->m_ice_model;
    if (file.empty()) return;
    ice = make_held_model(file, kNone);
    if (!ice) return;
    const auto* const updater = dynamic_cast<const CModelUpdaterComponent*>(entity->way(Way::kModelUpdater));
    put_in_pass(ice->m_marks, ice->m_object, updater ? updater->pass() : 0);
    ice->set_scale({1, 1, 1});
    ice->set_on(true);
    ice->set_shown(true);
}

// At its joint for ice, or where the creature is; of the joint's angles only the one seen from the side.
void CFrozenComponent::place_ice(uint32_t which) {
    HeldModel* const ice = m_ice[which];
    if (!ice) return;
    static const StringId kJoint(kIceJoint);
    Matrix at = entity->place.matrix();
    if (DrawnModel* const drawn = drawn_of(*entity)) drawn->joint_place(kJoint, at);
    ice->set_place({at.rows[0][3], at.rows[1][3], at.rows[2][3]});
    ice->set_angles({0, 0, crt::f32_atan2(at.rows[0][1], at.rows[1][1])});
    size_ice(which, 1);
}

void CFrozenComponent::size_ice(uint32_t which, float size) {
    const CCharClassFrozenComponent* const its = own();
    if (!m_ice[which] || !its) return;
    const float all = canonical(its->m_ice_scale * size);
    m_ice[which]->set_scale({all, all, all});
}

void CFrozenComponent::set_color(const Color& color) {
    m_color = color;
    if (DrawnModel* const drawn = drawn_of(*entity); drawn && m_flash_left == 0) set_all(*drawn, color);
}

void CFrozenComponent::set_extra_color(const Color& color, float cover) {
    const CCharClassFrozenComponent* const its = own();
    if (!its || its->m_extra_material.empty()) return;
    m_extra_color = color, m_extra_cover = cover;
    DrawnModel* const drawn = drawn_of(*entity);
    if (!drawn || m_flash_left != 0) return;
    drawn->set_mix_color(its->m_extra_material, 2, color.of);
    drawn->set_mix_color(its->m_extra_material, 1, {0, 0, 0, unit(cover)});
}

void CFrozenComponent::keep_extra_color() {
    const CCharClassFrozenComponent* const its = own();
    DrawnModel* const drawn = drawn_of(*entity);
    if (!its || its->m_extra_material.empty() || !drawn) return;
    Color cover{{1, 1, 1, 1}}, color{{1, 1, 1, 1}};
    drawn->mix_color(its->m_extra_material, 1, cover.of), drawn->mix_color(its->m_extra_material, 2, color.of);
    m_extra_color = color, m_extra_cover = cover.of[3];
}

CFrozenComponent::Colors CFrozenComponent::colors(Shade of) const {
    static const CCharClassFrozenComponent kUnset;
    const CTunableFrozenComponent& all = CTunableFrozenComponent::s_tunable;
    const CCharClassFrozenComponent& its = own() ? *own() : kUnset;
    switch (of) {
        case Shade::kCharged:
            return {color_of(all.charged_color_r, all.charged_color_g, all.charged_color_b, all.charged_color_a),
                    color_of(its.m_extra_charged_color_r, its.m_extra_charged_color_g, its.m_extra_charged_color_b, its.m_extra_charged_color_a), its.m_extra_charged_color_acc1};
        case Shade::kFrozen:
            return {color_of(all.color_r, all.color_g, all.color_b, all.color_a), color_of(its.m_extra_color_r, its.m_extra_color_g, its.m_extra_color_b, its.m_extra_color_a), its.m_extra_color_acc1};
        case Shade::kThawing:
            return {color_of(all.unfreeze_color_r, all.unfreeze_color_g, all.unfreeze_color_b, 1),
                    color_of(its.m_extra_thaw_color_r, its.m_extra_thaw_color_g, its.m_extra_thaw_color_b, its.m_extra_thaw_color_a), its.m_extra_thaw_color_acc1};
        case Shade::kUsual: break;
    }
    return {color_of(all.default_color_r, all.default_color_g, all.default_color_b, all.default_color_a),
            color_of(its.m_extra_usual_color_r, its.m_extra_usual_color_g, its.m_extra_usual_color_b, its.m_extra_usual_color_a), its.m_extra_usual_color_acc1};
}

void CFrozenComponent::show(Shade of) {
    const Colors its = colors(of);
    set_color(its.model), set_extra_color(its.extra, its.cover);
}

void CFrozenComponent::show_between(Shade from, Shade to, float share) {
    const Colors a = colors(from), b = colors(to);
    Color model, extra;
    mix(a.model.of, b.model.of, share, model.of), mix(a.extra.of, b.extra.of, share, extra.of);
    set_color(model), set_extra_color(extra, interpolate(a.cover, b.cover, share));
}

void CFrozenComponent::show_melting(float share) {
    show_between(Shade::kFrozen, Shade::kThawing, share);
    place_ice(0);
    const float least = CTunableFrozenComponent::s_tunable.normal_ice_model_min_scale;
    size_ice(0, canonical(least + canonical(canonical(1.0f - least) * canonical(1.0f - share))));
}

void CFrozenComponent::show_charge_ending(float share) {
    show_between(Shade::kCharged, Shade::kFrozen, share);
    for (uint32_t which = 0; which < std::size(m_ice); ++which) place_ice(which);
    size_ice(1, canonical(0.25f + canonical(canonical(1.0f - share) * 0.75f)));
}

void CFrozenComponent::begin_cold() {
    static const StringId kFile("actors/weapons/icebeam/fx/frozen.bcptl");
    if (CFXComponent* const effects = effects_of(*entity)) effects->show_at_joint(cold(), kFile, kIceJoint);
}

void CFrozenComponent::end_cold() {
    if (CFXComponent* const effects = effects_of(*entity)) effects->end_and_let_go(cold());
}

void CFrozenComponent::burst() {
    static const StringId kFile("actors/weapons/icebeam/fx/explosion_ice.bcptl"), kJoint(kIceJoint);
    if (!entity->way(Way::kModelUpdater)) return;
    Vector3 at = entity->place.place();
    place_of_joint(*entity, kJoint, &at);
    shared_effects().fire(kFile, at, {0x1.eb4396p+0f, -0x1.91eb86p+0f, 0}, entity->drift_factor, {1, 1, 1});
}

void CFrozenComponent::flash(float seconds) {
    m_flash_left = seconds;
    const CCharClassFrozenComponent* const its = own();
    DrawnModel* const drawn = drawn_of(*entity);
    if (!(seconds > 0) || !its || its->m_extra_material.empty() || !drawn) return;
    Color now{{1, 1, 1, 1}};
    drawn->mix_color(its->m_extra_material, 1, now.of);
    now.of[3] = 0;
    drawn->set_mix_color(its->m_extra_material, 1, now.of);
    drawn->set_mix_color(its->m_extra_material, 2, {0.34f, 0.34f, 0.34f, 0.05f});
}

void CFrozenComponent::end_flash() {
    m_flash_left = 0;
    const CCharClassFrozenComponent* const its = own();
    DrawnModel* const drawn = drawn_of(*entity);
    if (!drawn) return;
    const bool has_extra = its && !its->m_extra_material.empty();
    Color now{{1, 1, 1, 1}};
    if (has_extra) drawn->mix_color(its->m_extra_material, 1, now.of);
    now.of[3] = unit(m_extra_cover);
    set_all(*drawn, m_color);
    if (!has_extra) return;
    drawn->set_mix_color(its->m_extra_material, 1, now.of);
    drawn->set_mix_color(its->m_extra_material, 2, m_extra_color.of);
}

}  // namespace msr::game
