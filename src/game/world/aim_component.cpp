#include "game/world/aim_component.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/base/named_values.h"
#include "game/collision/plane.h"
#include "game/engine/game_object.h"
#include "game/graphics/animation_tree.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/gun_component.h"
#include "game/world/samus_movement.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr float kNearly = 0x1.0624dep-10f;           // 0.001

// Angles are compared by their bits, as whole numbers without a sign: from 0 up, then from -0 down.
constexpr uint32_t kSteeplyDown = 0xBF96CBE4;        // -67.5 degrees; more is steeper
constexpr uint32_t kPastDown = 0xBFFB53D2;           // -112.5
uint32_t bits(float x) { return std::bit_cast<uint32_t>(x); }
bool is_up(float angle) { return bits(angle) - 0x3F96CBE5 < 0x6487ED; }              // from 67.5 to 112.5
bool is_front_up(float angle) { return bits(angle) - 0x3EC90FDC <= 0xCDBC08; }       // from 22.5 to 67.5
bool is_front_down(float angle) { return bits(angle) - 0xBEC90FDC <= 0xCDBC08; }
bool is_down(float angle) { return bits(angle) > kSteeplyDown && bits(angle) < kPastDown; }

// From the last value toward the one asked for, faster the farther off it is.
float follow(float last, float asked, float delta) {
    const float off = canonical(std::abs(canonical(last - asked)) * 0.5f);
    const float share = canonical(canonical(0x1.333334p-2f + canonical(off * 0x1.666666p-1f)) * canonical(delta * 24.0f));
    if (plane::whole(share) >= 0x3F800000) return asked;
    if (share < 0) return last;
    return canonical(canonical(canonical(1.0f - share) * last) + canonical(asked * share));
}

}  // namespace

constinit CClass CCharClassAimComponent::s_class = a_class<CCharClassAimComponent, CCharClassComponent>("CCharClassAimComponent");
constinit CClass CAimComponent::s_class = a_class<CAimComponent, CComponent>("CAimComponent");

// @ 0x003A43CC
void CCharClassAimComponent::declare(Declare<CCharClassAimComponent>& d) {
    using C = CCharClassAimComponent;
    d.property<&C::auto_aim_width>("m_fAutoAimWidth", 50.0f);
    d.property<&C::auto_aim_length>("m_fAutoAimLength", 2500.0f);
    d.property<&C::auto_aim_cone_length>("m_fAutoAimConeLength", 210.0f);
    d.property<&C::auto_aim_interp>("m_fAutoAimInterp", 0x1.333334p-1f);
    d.property<&C::lock_on_interp>("m_fAutoAimLockOnInterp", 6.0f);
    d.property<&C::lock_on_prediction>("m_fAutoAimLockOnPredictionTime", 0x1.99999ap-3f);
    d.property<&C::lock_after_dead>("m_fAutoAimLockAfterDeadTime", 0.5f);
    d.field<&C::keeps_front>("m_fMaxTimeMaintainingFront", 0x1.51eb86p-1f);
    d.field<&C::laser_goes_after>("m_fLaserDeactivationTime", 0x1.99999ap-2f);
    d.field<&C::analog_interp>("m_fAnalogModeDefaultInterp", 0x1.f6a7a4p+3f);
    d.field<&C::front_after_shot>("m_fForcedFrontTimeAfterFire", 1.0f);
    d.field<&C::front_after_slant>("m_fForcedFrontTimeAfterDiagonal", 0x1.ccccccp-2f);
    d.field<&C::front_after_second_gun>("m_fForcedFrontTimeAfterSecondaryWeapon", 0x1.ccccccp-2f);
}

// @ 0x002A0B84
void CAimComponent::declare(Declare<CAimComponent>& d) {
    using C = CAimComponent;
    d.field<&C::m_laser_effect>("m_sLaserFX", "lasertarget");
    d.field<&C::m_auto_aim_effect>("m_sAutoAimLaserFX", "lasertargeautoaim");
    d.property<&C::m_auto_aim>("m_bAutoAimActive", true);
    d.property<&C::m_lock_on_sound>("m_bLockOnSoundAllowed", true);
    d.property<&C::m_auto_aim_width>("m_fCurrentAutoAimWidth", 0.0f);
    d.property<&C::m_auto_aim_cone_length>("m_fCurrentAutoAimConeLength", 0.0f);
}

