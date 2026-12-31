// What is seen of the Spider Ball: its other model and its glow, the dust and the oil as it goes. docs/movement.md, "The Spider Ball".
#include <cmath>
#include <numbers>
#include <utility>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "crt/random.h"
#include "game/collision/plane.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/shared_effects.h"
#include "game/world/audio_component.h"
#include "game/world/ball_movement.h"
#include "game/world/energy_shield.h"
#include "game/world/entity.h"
#include "game/world/fx_component.h"
#include "game/world/held_player.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"

namespace msr::game {

using crt::canonical;

namespace {

CFXComponent* effects_of(const CEntity& entity) { return dynamic_cast<CFXComponent*>(entity.way(Way::kFX)); }

Vector3 plus(const Vector3& a, const Vector3& b, float times) {
    return {canonical(a.x + canonical(b.x * times)), canonical(a.y + canonical(b.y * times)), canonical(a.z + canonical(b.z * times))};
}

}  // namespace

void CMorphBallMovement::show_part_of_spider(bool shown) const {
    static const StringId kPart("C01_Arach_Ch");
    if (auto* const model = dynamic_cast<CModelUpdaterComponent*>(entity->way(Way::kModelUpdater))) model->show_part(kPart, shown);
}

void CMorphBallMovement::end_change_of_look() const {
    CFXComponent* const effects = effects_of(*entity);
    if (!effects) return;
    if (HeldEffect* const material = effects->effect(change_material)) material->m_object.fade_to(0, 0, 1, false, true);
    effects->enable(change_material, false, false);
    effects->enable(change_effect, false, false);
}

// Not while a Metroid drains her. Nor just after it was shaken off.
void CMorphBallMovement::look_like_spider(bool on, bool flashes) {
    const auto* const life = dynamic_cast<const CLifeComponent*>(entity->way(Way::kLife));
    if (keeps_look_seconds != 0) return;
    if (m_is_spider == on || (was_thrown_now && !on) || !has_spider_ball() || (life && life->cannot_be_hurt()) || armor_had_reaction() || (on && holds_player())) return;
    m_is_spider = on;
    spider_seconds = 0;
    show_part_of_spider(on);
    CFXComponent* const effects = effects_of(*entity);
    if (!effects) return;
    effects->enable(change_material, flashes, true);
    if (HeldEffect* const material = effects->effect(change_material)) material->m_object.fade_to(0, 0.25f, 1, flashes, true);   // 0x00202C0C
    if (HeldEffect* const glow = effects->effect(change_effect)) effects->enable(change_effect, true, true), glow->m_object.restart();
    if (!flashes) return;
    static const StringId kTo("actors/morphball/mball_tospid_01.wav"), kTo2("actors/morphball/mball_tospid_02.wav");
    static const StringId kFrom[] = {StringId("actors/morphball/mball_fromspid_01.wav"), StringId("actors/morphball/mball_fromspid_02.wav"), StringId("actors/morphball/mball_fromspid_03.wav")};
    if (on) {                                        // of a third one the original has the name, but it draws from two
        sound_of(*entity, any_of({&kTo, &kTo2}), {.volume = 0.35f, .near = 500, .far = 5000, .pitch = 1.5f});
        return;
    }
    const float share = crt::canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f);
    sound_of(*entity, kFrom[int(crt::canonical(crt::canonical(share * 2.0f) + 0.5f))], {.volume = 0.35f, .near = 500, .far = 5000, .pitch = 1});
}

bool CMorphBallMovement::is_fast_on_surface() const {
    return !in_air && kept_touch.m_collider && canonical(running_speed() * 0.5f) <= std::abs(canonical(std::sqrt(canonical(speed.x * speed.x + speed.y * speed.y + speed.z * speed.z))));
}

// Along the edge under it, by the way that it goes: turned over when that is against the edge's own.
Vector3 CMorphBallMovement::angles_of_its_way() const {
    const bool against = canonical(plane::dot(plane::minus(m_on.to, m_on.from), {speed.x, speed.y})) < 0;
    return {against ? std::numbers::pi_v<float> : 0.0f, 0, crt::f32_atan2(speed.y, speed.x)};
}

void CMorphBallMovement::show_dust() {
    if (!is_fast_on_surface()) return end_dust();
    CFXComponent* const effects = effects_of(*entity);
    HeldEffect* const dust = effects ? effects->effect(moving_effect) : nullptr;
    if (!std::exchange(shows_dust, true) && dust) {
        effects->enable(moving_effect, true, !dust->m_object.m_on);
        effects->activate(moving_effect, true, false);
    }
    if (!dust) return;
    dust->set_place(kept_touch.m_contact.m_at);
    dust->set_angles(angles_of_its_way());
}

void CMorphBallMovement::end_dust() {
    if (!std::exchange(shows_dust, false)) return;
    if (CFXComponent* const effects = effects_of(*entity)) effects->activate(moving_effect, false, true);
}

// One of the two is seen: as it goes, or as it slides back. @ 0x0033F2DC
void CMorphBallMovement::show_oil() {
    if (!is_fast_on_surface()) return end_oil();
    CFXComponent* const effects = effects_of(*entity);
    const bool begins = !std::exchange(shows_oil, true);
    if (!effects) return;
    const Vector3 at = plus(kept_touch.m_contact.m_at, kept_touch.m_contact.m_normal, 5), angles = angles_of_its_way();
    for (const StringId* const name : {&oil_effect, &sliding_effect}) {
        HeldEffect* const its = effects->effect(*name);
        if (!its) continue;
        if (begins) its->set_on(true), let_emit(*its, true);
        its->set_place(at);
        its->set_angles(angles);
        let_emit(*its, slides_back == (name == &sliding_effect));
    }
}

void CMorphBallMovement::end_oil() {
    if (!std::exchange(shows_oil, false)) return;
    CFXComponent* const effects = effects_of(*entity);
    if (!effects) return;
    for (const StringId* const name : {&oil_effect, &sliding_effect})
        if (HeldEffect* const its = effects->effect(*name)) let_emit(*its, false), its->m_object.end_after_last();
}

void CMorphBallMovement::splash_oil() const {
    static const StringId kSplash("actors/characters/morphball/fx/oilcontact.bcptl");
    const Contact& stands = ground.m_contact;
    const Vector3 at = stands.m_says & Contact::kNormal ? plus(stands.m_at, stands.m_normal, 5) : stands.m_at;
    shared_effects().fire(kSplash, at, angles_of_its_way(), entity->drift_factor, {1, 1, 1});
}

float CMorphBallMovement::turn_to(const Vector3& away) { return canonical(crt::f32_atan2(1, 0) - crt::f32_atan2(away.y, -away.x)); }

// Dust, or drops of oil: as it takes hold, and as its flight ends.
void CMorphBallMovement::show_impact(const Touch& on, float turned, float scale) const {
    shared_effects().fire(on.m_surface == 2 ? oil_fall_effect : fall_effect, on.m_contact.m_at, {0, 0, turned}, entity->drift_factor, {scale, scale, scale});
}

}  // namespace msr::game
