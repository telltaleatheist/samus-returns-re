#include "game/world/aim_component.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/base/named_values.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_presets.h"
#include "game/camera/melee_camera.h"
#include "game/collision/plane.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/math/directions.h"
#include "game/math/angles.h"
#include "game/math/matrix.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/frozen_component.h"
#include "game/world/gun_component.h"
#include "game/world/life_component.h"
#include "game/world/model_joint.h"
#include "game/world/queen_ai.h"
#include "game/world/samus_movement.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr float kNearly = 0x1.0624dep-10f;           // 0.001

// Angles are compared by their bits, as whole numbers without a sign: from 0 up, then from -0 down.
constexpr uint32_t kSteeplyDown = 0xBF96CBE4;        // -67.5 degrees; more is steeper
constexpr uint32_t kPastDown = 0xBFFB53D2;           // -112.5
uint32_t bits(float x) { return std::bit_cast<uint32_t>(x); }

constexpr float kTurn = 0x1.921fb6p+2f, kQuarter = 0x1.921fb6p+0f;

float sign(float x) { return static_cast<float>((x > 0) - (x < 0)); }

// In the air, hanging, crouching and standing. In each its time is the angle, a whole turn from its start to its end.
const StringId kFreeActions[] = {StringId("fallanalog"), StringId("hanganalog"), StringId("crouchanalogwide"), StringId("relaxanalogwide")};

// From where she aims in each at what she is locked on, as she looks to the right. @ 0x0077B7E8, not in this order
constexpr Vector3 kGunAt[] = {{-0x1.fef1aap+4f, 0x1.14b02p+4f, 0x1.438106p+4f}, {0x1.258938p+5f, 0x1.a4f5c2p+3f, -0x1.61b646p+4f}, {-0x1.636042p+4f, -0x1.39d0e6p+5f, 0x1.e5e354p+0f},
    {-0x1.c3999ap+4f, 0x1.5c6666p+4f, -0x1.bd581p+3f}};

const StringId& free_action(const CEntity& samus) {
    const auto* const movement = dynamic_cast<const CMovementComponent*>(samus.way(Way::kMovement));
    if (movement && movement->in_air) return kFreeActions[0];
    if (!samus.way(Way::kSamusMovement)) return kFreeActions[3];
    return kFreeActions[action_has(samus, "Hang") ? 1 : action_has(samus, "Crouch") ? 2 : 3];
}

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

void CAimComponent::take_settings(CCharClassComponent* settings, bool its_own) {
    CComponent::take_settings(settings, its_own);
    m_auto_aim_cone_length = settings_of_it().auto_aim_cone_length;
    m_auto_aim_width = settings_of_it().auto_aim_width;
    m_free_speed = settings_of_it().analog_interp;
}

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

void CAimComponent::forget() {
    m_x = m_y = m_length = m_angle = 0;
    m_free_x = m_free_y = m_smooth_x = m_smooth_y = m_last_x = m_last_y = 0;
    m_direction = kAimNone;
    m_holds = false;
    m_since_shot = -1;
    m_front_seconds = 0;
    m_lets_front_go = false;
    m_laser_waits = 0;
    m_near.off = m_near.off_to = 0;
    m_takes_hold = false;
    m_locked_for = 0;
    m_wanted = AimState::kUsual;
    if (!m_steps) to_wanted();
}