CAimComponent::CAimComponent() { m_hears.m_most = 20; }

CAimComponent::~CAimComponent() {
    if (auto* const heard = entity ? dynamic_cast<CInputComponent*>(entity->way(Way::kInput)) : nullptr) heard->remove(m_hears);
}

const CCharClassAimComponent& CAimComponent::settings_of_it() const {
    static const CCharClassAimComponent kPlain;
    return settings && is_a(*settings, &CCharClassAimComponent::s_class) ? static_cast<const CCharClassAimComponent&>(*settings) : kPlain;
}

// Left out: the free aim's speed (+0x11C).
void CAimComponent::take_settings(CCharClassComponent* settings, bool its_own) {
    CComponent::take_settings(settings, its_own);
    m_auto_aim_cone_length = settings_of_it().auto_aim_cone_length;
    m_auto_aim_width = settings_of_it().auto_aim_width;
}

// Left out: it hears her gun too (0x002AA634).
void CAimComponent::prepare() {
    auto* const heard = dynamic_cast<CInputComponent*>(entity->way(Way::kInput));
    if (heard && m_hears.m_part) heard->remove(m_hears);
    if (heard) heard->add(m_hears);
    m_hears.m_part = this;
}

void CAimComponent::renew() {
    CComponent::renew();
    forget();
}

// Left out: the target that it aims at by itself, and that the usual state is asked for.
void CAimComponent::forget() {
    m_x = m_y = m_length = m_angle = 0;
    m_free_x = m_free_y = m_smooth_x = m_smooth_y = m_last_x = m_last_y = 0;
    m_direction = kAimNone;
    m_holds = false;
    m_since_shot = -1;
    m_front_seconds = 0;
    m_lets_front_go = false;
    m_laser_waits = 0;
}

// Left out: which state is wanted (0x002A2010), so that of the states' steps (0x006A6388) only the usual one's comes, 0x0029F228.
void CAimComponent::step(float delta) {
    CComponent::step(delta);
    hear_input(delta);
    if (m_since_shot >= 0) {
        const float goes_after = settings_of_it().laser_goes_after;
        const bool before = m_since_shot < goes_after;
        m_since_shot = canonical(m_since_shot + delta);
        if (before && goes_after <= m_since_shot) m_laser_waits = kNearly;
    }
    if (m_front_seconds > 0) {
        const float left = canonical(m_front_seconds - delta);
        m_front_seconds = left > 0 ? left : 0;
    }
    if (m_state == AimState::kUsual) find_direction();
    m_lets_front_go = false;
}

// Of the messages only those of something held count. Without an input part, or while it hears nothing, they are dropped.
void CAimComponent::hear_input(float delta) {
    const bool held = m_holds;
    m_holds = false;
    m_free_x = m_free_y = m_smooth_x = m_smooth_y = 0;
    const auto* const stick = dynamic_cast<const PlayerStick*>(entity->way(Way::kInput));
    if (stick) {
        const StickNow now = stick->stick();
        m_x = now.x, m_y = now.y, m_length = now.length;
        if (entity->place.angles().y < 0) m_x = -m_x;
    }
    const bool at_rest = canonical(m_length - kNearly) <= 0 && canonical(m_length + kNearly) >= 0;
    m_angle = at_rest ? 0 : crt::f32_atan2(m_y, m_x);
    const auto* const input = dynamic_cast<const CInputComponent*>(stick);
    if (!stick || (input && input->is_input_ignored())) return m_hears.m_messages.clear();
    for (const PlayerActionMessage& each : m_hears.m_messages) {
        if (each.event != InputEvent::kHeld) continue;
        if (each.action == PlayerAction::kAimX) m_free_x = each.value;
        else if (each.action == PlayerAction::kAimY) m_free_y = each.value;
        else if (each.action == PlayerAction::kAim) m_holds = true;
    }
    m_hears.m_messages.clear();
    m_smooth_x = m_last_x = follow(m_last_x, m_free_x, delta);
    m_smooth_y = m_last_y = follow(m_last_y, m_free_y, delta);
    if (held && !m_holds && g_game) m_let_go_at = g_game->m_game_time;
}

