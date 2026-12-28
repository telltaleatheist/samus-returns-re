// The laser of Samus's free aim: where it starts, where it ends, and how it looks. docs/movement.md, "The laser".
#include <cmath>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/collision/space.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/math/unit.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/audio_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/fx_component.h"
#include "game/world/level_shapes.h"
#include "game/world/projectile_movement.h"

namespace msr::game {

using crt::canonical;

namespace {

const StringId kFoundEffect("lockon");               // shows while it goes to one

CFXComponent* effects_of(const CEntity& samus) { return dynamic_cast<CFXComponent*>(samus.way(Way::kFX)); }

Vector3 apart(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
Vector3 sum(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
float product(const Vector3& a, const Vector3& b) { return canonical(canonical(canonical(a.x * b.x) + canonical(a.y * b.y)) + canonical(a.z * b.z)); }
float length(const Vector3& of) { return canonical(std::sqrt(product(of, of))); }
Line line(const Vector3& from, const Vector3& to) { return {{from.x, from.y}, {to.x, to.y}, {canonical(to.x - from.x), canonical(to.y - from.y)}}; }

// The contact that is nearest to a place, its z too. vtable 0x006E7704. Left out: a collider that it passes, "bodyAbsorb" of the entity at the game object's +0x130,
// which nothing ported sets.
class NearestOfAll : public FirstTouch {
 public:
    static constexpr uint32_t k3dsSize = 0x64;
    explicit NearestOfAll(const Vector3& from) : m_from(from) {}
    uint32_t touched(const Touch& touch) override {   // @ 0x006BAFBC
        const auto squared_to = [&](const Touch& of) { const Vector3 way = apart(m_from, of.m_contact.m_at); return product(way, way); };
        if (m_any && !(canonical(squared_to(m_touch) - squared_to(touch)) > 0)) return 0;
        m_any = true;
        m_touch = touch;
        return kTouched;
    }

    // +0x3C not kept, 20 bytes: the same three once more
    bool m_any = false;                              // +0x50
    Vector3 m_from;                                  // +0x54
    // +0x60 not kept, 4 bytes: the collider that it passes
};

void color(HeldEffect& effect, uint32_t which, const Vector3& color, float alpha) {
    effect.m_object.set_mix_color(which, {unit(color.x), unit(color.y), unit(color.z), unit(alpha)});
}

}  // namespace

HeldEffect* CAimComponent::laser() const {
    CFXComponent* const effects = m_laser.empty() ? nullptr : effects_of(*entity);
    return effects ? effects->effect(m_laser) : nullptr;
}

void CAimComponent::hide_laser() {
    HeldEffect* const its = laser();
    if (!its || !its->m_object.m_on) return;
    CFXComponent& effects = *effects_of(*entity);
    effects.switch_on(*its, false, false);
    m_laser_steps = 0;
    m_laser_finds = false;
    effects.activate(kFoundEffect, false, false);
    effects.enable(kFoundEffect, false, false);
}

void CAimComponent::change_laser(const StringId& to) {
    CFXComponent* const effects = effects_of(*entity);
    if (!effects) return;
    HeldEffect* const before = laser();
    const bool on = before && before->m_object.m_on;
    if (before) effects->switch_on(*before, false, false);
    HeldEffect* const its = effects->effect(to);
    m_laser = its && its->m_object.is_model() ? to : StringId();
    if (HeldEffect* const now = laser()) now->set_on(on);   // FIX (A): the original writes through null without one
}

// It starts at her muzzle, or at what is close behind that, where her gun reaches into a wall. Its model is one long and is drawn out to where it ends.
// Left out: that a gun may hold it back (vtable +0x20), which none that is ported does; what the Grapple Beam makes of it (0x0029FAC0 to 0x0029FDAC, and its colors);
// the script "OnAnalogAimingLaserCreated" as it comes; and its sound "weapons/gotcha.wav" (0x00593378), with the times for that.
void CAimComponent::step_laser(float delta) {
    static const StringId kMuzzle("DC_Shot");
    constexpr float kFar = 3000, kBehind = 120, kWaitsMore = 0x1.47ae14p-7f, kSame = 0x1.333334p-2f;
    constexpr int32_t kNear = 0x44AF0000;            // 1400
    CFXComponent* const effects = effects_of(*entity);
    m_since_found = canonical(m_since_found + delta);
    if (action_has(*entity, "Cant Fire")) {
        hide_laser();
        m_laser_waits = kWaitsMore;
        return;
    }
    if (m_laser_waits > 0) {
        m_laser_waits = canonical(m_laser_waits - delta);
        if (m_laser_waits <= 0) {
            m_laser_waits = 0;
            if (effects && m_laser.empty())
                if (HeldEffect* const its = effects->effect(m_laser_effect); its && its->m_object.is_model()) m_laser = m_laser_effect;
            if (HeldEffect* const its = laser(); its && !its->m_object.m_on) effects->switch_on(*its, true, false);
        }
    }
    if (!g_level_shapes) return;
    Space& space = g_level_shapes->m_space;

    Matrix joint = scale_matrix(1, 1, 1);
    CComponent* const model = entity->way(Way::kModelUpdater);
    if (DrawnModel* const drawn = model ? model->drawn_model() : nullptr) drawn->joint_place(kMuzzle, joint);
    const Vector3 muzzle{joint.rows[0][3], joint.rows[1][3], joint.rows[2][3]}, points{joint.rows[0][0], joint.rows[1][0], 0};
    const Vector3 way = scaled(points, canonical(1.0f / canonical(length(points) + 0x1.a36e2ep-14f)));
    Vector3 from = apart(muzzle, scaled(way, kBehind)), end = sum(muzzle, scaled(way, kFar));
    float behind = kBehind;
    NearestTouch at_back(muzzle);
    if (space.test_line(kGeneric | kHittableProp, line(muzzle, from), &at_back)) {
        from = at_back.m_touch.m_contact.m_at;
        behind = length(apart(from, muzzle));
    }
    NearestOfAll touches(from);
    bool hits = space.test_line(kGeneric | kPlayerCollisions | kHittableEnemy | kHittableProp | kHittableEnemyNoAutoaim, line(from, end), &touches);
    const Vector3 at = touches.m_touch.m_contact.m_at;
    const Collider* const struck = hits ? touches.m_touch.m_collider.get() : nullptr;
    end = {hits ? at.x : end.x, hits ? at.y : end.y, from.z};
    if (struck && struck->m_layers & kHittableEnemyNoAutoaim) hits = false;
    HeldEffect* const its = laser();                 // looked for only now, as the lines bring the bounds of what they pass up to date
    if (!its || !its->m_object.m_on) return;

    // Whether it goes to one. One that it touches far away counts only while it is in view.
    const auto touches_one = [&] {
        if (!hits || !struck || struck->m_whose != Whose::kEntitys || !struck->m_part) return false;
        const CEntity* const who = struck->m_part->entity;
        if (!who || !who->way(Way::kAI)) return false;
        const float far = canonical(canonical(touches.m_touch.m_contact.m_share * canonical(kFar + behind)) - behind);
        return plane::whole(far) < kNear || is_partly_on_screen(*who);
    };
    bool finds = false, knows = true;
    if (m_state == AimState::kLocked) {
        finds = !crt::gt_or_nan(canonical(m_near.off - kSame), m_near.off_to) && canonical(m_near.off + kSame) >= m_near.off_to;
    } else if (touches_one()) {
        finds = true;
        m_laser_steps = 0;
    } else {
        knows = ++m_laser_steps % 3 == 0 && (!hits || crt::gt_or_nan(product(apart(at, muzzle), way), 0));
        finds = knows && has_one_near();
    }
    // Left out: that it isn't heard of what the Grapple Beam takes hold of.
    constexpr float kBetween = 0.433f, kNothing = 0.001f;
    const auto hears = [this] {
        static const StringId kFinds("weapons/gotcha.wav");
        sound_of(*entity, kFinds, {.volume = 0.3f, .near = 500, .far = 2000, .pitch = 1});
        m_since_found = 0;
    };
    if (knows && finds != m_laser_finds) {
        m_laser_finds = finds;
        m_found_for = 0;
        const bool is_new = canonical(m_since_found - kNothing) <= 0 && 0 <= canonical(m_since_found + kNothing);
        if (finds && m_lock_on_sound && (is_new || crt::gt_or_nan(m_since_found, kBetween))) hears();
    }
    effects->activate(kFoundEffect, m_laser_finds, false);
    if (m_laser_finds) {
        m_found_for = canonical(m_found_for + delta);
        m_laser_steps = 2;
        if (m_lock_on_sound && crt::gt_or_nan(m_since_found, kBetween)) hears();
    }

    const CTunableAim& looks = CTunableAim::s_tunable;
    const Vector3& first = finds ? looks.locked_color_0 : looks.unlocked_color_0;
    const float alpha = finds ? looks.locked_alpha_0 : looks.unlocked_alpha_0, wide = finds ? looks.locked_scale : looks.unlocked_scale;
    if (HeldEffect* const found = effects->effect(kFoundEffect); found && !found->m_object.is_model() && m_laser_finds) color(*found, 0, first, alpha);
    its->m_object.set_scale({canonical(length(apart(end, from)) - behind), wide, wide});
    color(*its, 0, first, alpha);
    color(*its, 2, finds ? looks.locked_color_2 : looks.unlocked_color_2, 1);
}

}  // namespace msr::game