void CAimComponent::step(float delta) {
    CComponent::step(delta);
    hear_input(delta);
    ask_for_state();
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
    step_state(delta);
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

void CAimComponent::happened(int16_t kind, NamedValues* arguments) {
    static const StringId kTime("Time");
    if (kind == 179) m_lets_front_go = true;
    if (kind == 111 && m_state != AimState::kLocked && m_locked_on) let_go_when_hurt();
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

// An action may name the direction itself. With none, she aims ahead while the Grapple Beam is out.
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
    if (const uint8_t asked = direction_by_stick(*movement); asked != kAimNone) return asked;
    const auto* const guns = dynamic_cast<const CGunComponent*>(entity->way(Way::kGun));
    const auto* const grapple = guns ? dynamic_cast<const CGrappleBeamGun*>(guns->m_gun) : nullptr;
    return grapple && grapple->holds_laser() ? kAimFront : kAimNone;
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

// The stick is pushed ahead. In water it always does.
bool CAimComponent::counts_as_front(const CSamusMovement& movement) const {
    const auto* const gun = dynamic_cast<const CGunComponent*>(entity->way(Way::kGun));
    if (gun && (gun->mC8 || gun->uses_second())) return true;
    if (movement.in_air && !action_has(*entity, "Spin Jump")) return true;
    if (g_game && g_game->m_waters > 0) return true;
    if (!action_has(*entity, "Ignore Aim Blend To Default") || m_direction == kAimNone) return false;
    if (m_since_shot >= 0 && m_since_shot < settings_of_it().front_after_shot) return true;
    return m_front_seconds > 0 || !m_lets_front_go;
}

bool CAimComponent::may_lock() const {
    const auto* const life = m_locked_on ? dynamic_cast<const CLifeComponent*>(m_locked_on->way(Way::kLife)) : nullptr;
    return life && !crt::gt_or_nan(life->m_dead_for, settings_of_it().lock_after_dead);
}

// Her stick ends it when it points elsewhere, and so does what it struck once it acts again, but not while that is frozen.
AimState CAimComponent::wanted_when_locked(bool anew) const {
    constexpr float kLeast = 0x1.99999ap-4f, kFar = 0x1.333334p-2f;
    const float off = m_near.off;
    const AimState other = m_holds && (plane::whole(off) <= 0x3FC90FDB || plane::whole(off) >= 0x4096CBE4) ? AimState::kFree : AimState::kUsual;
    if (!anew && !action_has(*entity, "Analog Aim")) return AimState::kUsual;
    const CEntity* const who = m_locked_on.get();
    if (!who) return other;
    const auto* const input = dynamic_cast<const CInputComponent*>(entity->way(Way::kInput));
    const auto pushed = [](float to) { return crt::gt_or_nan(canonical(to - kLeast), 0) || crt::lt_or_nan(canonical(to + kLeast), 0); };
    if (input && (pushed(input->m_x) || pushed(input->m_y))) {
        if (!m_holds) return AimState::kUsual;
        AutoAim now;
        float asked = asked_angle(now, true);
        if (asked < 0) asked = canonical(asked + kTurn);
        asked = nearest_turn(asked, m_free_angle);
        if (crt::gt_or_nan(canonical(asked - kFar), m_free_angle) || crt::lt_or_nan(canonical(asked + kFar), m_free_angle)) return AimState::kFree;
    }
    const auto* const life = dynamic_cast<const CLifeComponent*>(who->way(Way::kLife));
    if (life && !(life->m_dead_for > settings_of_it().lock_after_dead)) {
        if (life->m_state == CLifeComponent::State::kDead || !who->way(Way::kAnimation)) return AimState::kNone;
        if (action_has(*who, "Crazy") || action_has(*who, "Can Be Grabbed") || is_frozen(*who)) return AimState::kNone;
    }
    return other;
}

// The state that comes next, or none for the one there is. An action may say "Ignore Aim".
AimState CAimComponent::wanted_state(AimState in, bool anew) const {
    if (in == AimState::kOff) return AimState::kNone;
    const CAnimationComponent* const its = animation_of(*entity);
    if (!its) return AimState::kNone;
    if (action_has(*entity, "Ignore Aim")) return AimState::kUsual;
    if (in == AimState::kLocked) return wanted_when_locked(anew);
    if (may_lock() && (in == AimState::kFree || its->may_play(free_action(*entity), 0))) return AimState::kLocked;
    if (!m_holds) return AimState::kUsual;
    if (in == AimState::kFree) return action_has(*entity, "Analog Aim") ? AimState::kNone : AimState::kUsual;
    return its->may_play(free_action(*entity), 0) ? AimState::kFree : AimState::kUsual;
}

// A lock that wouldn't last isn't begun, or ends again at once.
void CAimComponent::ask_for_state() {
    const AimState to = wanted_state(m_state, false);
    if (to == AimState::kNone || to == m_state) return;
    m_wanted = to;
    if (!m_steps) to_wanted();
    if (to != AimState::kLocked) return;
    const AimState then = wanted_state(AimState::kLocked, true);
    if (then == AimState::kNone || then == m_state) return;
    let_go_when_hurt();
    m_wanted = then;
    if (!m_steps) to_wanted();
}

void CAimComponent::let_go_when_hurt() {
    if (auto* const gun = dynamic_cast<CGunComponent*>(entity->way(Way::kGun))) gun->fire_nothing(), gun->mAC = false;
    lock_on(nullptr);
}

void CAimComponent::turn_off(bool off) {
    m_wanted = off ? AimState::kOff : m_holds ? AimState::kFree : AimState::kUsual;
    if (!m_steps) to_wanted();
}

void CAimComponent::to_wanted() {
    const AimState to = m_wanted, before = m_state;
    if (to != AimState::kNone && to != before) {
        if (before == AimState::kFree) m_takes_hold = false;
        if (before == AimState::kFree && to != AimState::kLocked) end_free();   // 0x0029EC08
        if (before == AimState::kLocked) end_locked(to);
        m_state = to;
        if (to == AimState::kFree) begin_free();
        if (to == AimState::kLocked) begin_locked(before);
    }
    m_wanted = AimState::kNone;
}

// A step may ask for another state, whose step comes at once then, up to ten in all.
void CAimComponent::step_state(float delta) {
    m_steps = true;
    if (m_wanted != AimState::kNone) to_wanted();
    for (int i = 0; i < 10; ++i) {
        if (m_state == AimState::kUsual) find_direction(), ask_for_state();   // 0x0029F228
        else if (m_state == AimState::kFree) step_free(delta);
        else if (m_state == AimState::kLocked) step_locked(delta);
        else ask_for_state();                                                  // 0x002A200C
        if (m_wanted == AimState::kNone) break;
        to_wanted();
    }
    m_steps = false;
}

void CAimComponent::begin_free() {
    m_near.off = 0;
    m_closed[0] = m_closed[1] = {};
    m_closed_speed = 0x1.921fb6p+0f;
    CAnimationComponent* const its = animation_of(*entity);
    const auto* const gun = dynamic_cast<const CGunComponent*>(entity->way(Way::kGun));
    const StringId& action = free_action(*entity);
    if (its && its->play(action, gun && gun->mAC ? 0.0f : -1.0f)) {
        const Action* const now = its->action_in("Top");
        if (now && action == kFreeActions[1]) {   // hanging: the angles of its frames 45 to 75. FIX (A): the original reads through null
            const float frames = static_cast<float>(static_cast<int32_t>(now->frames));
            m_closed[0] = {canonical(0x1.1abe4cp+8f / frames), canonical(0x1.d73d2ap+8f / frames)};
            m_closed_speed = kTurn;
        }
        its->hold(true);
        if (now) m_laser_waits = canonical(now->m14 + 0x1.111112p-5f);
        m_since_shot = settings_of_it().laser_goes_after;
    }
    m_side = side_of_motion() > 0 ? kQuarter : -kQuarter;
    m_free_angle = asked_angle(m_near, false);
}

void CAimComponent::step_free(float delta) {
    find_direction();
    m_free_speed = canonical(m_free_speed + canonical(delta * kTurn));
    if (settings_of_it().analog_interp < m_free_speed) m_free_speed = settings_of_it().analog_interp;
    turn_to(asked_angle(m_near, false), delta);
    step_laser(delta);
    ask_for_state();
}

// Her body goes back to what it does without.
void CAimComponent::end_free(bool was_locked) {
    static const StringId kInvert("fallanaloginvert"), kFall("fall"), kHangEnd("hangaimend"), kCrouchEnd("crouchshot"), kRelaxEnd("relaxshot"),
        kCrouchUnlocked("crouchshotend"), kRelaxUnlocked("relaxshotend");
    CAnimationComponent* const its = animation_of(*entity);
    if (its) its->hold(false);
    hide_laser();
    if (!its) return;
    if (!action_has(*entity, "Analog Aim")) return;
    auto* const samus = dynamic_cast<CSamusMovement*>(entity->way(Way::kSamusMovement));
    if (!samus) return;   // FIX (A): the original reads through null
    look_by_stick(false);
    const float faces = entity->place.angles().y;
    const bool turns = (plane::whole(faces) > 0x3FC00000 && samus->look.x < 0) || (bits(faces) > 0xBFC00000 && samus->look.x > 0);
    const Action* const now = its->action_in("FullBody");
    if (now && now->name == kFreeActions[0] && std::bit_cast<int32_t>(m_free_angle) > 0x3FC90FDB && sign(samus->look.x) != sign(m_side))
        its->play(kInvert, 0, 0x409);
    bool keeps_angles = false;
    if (samus->in_air) its->play(kFall, -1, kOnlyAfter);
    else if (action_has(*entity, "Hang")) keeps_angles = its->play(kHangEnd, -1, kOnlyAfter);
    else if (turns) keeps_angles = samus->start_turn(true);
    else if (action_has(*entity, "Crouch")) its->play(was_locked ? kCrouchUnlocked : kCrouchEnd, -1, kOnlyAfter);
    else its->play(was_locked ? kRelaxUnlocked : kRelaxEnd, -1, kOnlyAfter);
    if (keeps_angles) return entity->face(entity->place.angles());
    entity->face({0, samus->look.x > 0 ? kQuarter : -kQuarter, 0});
}

bool CAimComponent::turn_over() {
    static const StringId kOver[] = {StringId("relaxanalogwideinvert"), StringId("crouchanalogwideinvert"), StringId("fallanaloginvert")};
    if (bits(m_free_angle) - 0x3FC90FDC >= 0xBCFAB6) return false;   // between a quarter of a turn and two thirds
    const auto* const samus = dynamic_cast<const CSamusMovement*>(entity->way(Way::kMovement));
    CAnimationComponent* const its = animation_of(*entity);
    if (!samus || !its || samus->look.x == sign(entity->place.angles().y)) return false;
    const auto plays = [its](const StringId& name) {
        const Action *const now = its->action_in("FullBody"), *const before = its->action_before("FullBody");
        return (now && now->name == name) || (before && before->name == name);
    };
    const int which = plays(kFreeActions[3]) ? 0 : plays(kFreeActions[2]) ? 1 : plays(kFreeActions[0]) ? 2 : 3;
    return which < 3 && its->play(kOver[which], 0, 0x409);
}

float CAimComponent::side_of_motion() const {
    const CAnimationComponent* const its = animation_of(*entity);
    if (!entity->way(Way::kSamusMovement) || !its || !its->mA8) return entity->place.angles().y > 0 ? 1.0f : -1.0f;
    return crt::lt_or_nan(product(entity->place.matrix(), its->m_motion).rows[0][2], 0) ? -1.0f : 1.0f;
}

void CAimComponent::begin_locked(AimState before) {
    m_locked_for = 0, m_shots = 0;
    if (before != AimState::kFree) begin_free();
    change_laser(m_auto_aim_effect);
    aim_at_locked(-1.0f, false);
}

void CAimComponent::end_locked(AimState next) {
    m_takes_hold = false;
    lock_on(nullptr);
    if (next != AimState::kFree) end_free(true);
    if (auto* const gun = dynamic_cast<CGunComponent*>(entity->way(Way::kGun))) gun->fire_nothing();
    change_laser(m_laser_effect);
    m_locked_for = 0, m_shots = 0;
}

// The charge that her blow gave her goes when she doesn't fire it. Left out: the gun's +0xD8.
void CAimComponent::step_locked(float delta) {
    m_locked_for = canonical(m_locked_for + delta);
    auto* const gun = dynamic_cast<CGunComponent*>(entity->way(Way::kGun));
    const float stays = gun && gun->m_charge_locked_seconds > 0 ? gun->m_charge_locked_seconds : 0x1.99999ap-2f;
    if (m_shots == 0 && m_locked_for > stays && gun && gun->m_charge_stays) gun->fire_nothing();
    find_direction();
    m_free_speed = canonical(m_free_speed + canonical(delta * kTurn));
    if (settings_of_it().analog_interp < m_free_speed) m_free_speed = settings_of_it().analog_interp;
    aim_at_locked(delta, false);
    step_laser(delta);
    ask_for_state();
}

void CAimComponent::aim_at_locked(float delta, bool ahead) {
    CEntity* const who = m_locked_on.get();
    if (!who) return;
    m_near.who = m_locked_on;
    place_cone(0, m_near);
    m_near.target_at = who->place.place();
    const auto* const ai = dynamic_cast<const CAIComponent*>(who->way(Way::kAI));
    if (ai && ai->own() && !ai->own()->m_lock_node.empty()) place_of_joint(*who, ai->own()->m_lock_node, &m_near.target_at);
    if (ahead) place_ahead(*who);
    m_near.off_to = off_to_target(m_near, 0);
    if (crt::lt_or_nan(delta, 0)) m_near.off = m_near.off_to;
    else turn_off(m_near, delta, settings_of_it().lock_on_interp);
    m_near.asked = out_of_closed(canonical(m_near.off + 0.0f));
    turn_to(m_near.asked, delta);
}

// As far as its action still goes, unless that one repeats.
void CAimComponent::place_ahead(CEntity& who) {
    constexpr float kLeast = 0x1.99999ap-4f;
    const CAnimationComponent* const its = animation_of(who);
    if (!its || !action_has(who, "Flying")) return;
    const Action* const now = its->action_in("FullBody");
    if (!now || now->m04 == Action::kRepeats) return;
    const float at = its->m_tree->named(StringId("FullBody"))->nodes[0]->m_playing.m10;
    float until = canonical(settings_of_it().lock_on_prediction + at);
    if (until > now->seconds) until = now->seconds;
    const float more = canonical(until - at);
    if (!crt::gt_or_nan(canonical(more - kLeast), 0) && !crt::lt_or_nan(canonical(more + kLeast), 0)) return;
    const Matrix moves = its->motion(at, more, now, true, true, kMotionPlace);
    const Vector3 by = msr::turned(turn_by(who.place.angles()), {moves.rows[0][3], moves.rows[1][3], moves.rows[2][3]});
    m_near.target_at = {canonical(m_near.target_at.x + by.x), canonical(m_near.target_at.y + by.y), canonical(m_near.target_at.z + by.z)};
}

// From her place in an action that isn't one of the free aim's.
float CAimComponent::off_to_target(const AutoAim& it, float angle) const {
    if (!it.who) return 0;
    Vector3 gun{0, 0, 0};
    for (const int i : {0, 3, 2, 1})
        if (plays_action(*entity, kFreeActions[i].c_str())) { gun = kGunAt[i]; break; }
    const bool left = entity->place.angles().y < 0;
    const Vector3 from = entity->place.place();
    const auto part = [](float to, float at, float more) { return canonical(to - canonical(at + more)); };
    const Vector3 way{part(it.target_at.x, from.x, left ? -gun.x : gun.x), part(it.target_at.y, from.y, gun.y), part(it.target_at.z, from.z, gun.z)};
    const float squared = canonical(canonical(canonical(way.x * way.x) + canonical(way.y * way.y)) + canonical(way.z * way.z));
    const float share = canonical(1.0f / canonical(std::sqrt(squared) + 0x1.a36e2ep-14f));
    const float x = canonical(way.x * share), y = canonical(way.y * share);
    float there = crt::f32_atan2(y, left ? -x : x);
    if (there < 0) there = canonical(there + kTurn);
    return within_half_turn(canonical(there - angle));
}

// The way up is the shorter one when it is down by more than half a turn; the other way it isn't looked at.
void CAimComponent::turn_off(AutoAim& it, float delta, float speed) {
    float to = it.off_to;
    if (delta < 0) it.off = to;
    else {
        if (plane::whole(canonical(to - it.off)) > 0x40490FDB) to = canonical(to - kTurn);
        const float by = canonical(speed * delta);
        if (it.off < to) it.off = canonical(it.off + by), it.off = it.off > to ? to : it.off;
        else if (it.off > to) it.off = canonical(it.off - by), it.off = it.off > to ? it.off : to;
    }
    it.off = within_half_turn(it.off);
}

// An angle in a closed stretch goes to the end that is nearer.
float CAimComponent::out_of_closed(float angle) const {
    for (const AimStretch& each : m_closed) {
        if (!(each.from >= 0 && each.to >= 0)) continue;
        const float middle = canonical(each.from + canonical(canonical(each.to - each.from) * 0.5f));
        if (each.from < angle && angle < middle) angle = each.from;
        else if (angle >= middle && angle < each.to) angle = each.to;
    }
    return angle;
}

// The shorter way round. Near a closed stretch it goes at that one's speed, and where that would end in it, it does so too.
void CAimComponent::turn_to(float angle, float delta) {
    constexpr float kNear = 0x1.921fb6p-2f;
    const float to = nearest_turn(angle, m_free_angle), now = m_free_angle;
    const auto within = [&](float at, float more) {
        for (const AimStretch& each : m_closed) {
            const float from = canonical(each.from - more), end = canonical(each.to + more);
            if (from >= 0 && end >= 0 && from < at && at < end) return true;
        }
        return false;
    };
    if (now < to || now > to) {
        const float way = now < to ? 1.0f : -1.0f;
        const auto toward = [&](float speed) {
            if (delta < 0) return to;
            const float next = canonical(now + way * canonical(speed * delta));
            return (now < to ? to < next : next < to) ? to : next;
        };
        const float slow = within(to, kNear) ? toward(m_closed_speed) : -1.0f;
        if (within(to, kNear) && within(slow, 0)) m_free_angle = slow, m_free_speed = m_closed_speed;
        else m_free_angle = toward(settings_of_it().analog_interp);
    }
    m_free_angle = within_half_turn(m_free_angle);
    if (m_free_angle < 0) m_free_angle = canonical(m_free_angle + kTurn);
    CAnimationComponent* const its = animation_of(*entity);
    if (const Action* const top = its ? its->action_in("Top") : nullptr)   // FIX (A): the original reads through null
        its->set_time(canonical(canonical(top->seconds * 0x1.45f306p-3f) * m_free_angle), false);
    look_by_stick(true);
}

namespace {
Vector3 way_to(const CEntity& from, const CEntity& to) {
    const Vector3 there = to.place.place(), here = from.place.place();
    return one_long({canonical(there.x - here.x), canonical(there.y - here.y), canonical(there.z - here.z)});
}
}  // namespace

// On the Queen, whose mouth it takes hold of, the Grapple Beam is chosen for her.
void CAimComponent::lock_on(CEntity* who, bool with_camera) {
    static const StringId kGrapple("grapplebeam");
    m_locked_on = EntityHandle(who);
    const auto* const ai = who ? dynamic_cast<const CAIComponent*>(who->way(Way::kAI)) : nullptr;
    auto* const guns = dynamic_cast<const CQueenAIComponent*>(ai) ? dynamic_cast<CGunComponent*>(entity->way(Way::kGun)) : nullptr;
    if (guns) guns->choose(kGrapple, GunChosenBy::kLock, guns->mDA);   // FIX (A): the original reads through null without the part
    if (!with_camera || !ai || !ai->own() || !ai->own()->m_melee_camera) return;
    if (CCameraComponent* const camera = game_camera(game_entities())) camera->play_melee(*who, way_to(*entity, *who), ai->own()->m_melee_camera_for, ai->own()->m_melee_camera_z);
}

// The Grapple Beam doesn't shake the camera.
void CAimComponent::about_to_fire(const CGun& gun) {
    if (!m_auto_aim) return;
    if (m_state == AimState::kFree) {
        float angle = asked_angle(m_near, true);
        if (angle < 0) angle = canonical(angle + kTurn);
        turn_to(m_near.asked = out_of_closed(angle), -1.0f);
    }
    if (m_state != AimState::kLocked) return;
    aim_at_locked(-1.0f, true);
    const CEntity* const who = m_locked_on.get();
    const auto* const ai = who ? dynamic_cast<const CAIComponent*>(who->way(Way::kAI)) : nullptr;
    if (!ai || !ai->own() || !ai->own()->m_melee_camera) return;
    const CCameraComponent* const camera = game_camera(game_entities());
    auto* const melee = camera ? dynamic_cast<CMeleeCameraCtrl*>(camera->first()) : nullptr;
    if (!melee) return;
    melee->m_no_shot = false;                        // 0x002F3FEC
    if (dynamic_cast<const CGrappleBeamGun*>(&gun)) return;
    shake_camera(StringId("MELEE_COUNTER"), way_to(*entity, *who));
}

void CAimComponent::gun_fired() {
    m_since_shot = 0;
    hide_laser();
    if (m_state == AimState::kLocked) ++m_shots;
    if (m_direction == kAimNone) m_direction = kAimFront;
}

void CAimComponent::direct_shot(uint8_t aims, Vector3* direction) const {
    static const StringId kTop("Top"), kMuzzle("DC_Shot");
    constexpr float kSlant = 0x1.6a09e6p-1f;
    static constexpr Vector3 kWays[] = {{1, 0, 0}, {0, 1, 0}, {kSlant, kSlant, 0}, {1, 0, 0}, {kSlant, -kSlant, 0}, {0, -1, 0}};
    const CAnimationComponent* const its = animation_of(*entity);
    if (its && action_has(*entity, "Use DC_Shot Orientation")) {
        const AnimationTree::Named* const top = its->m_tree ? its->m_tree->named(kTop) : nullptr;
        const bool there = top && !top->nodes.empty();
        Matrix joint;
        if (its->joint_in(there ? top->nodes[0]->m_playing.m10 : -1.0f, there ? top->nodes[0]->m_playing.m28 : nullptr, kMuzzle, &joint))
            *direction = {joint.rows[0][0], joint.rows[1][0], joint.rows[2][0]};
    } else {
        const bool ahead = entity->way(Way::kSamusMovement) && action_has(*entity, "Hang") && !action_has(*entity, "Climbing");
        *direction = kWays[ahead || aims > kAimDown ? 0 : aims];
        if (entity->place.angles().y < 0) direction->x = -direction->x;
        if (!its) return;
    }
    if (action_has(*entity, "Invert Aim")) direction->x = -direction->x;
}

// With the stick to neither side she looks ahead, or on as she does.
void CAimComponent::look_by_stick(bool else_ahead) const {
    auto* const movement = dynamic_cast<CMovementComponent*>(entity->way(Way::kMovement));
    if (!movement || (m_x == 0 && !else_ahead)) return;
    movement->look = {m_x == 0 ? sign(m_side) : m_side > 0 ? sign(m_x) : -sign(m_x), 0, 0};
}

}  // namespace msr::game