// Left out: kind 111, which lets go of a locked target.
void CAimComponent::happened(int16_t kind, NamedValues* arguments) {
    static const StringId kTime("Time");
    if (kind == 179) m_lets_front_go = true;
    if (kind != 3) return;
    if (arguments) arguments->get(kTime.hash(), &m_front_seconds);
    if (m_front_seconds > 0 && m_direction == kAimNone) m_direction = kAimFront;
}

void CAimComponent::find_direction() {
    if (m_state == AimState::kOff) return;
    uint8_t now = kAimNone;
    if (entity->way(Way::kSamusMovement)) {
        now = direction();
        const auto* const gun = dynamic_cast<const CGunComponent*>(entity->way(Way::kGun));
        if ((now == kAimFrontUp || now == kAimFrontDown) && action_has(*entity, "Ignore Aim Blend To Default"))
            m_front_seconds = settings_of_it().front_after_slant;
        else if (now != kAimFrontUp && now != kAimFrontDown && gun && gun->uses_second())
            m_front_seconds = settings_of_it().front_after_second_gun;
    }
    m_direction = now;
}

// An action may name the direction itself. Left out: the end of it, for the Grapple Beam as the gun in use.
uint8_t CAimComponent::direction() const {
    static const StringId kForced("Force Aim Direction"), kDirection("Direction");
    const auto* const movement = dynamic_cast<const CSamusMovement*>(entity->way(Way::kSamusMovement));
    const CAnimationComponent* const its = animation_of(*entity);
    if (!movement || !its || !its->m_tree) return kAimNone;
    if (const ActionCall::Span* const span = its->m_tree->tag(kForced)) {
        int32_t forced = 0;
        if (span->arguments) span->arguments->get(kDirection.hash(), &forced);
        return static_cast<uint8_t>(forced);
    }
    return direction_by_stick(*movement);
}

// In the air up and down stay until another direction is asked for.
uint8_t CAimComponent::direction_by_stick(const CSamusMovement& movement) const {
    if (movement.stands_up_by_stick()) return kAimFront;
    const bool hangs = action_has(*entity, "Hang"), in_air = movement.in_air;
    const uint8_t kept = in_air && (m_direction == kAimDown || m_direction == kAimUp) ? m_direction : uint8_t(kAimNone);
    // While she hangs and climbs she can't aim down.
    const auto checked = [&](uint8_t to) { return hangs && to == kAimDown && action_has(*entity, "Climbing") ? uint8_t(kAimFront) : to; };
    const bool pushed = canonical(m_length - kNearly) <= 1.0f && 1.0f <= canonical(m_length + kNearly);
    if (pushed && hangs) {
        if (std::bit_cast<int32_t>(m_angle) <= 0x3F96CBE4 && bits(m_angle) <= kSteeplyDown) return kAimFront;
        return checked(bits(m_angle) - 0xBF96CBE5 < 0x6487ED ? uint8_t(kAimDown) : is_up(m_angle) ? uint8_t(kAimUp) : kept);
    }
    if ((in_air || hangs) && is_down(m_angle)) return checked(kAimDown);
    if (is_up(m_angle)) return kAimUp;
    if (is_front_up(m_angle)) return kAimFrontUp;
    if (is_front_down(m_angle)) return kAimFrontDown;
    if (pushed) return counts_as_front(movement) ? uint8_t(kAimFront) : kept;
    const bool was_front = m_direction == kAimFront || m_direction == kAimFrontUp || m_direction == kAimFrontDown;
    return was_front && action_has(*entity, "Ignore Aim Blend To Default") ? uint8_t(kAimFront) : checked(kept);
}

// The stick is pushed ahead. Left out: a number of the game's (+0x124) that isn't known; while it is above 0 it always does.
bool CAimComponent::counts_as_front(const CSamusMovement& movement) const {
    const auto* const gun = dynamic_cast<const CGunComponent*>(entity->way(Way::kGun));
    if (gun && (gun->mC8 || gun->uses_second())) return true;
    if (movement.in_air && !action_has(*entity, "Spin Jump")) return true;
    if (!action_has(*entity, "Ignore Aim Blend To Default") || m_direction == kAimNone) return false;
    if (m_since_shot >= 0 && m_since_shot < settings_of_it().front_after_shot) return true;
    return m_front_seconds > 0 || !m_lets_front_go;
}

}  // namespace msr::game
