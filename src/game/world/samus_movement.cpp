#include "game/world/samus_movement.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <span>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/collision/edges.h"
#include "game/collision/find_contact.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/shared_effects.h"
#include "game/reflection/declare.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/actor_class.h"
#include "game/world/animation_component.h"
#include "game/world/audio_component.h"
#include "game/world/ball_movement.h"
#include "game/world/blocks.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/aim_component.h"
#include "game/world/fx_component.h"
#include "game/world/gun_component.h"
#include "game/world/held_player.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"
#include "game/world/player_change.h"
#include "game/world/player_in_water.h"
#include "game/world/script_component.h"
#include "game/world/inventory_component.h"

namespace msr::game {

using crt::canonical;
using plane::near;
using plane::whole;
using plane::xy;

namespace {

const StringId& screw_sound() { static const StringId its("actors/samus/screwattack_init_01.wav"); return its; }
const StringId& other_screw_sound() { static const StringId its("actors/samus/screwattack_init_02.wav"); return its; }

constexpr float kHerGravity = 3700.0f;               // from 0x005AA000, unless an action says otherwise
constexpr float kFlattest = -0.3f;                   // from 0x002C7530, 0x002C981C, 0x002CB2E4
constexpr int32_t kHardly = 0x34000000;              // 1.2e-7
constexpr int32_t kStraight = 0x3F7FFFFE;            // nearly 1

float dot(const Vector3& a, const Vector3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vector3 plus(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
Vector3 times(const Vector3& a, float by) { return {canonical(a.x * by), canonical(a.y * by), canonical(a.z * by)}; }
void lose(Vector3& speed, const Vector3& toward, float into) { speed = plus(speed, times(toward, -into)); }
Matrix at_place(const Vector3& place) { return place_and_scale(place, {1, 1, 1}); }   // @ 0x001D0108
float sign(float of) { return static_cast<float>((of > 0) - (of < 0)); }

// The whole speed gets smaller until no more than `most` of it goes along that direction; none is left if it goes against it. @ 0x00544D9C
Vector3 within(float most, const Vector3& speed, Vector3 along) {
    if (most < 0) most = -most, along = {-along.x, -along.y, -along.z};
    const float goes = canonical(dot(speed, along));
    if (near(goes, 0, 0x1.0624dep-10f)) return speed;
    const float may = goes > 0 ? (crt::lt_or_nan(goes, most) ? goes : most) : 0;
    return times(speed, canonical(may / goes));
}

// What is met at the thing's box, at its right or left end or at its upper or lower one, whichever the direction says: how far that is from the end.
float from_end(const Vector2& direction, const Vector2& middle, const Vector2& half, const Vector2& at) {
    if (whole(direction.x) >= kStraight) return canonical(at.x - canonical(middle.x - half.x));
    if (plane::whole_less(direction.x) >= kStraight) return canonical(canonical(middle.x + half.x) - at.x);
    if (whole(direction.y) >= kStraight) return canonical(at.y - canonical(middle.y - half.y));
    if (plane::whole_less(direction.y) >= kStraight) return canonical(canonical(middle.y + half.y) - at.y);
    return 0x1.fffffep127f;                          // neither
}

// Something level or upright is met within half a unit of the end of the thing's box, or past it. @ 0x002DEE30
bool is_at_end(const Touch& touch, const Vector2& middle, const Vector2& half) {
    const Vector3 &normal = touch.m_contact.m_normal, &at = touch.m_contact.m_at;
    const auto close = [](float middle_of, float half_of, float place) {
        return middle_of + half_of - place < 0.5f || place - (middle_of - half_of) < 0.5f;
    };
    if (whole(std::abs(normal.y)) >= kStraight) return close(middle.x, half.x, at.x);
    return whole(std::abs(normal.x)) >= kStraight && close(middle.y, half.y, at.y);
}

}  // namespace

constinit CClass CSamusMovement::s_class = a_class<CSamusMovement, CPlayerMovement>("CSamusMovement");

// @ 0x002C7580, 0x002C7790
void CSamusMovement::declare(Declare<CSamusMovement>& d) {
    using C = CSamusMovement;
    d.read_only<&C::is_ball>("m_bIsMorphBall");
    d.read_only<&C::is_samus>("m_bIsSamus");
    d.field<&C::running_jump_x>("m_fRunningImpulseX", 600.0f);
    d.field<&C::jump_y>("m_fImpulseY", 1720.0f);
    d.field<&C::high_jump_y>("m_fHighJumpBootImpulseY", 2107.0f);
    d.field<&C::fastest_down>("m_fMinImpulseY", -1800.0f);
    d.field<&C::fastest_up>("m_fMaxImpulseY", 2085.0f);
    d.field<&C::air_brake>("m_fChangeDirectionOnAirBrakeFactor", 0.5f);
    d.field<&C::late_jump>("m_fTimeOnAirAllowingJump", 0.1f);
    d.field<&C::usual_rise>("m_fNoJumpingDefaultGravityFactor", 2.5f);
    d.field<&C::aim_up_delay>("m_fTimeToAimUpAfterRaise", 0.33f);
    d.field<&C::hang_climb_delay>("m_fTimeToHangClimb", 0.3f);
    d.field<&C::running_fall_x>("m_fRunningFallInitImpulse", 550.0f);
    d.field<&C::spin_abort>("m_fTimeToAbortSpinJump", 0.1f);
    d.field<&C::space_jump_delay>("m_fMinTimeToSpaceJump", 0.4f);
    d.field<&C::spin_x>("m_fSpinJumpVelocityX", 600.0f);
    d.field<&C::air_run_x>("m_fAirRunningVelocityX", 400.0f);
    d.field<&C::air_walk_x>("m_fAirWalkingVelocityX", 300.0f);
    d.function<&C::let_go_of_grapple>("ForceDetachGrapple");
    d.field<&C::oil_effect>("m_sFallOilFX", "actors/characters/morphball/fx/oilimpact.bcptl");
}

CSamusMovement::CSamusMovement() { stopping = 0x009, stopping_too = 0x249, m1C8 = 0x209, m_hears.m_most = 20, m_hears.m_part = this; }

CSamusMovement::~CSamusMovement() {
    if (CInputComponent* const heard = input_of(entity)) heard->remove(m_hears);
    if (m_hanging.m_on) m_hanging.m_on->remove(m_hanging);
}

void CSamusMovement::prepare() {
    CInputComponent* const heard = input_of(entity);
    if (!heard) return;
    heard->remove(m_hears);
    heard->add(m_hears);
}

void CSamusMovement::start() {
    CPlayerMovement::start();
    rise = usual_rise;
    other_rise_seconds = -1;
}

void CSamusMovement::begins_to_play(CEntity* before) {
    CPlayerMovement::begins_to_play(before);
    if (!before) return;
    since_ball_seconds = 0.27f;
    const auto* const ball = dynamic_cast<const CMorphBallMovement*>(before->way(Way::kMorphBallMovement));
    if (ball && ball->rises_off_wall) jumps_off_wall = turned_by_wall = true;
}

Vector3 CSamusMovement::drop_from(const Vector3& from, float below, bool* touches, Touch* touch) {
    if (!g_level_shapes) return from;
    Collider* hers = collider();
    if (!hers) find_collider(), hers = collider();
    SoonestTouch first;
    const Vector2 way{0, -below};
    const Vector3 start = plus(from, {0, 5, 0});
    bool found = false;
    if (hers && hers->m_shape) {                     // FIX (A): the original reads through null
        Matrix place = hers->m_place;
        place.rows[0][3] = start.x, place.rows[1][3] = start.y, place.rows[2][3] = start.z;
        found = g_level_shapes->m_space.test_way(m1C8, *hers->m_shape, place, way, &first);
    }
    if (touches) *touches = found;
    if (!found) return from;
    if (touch) *touch = first.m_touch;
    return plus(start, scaled({way.x, way.y, 0}, first.m_touch.m_contact.m_share));
}

void CSamusMovement::take_step(float delta) {
    CPlayerMovement::take_step(delta);
    if (!g_level_shapes) return;
    act_while_charging();
    if (since_ball_seconds > 0) since_ball_seconds = canonical(since_ball_seconds - delta), since_ball_seconds = 0 < since_ball_seconds ? since_ball_seconds : 0;
    farthest = canonical(entity->mC0 / g_clock->m_delta);
    if (!action_has(*entity, "Spin Jump")) space_jumps = 0;
    if (push_seconds < pushes_within) {
        push_seconds = canonical(push_seconds + delta);
        if (push_seconds >= pushes_within) push_seconds = pushes_within, pushes_down = 0;
    }
    ask_by_input();
    if (!is_enabled || !entity->on || !entity->in_play()) return;
    count_jump(delta);
    find_rise(delta);
    count_through_creatures(delta);
    steer_in_air();
    turn_round();
    relax_or_run();
    look_for_wall(delta);
    end_spin_by_gun(delta);
    crouch_or_ball();
    const bool slipped = slip_off();

    StepFrame frame;
    frame.seconds = delta;
    frame.from = frame.to = entity->place;
    origin = frame.from.place();
    origin_angles = frame.from.angles();
    add_her_gravity(along_floor(in_air, kept_touch));
    if (m_ground_turns) turn_with_ground(delta);
    step_state(frame);
    const bool crouches = action_has(*entity, "Crouch"), moves = crouches || m_moves_as != MovesAs::kHangs;
    if (crouches) stand_up();
    if (!slipped) {
        Vector3 to_look;
        go_by_action(delta, frame.to, frame.m60, frame.carried, frame.turn, to_look);
        look = to_look;
    }
    if (!action_has(*entity, "Hang")) blown_by_wind(frame, delta, true);
    slow_in_air(delta);
    float down = fastest_down, rising = fastest_up;
    if (is_slowed(*entity)) {
        const float by = CTunablePlayerMovement::s_tunable.slow_down_impulse_factor;
        down = canonical(by * down), rising = canonical(by * rising);
    }
    speed.y = !(down < speed.y) ? down : !(speed.y < rising) ? rising : speed.y;
    frame.go(entity->actor_class->scale, speed, added);
    m_wall = {};
    m_at_low_edge = false;
    if (moves && !goes_through_all() && !action_has(*entity, "Hang")) move_through_level(frame);   // the last two are vtable +0x80, 0x002C5DC4
    find_ground_height(frame);
    frame.put(*entity);
    find_real_speed(delta);
    slip_off();
    end_fall();
    if (m_moves_as == MovesAs::kUsual) fall_in_air();
}

bool CSamusMovement::is_jumping() const { return !action_has(*entity, "Hang") && !action_has(*entity, "Grapple") && in_air; }

void CSamusMovement::stop(bool starts_action) {
    CPlayerMovement::stop(starts_action);
    m_turns_back = false;
    relaxed_seconds = lets_go_seconds = held_side_seconds = spin_held_seconds = 0;
    pushes_down_anew = false;
    space_jumps = 0;
    jumps_off_wall = turned_by_wall = false;
    leave_wall();
    pushed_to_crouch = stands_up = false;
    down_is_used = up_is_used = true;
    pushes_down = 0;
    stick_let_go = true;
    push_seconds = pushes_within;
    asks_for_ball = false;
    since_ball_seconds = 0;
    m_at_low_edge = false;
}

void CSamusMovement::input_ends() {
    jumps_off_wall = turned_by_wall = false;
    way = {0, 0, 0};
    input_begins();
}

void CSamusMovement::input_begins() {
    how_much = 0;
    real_speed = {0, 0, 0};
    m220 = lets_go_seconds = held_side_seconds = spin_held_seconds = 0;
    m_stick_x = m_stick_y = 0;
    may_run = true;
    kept_side = kept_side_seconds = 0;
}

const CAimComponent* CSamusMovement::aim() const { return dynamic_cast<const CAimComponent*>(entity->way(Way::kAim)); }
const CGunComponent* CSamusMovement::gun() const { return dynamic_cast<const CGunComponent*>(entity->way(Way::kGun)); }

void CSamusMovement::let_go_of_grapple(bool at_once) {
    if (auto* const hers = dynamic_cast<CSamusGunComponent*>(entity->way(Way::kGun))) hers->let_go_of_grapple(at_once);
}

void CSamusMovement::left(ScenarioEntities& from) {
    let_go_of_grapple(true);
    leave_grapple();
    CPlayerMovement::left(from);
}

const CSamusGunComponent* CSamusMovement::own_gun() const { return dynamic_cast<const CSamusGunComponent*>(entity->way(Way::kGun)); }

AimState CSamusMovement::aim_state() const {
    const CAimComponent* const its = aim();
    return its ? its->m_state : AimState::kUsual;    // FIX (A): the original reads through null
}

bool CSamusMovement::aims_freely_or_locked() const { return aim_state() == AimState::kFree || aim_state() == AimState::kLocked; }

void CSamusMovement::lower_gun() {
    static const StringId kCrouched("crouchshotend"), kStanding("relaxshotend");
    CAnimationComponent* const its = animation_of(*entity);
    if (const CGunComponent* const hers = gun(); !its || (hers && hers->mC8)) return;
    its->play(action_has(*entity, "Crouch") ? kCrouched : kStanding);
}

void CSamusMovement::hold_side(NamedValues& arguments) {
    static const StringId kSeconds("Time");
    static const uint32_t kKeeps = name_hash("LockViewDirChange");
    held_side_seconds = 0, keeps_look = false;
    arguments.get_number(kSeconds, &held_side_seconds);
    arguments.get(kKeeps, &keeps_look);
}

void CSamusMovement::act_while_charging() {
    static const StringId kCharging("Set Action If Charging");
    static const uint32_t kSeconds = name_hash("BlendTime");
    CAnimationComponent* const its = animation_of(*entity);
    const CGunComponent* const hers = gun();
    NamedValues* const says = its && hers && hers->mC8 ? its->tag(kCharging) : nullptr;
    StringId name;
    if (!says || !names_action(*says, &name) || name.empty()) return;
    float seconds = -1;
    says->get(kSeconds, &seconds);
    its->play(name, seconds, kOnlyAfter);
}

void CSamusMovement::end_spin_by_gun(float delta) {
    static const StringId kFall("fall");
    const CGunComponent* const hers = gun();
    if (!hers || !hers->mC8 || hers->mB0 != 2 || !action_has(*entity, "Spin Jump")) {   // FIX (A): the original reads through null without a gun
        spin_held_seconds = 0;
        return;
    }
    spin_held_seconds = canonical(spin_held_seconds + delta);
    if (!(spin_held_seconds > spin_abort)) return;
    animation_of(*entity)->play(kFall, -1.0f, kOnlyAfter);
    speed = {0, 0, 0};
}

// Left out: the other button in a spin (+0x2C2) and the other stick.
void CSamusMovement::ask_by_input() {
    constexpr float kLeast = 0x1.0624dep-10f;        // 0.001
    constexpr int32_t kToRun = 0x3EC3EF15;           // on the ground, the sine of 22.5 degrees: steeper than that she only looks there
    constexpr uint32_t kDownwards = 0xBF3504F3;      // minus the sine of 45 degrees
    const StickNow now = stick_now();
    const bool to_side = crt::lt_or_nan(0, canonical(now.x - kLeast)) || crt::lt_or_nan(canonical(now.x + kLeast), 0);
    const Vector3 to{!to_side ? 0.0f : now.x > 0 ? 1.0f : -1.0f, 0, 0};
    const float across = std::abs(now.x);
    float much = to_side && now.length == 1.0f && (in_air ? across > 0 : whole(across) > kToRun) ? 1.0f : 0.0f;
    if (std::bit_cast<uint32_t>(now.y) > kDownwards && action_has(*entity, "Crouch")) {
        much = 0;
    } else if (const CAimComponent* const its = aim(); !in_air && its && canonical(its->m_let_go_at + 0x1.47ae14p-5f) > g_game->m_game_time) {   // 0.04 seconds
        much = 0, down_is_used = true;
    }
    m_stick_x = now.x, m_stick_y = now.y;
    const CInputComponent* const heard = input_of(entity);
    if (hears_nothing || (heard && heard->is_input_ignored())) m_hears.m_messages.clear();
    bool pressed = false;
    holds_jump = false;
    pushes_down_anew = false;
    for (const PlayerActionMessage& each : m_hears.m_messages) {
        if (each.action == PlayerAction::kLook && each.event == InputEvent::kPressed && each.value < 0) pushes_down_anew = true;
        if (each.action != PlayerAction::kJump || each.event == InputEvent::kReleased) continue;
        holds_jump = true;
        pressed = pressed || each.event == InputEvent::kPressed;
    }
    m_hears.m_messages.clear();
    if (whole(across) > whole(0.1f)) pushes_down_anew = false;
    ask_to_go(to, to_side ? &to : nullptr, much);
    if (pressed) {
        static const StringId kOneUp("climb1m2mb"), kTwoUp("climb2m2mb");
        if (const Gap gap = find_gap(); gap != Gap::kNone) begin_ball(*animation_of(*entity), gap == Gap::kOneUp ? kOneUp : kTwoUp, 0, -1, false);
        else if (!action_has(*entity, "Ignore Jump") && !gives_way(kept_touch)) jump();
    }
    count_pushes_down(now);
}

void CSamusMovement::count_pushes_down(const StickNow& now) {
    const auto none = [this] { stick_let_go = false, pushes_down = 0, push_seconds = pushes_within; };
    if (aims_freely_or_locked()) return none();
    if (!stick_let_go) {
        stick_let_go = whole(now.length) <= whole(0.5f);
        if (stick_let_go) return;
    } else if (std::bit_cast<uint32_t>(now.y) > 0xBF3504F3 && near(now.length, 1.0f, 0x1.0624dep-10f)) {   // down past 45 degrees; 0.001
        stick_let_go = false;
        push_seconds = 0;
        if (++pushes_down >= 2) asks_for_ball = true;
        return;
    }
    if (pushes_down != 1 || whole(now.y) <= 0x3F3504F3 || !near(now.length, 1.0f, 0x1.0624dep-10f)) return;
    none();                                          // a push up between them
}

// The laser of her aim goes once the action runs.
void CSamusMovement::begin_ball(CAnimationComponent& its, const StringId& name, uint32_t flags, float seconds, bool lowers_gun) const {
    static const StringId kHighJump("highjump");
    auto* const aim = dynamic_cast<CAimComponent*>(entity->way(Way::kAim));
    if (auto* const gun = dynamic_cast<CGunComponent*>(entity->way(Way::kGun)); gun && lowers_gun) gun->lower_for_ball();
    if (aim && aim->turn_over()) {
        const Vector3 angles = entity->place.angles();
        entity->face({angles.x, -angles.y, angles.z});
    }
    if (auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX))) effects->enable(kHighJump, false, false);
    if (its.play(name, seconds, flags) && aim) aim->hide_laser();
}

// Both in the animation that her upper half takes and by her stick.
static bool aims_straight_down(const CAnimationComponent& its, const CAimComponent* hers) {
    static const StringId kTop("Top");
    const auto* const top = dynamic_cast<const CSamusBaseAnimationNode*>(its.m_tree->node(kTop));
    return top && top->m_aims == kAimDown && hers && hers->m_direction == kAimDown;
}

// The action's own event then changes her, unless its tag has it done at once. In the air the stick pushed down anew is enough while she aims straight down.
void CSamusMovement::crouch_or_ball() {
    static const StringId kCrouch("relax2crouch"), kShooting("relax2crouchshot"), kBall("ITEM_MORPH_BALL");
    static const StringId kBecomes("crouch2mb"), kBecomesFalling("fall2mb"), kBecomesAtOnce("spinfall2mb");
    const bool asked = asks_for_ball;
    asks_for_ball = false;
    CAnimationComponent* const its = animation_of(*entity);
    if (!its || !its->m_tree) return;                // FIX (A): the original reads through null
    if (action_has(*entity, "Climbing") || action_has(*entity, "Grapple")) return;
    if (action_has(*entity, "Ignore Crouch")) {
        down_is_used = true;
        return;
    }
    const auto* const items = dynamic_cast<const CInventoryComponent*>(entity->way(Way::kInventory));
    const bool has_ball = items && whole(items->amount(kBall)) >= whole(1.0f);
    const bool may_be_ball = since_ball_seconds <= 0 && may_become_ball(game_entities()) && !action_has(*entity, "Ignore Morphball");
    if (in_air || action_has(*entity, "Hang")) {
        if (!may_be_ball || !has_ball || !(asked || (pushes_down_anew && aims_straight_down(*its, aim())))) return;
        const bool at_once = asked && action_has(*entity, "Instant Morphball Conversion");
        begin_ball(*its, at_once ? kBecomesAtOnce : kBecomesFalling, at_once ? 8 : 0);
        if (!at_once) return;
        static const StringId kSound("actors/samus/samus_to_mb_03.wav");
        ask_for_ball(*g_game, true, false);
        sound_of(*entity, kSound, {.volume = 0.4f, .near = 500, .far = 3000, .pitch = 1.3f});
        return;
    }
    if (asked && may_be_ball) {
        if (has_ball) begin_ball(*its, kBecomes, 0);
        return;
    }
    if (std::bit_cast<uint32_t>(m_stick_y) <= 0xBF6C835E || crt::gt_or_nan(how_much, 0)) return;   // the cosine of 22.5 degrees
    if (action_has(*entity, "Crouch") && may_be_ball) {
        if (pushed_to_crouch || !has_ball) return;
        if (aim_state() != AimState::kUsual) pushed_to_crouch = true;
        else begin_ball(*its, kBecomes, 0);          // pushed down once more
        return;
    }
    if (down_is_used) return;
    if (aim_state() != AimState::kUsual) {
        down_is_used = true;
        return;
    }
    if (its->m_tree->plays("shot", false)) its->play(kShooting, -1.0f, kOnlyAfter);
    else its->play(kCrouch);
    pushed_to_crouch = true;
    m_turns_back = false;
}

bool CSamusMovement::stands_up_by_stick() const {
    return !in_air && !action_has(*entity, "Hang") && stands_up && standing_up_seconds < aim_up_delay;
}

// There is no test for room above her.
void CSamusMovement::stand_up() {
    static const StringId kRun("run"), kStart("runinit"), kUp("crouch2relax"), kShooting("crouch2relaxshot");
    CAnimationComponent& its = *animation_of(*entity);
    if (aim_state() == AimState::kFree) {
        up_is_used = true;
        return;
    }
    if (how_much > 0) {
        if (action_has(*entity, "Turn End")) {
            const float turned = entity->place.angles().y;
            if ((turned > 0 && look.x > 0) || (turned < 0 && look.x < 0)) its.play(kRun, -1.0f, kOnlyAfter);
        } else if (!action_has(*entity, "Turn") && !action_has(*entity, "Ignore Crouch End")) {
            its.play(kStart, -1.0f, kOnlyAfter);
        }
        return;
    }
    if (!(m_stick_y > 0) || up_is_used) return;
    if (aim_state() != AimState::kUsual) {
        up_is_used = true;
        return;
    }
    stands_up = true;
    its.play(its.m_tree->plays("shot", false) ? kShooting : kUp, -1.0f, kOnlyAfter);
}

bool CSamusMovement::has(const StringId& item) const {
    auto* const items = dynamic_cast<CInventoryComponent*>(entity->way(Way::kInventory));
    return items && items->whole_amount(item) != 0;   // FIX (A): the original reads through null
}

void CSamusMovement::jump() {
    static const StringId kBoots("ITEM_HIGH_JUMP_BOOTS"), kSpaceJump("ITEM_SPACE_JUMP"), kScrew("ITEM_SCREW_ATTACK"), kJump("jumpinit"), kSpin("spinjumpinit"), kFree("fallanalog");
    CAnimationComponent* const its = animation_of(*entity);
    if (!its || !its->m_tree) return;                // FIX (A): the original reads through null
    const bool slowed = is_slowed();
    const float whole_up = has(kBoots) ? high_jump_y : jump_y;
    const float up = slowed ? canonical(CTunablePlayerMovement::s_tunable.slow_down_impulse_factor * whole_up) : whole_up;
    const float across = slowed ? canonical(g_slowed_time * running_jump_x) : running_jump_x;
    if (aim_state() == AimState::kFree) {            // straight up, and she goes on aiming
        if (in_air && crt::gt_or_nan(seconds_in_air, late_jump)) return;
        its->play(kFree, -1.0f, action_has(*entity, "Analog Aim") ? kKeepsSeconds : 0);
        speed.x = 0, speed.y = up;
        return jump_began();
    }
    if (m_moves_as == MovesAs::kHangs) {
        const Answer its_own = jump_from_edge();
        if (its_own == Answer::kJumped) jump_began();
        if (its_own != Answer::kUsual) return;
    }
    const CGunComponent* const hers = gun();
    const bool gun_forbids = hers && hers->mB0 == 2 && hers->mDA;   // FIX (A): the original reads through null
    const bool spins = action_has(*entity, "Spin Jump"), may_spin = !spins && !gun_forbids && !action_has(*entity, "Ignore SpinJump");
    if (in_air && !action_has(*entity, "Climbing") && seconds_in_air > late_jump) {
        if (spins && !slowed && has(kSpaceJump)) {
            const bool now = !(since_spin < space_jump_delay) && !(speed.y > 0);
            since_spin = 0;
            if (now) {
                speed.y = up, ++space_jumps;
                if (has(kScrew)) sound_of(*entity, crt::random() % 2 == 0 ? screw_sound() : other_screw_sound(), {.volume = 0.5f, .near = 500, .far = 3000, .pitch = 0.9f});
                return;
            }
        }
        if (at_wall) {
            jump_off_wall(up, across);
        } else if (may_spin) {                       // a spin that starts late
            its->play(kSpin, -1.0f, kOnlyAfter);
            const float since = canonical(space_jump_delay - 0.2f);
            since_spin = since < 0 ? 0 : since;
            if (!cannot_steer() && whole(how_much) >= whole(0.5f)) speed.x = canonical(way.x * across);
        } else {
            slip_on_oil();
        }
        return;
    }
    const bool to_side = how_much > 0 && may_spin;
    if (!to_side && spins) return;
    its->play(to_side ? kSpin : kJump, -1.0f, kOnlyAfter);
    if (to_side && has(kScrew)) {
        crt::random();                               // which of two, but both are the first
        sound_of(*entity, screw_sound(), {.volume = 0.7f, .near = 500, .far = 3000, .pitch = 1});
    }
    if (whole(how_much) >= whole(0.5f)) speed.x = canonical(way.x * across);
    speed.y = up;
    jump_began();
}

void CSamusMovement::jump_off_wall(float up, float across) {
    static const StringId kOff("spinfall");
    // Behind her there has to be room: 112 wide and 56 high.
    const Vector3 at = entity->place.place();
    const float middle = canonical(at.x + (at_wall_angles.y < 0 ? 56.0f : -56.0f));
    BoxShape box;
    box.m_least = {canonical(middle - 56.0f), canonical(at.y - 28.0f)}, box.m_most = {canonical(middle + 56.0f), canonical(at.y + 28.0f)};
    TwoTouches touches;
    if (g_level_shapes->m_space.test_shape(stopping_too, box, scale_matrix(1, 1, 1), &touches) && touches.m_count >= 2) return;
    animation_of(*entity)->play(kOff);
    const Vector3 angles{at_wall_angles.x, -at_wall_angles.y, at_wall_angles.z};
    since_spin = 0;
    speed.x = angles.y > 0 ? across : -across;
    speed.y = up;
    entity->face(angles);
    jumps_off_wall = turned_by_wall = true;
    if (CScriptComponent* const script = script_of(*entity)) script->call_own("OnKickJump");
}

void CSamusMovement::slip_on_oil() {
    static const StringId kFirst("actors/morphball/spiderball_oil_out_01.wav"), kSecond("actors/morphball/spiderball_oil_out_02.wav");
    const Contact& there = m_oil.m_contact;
    if (!finds_oil || !(there.m_says & Contact::kNormal)) return;
    finds_oil = false;
    if (!near(there.m_normal.y, 0, 0.001f)) return;
    float turned = CMorphBallMovement::turn_to(there.m_normal);
    if (turned < 0) turned = canonical(turned + 6.2831855f);
    shared_effects().fire(oil_effect, {there.m_at.x, entity->place.place().y, there.m_at.z}, {0, 0, turned}, entity->drift_factor, {1, 1, 1});
    sound_of(*entity, crt::random() % 2 == 0 ? kFirst : kSecond, {.volume = 0.65f, .near = 500, .far = 50000, .pitch = 1.3f});
}

void CSamusMovement::leave_wall() {
    at_wall = false;
    at_wall_seconds = 0;
    at_wall_angles = {0, 0, 0};
}

// In a spin, as she looks to it: at least two upright faces in a box beside her, none with oil. With one she stays as she was.
void CSamusMovement::look_for_wall(float delta) {
    constexpr uint8_t kOil = 2;
    if (!action_has(*entity, "Spin Jump") || is_slowed() || has(StringId("ITEM_SPACE_JUMP"))) return leave_wall();
    const Vector3 angles = entity->place.angles(), at = entity->place.place();
    CCollisionComponent* const its = colliders();
    Collider* const hers = its ? its->find(m_hit_at) : nullptr;
    if (!hers || !hers->m_shape) return;
    const Bounds3 around = hers->m_shape->box(hers->m_shape->m_place);
    const float wide = canonical(canonical(around.most.x - around.least.x) * 0.75f), high = canonical(canonical(around.most.y - around.least.y) * 0.5f);
    const float half = canonical(wide * 0.5f), middle = canonical(at.x + (angles.y > 0 ? half : -half));
    BoxShape box;
    box.m_least = {canonical(middle - half), canonical(at.y - high)}, box.m_most = {canonical(middle + half), canonical(at.y + high)};
    FourTouches touches;                             // a floor near her takes places in it too
    if (!g_level_shapes->m_space.test_shape(stopping_too, box, scale_matrix(1, 1, 1), &touches)) return finds_oil = false, leave_wall();
    uint32_t upright = 0;
    finds_oil = false;
    for (const Touch& each : std::span(touches.m_touches.data(), touches.m_count)) {
        upright += each.m_contact.m_says & Contact::kNormal && near(each.m_contact.m_normal.y, 0, 0.1f);
        if (each.m_surface == kOil) finds_oil = true, m_oil = each;
    }
    if (finds_oil) at_wall = false;
    else if (upright >= 2) at_wall = true, at_wall_seconds = canonical(at_wall_seconds + delta), at_wall_angles = angles;
}

// Her usual jumps sound by their action. Of the free aim's two sounds the original draws from one alone, and it is the same as she lands.
void CSamusMovement::jump_began() {
    static const StringId kWhoosh("actors/samus/samus_jumpwhoosh_01.wav");
    if (auto* const aim = dynamic_cast<CAimComponent*>(entity->way(Way::kAim))) {
        aim->lock_on(nullptr);
        if (aim_state() == AimState::kFree) crt::random(), sound_of(*entity, kWhoosh, {.volume = 0.24f, .near = 500, .far = 3000, .pitch = 1.3f});
    }
    if (auto* const hers = dynamic_cast<CGunComponent*>(entity->way(Way::kGun))) hers->fire_nothing();
    if (!in_air) in_air = true, air_changed();
    jumps_off_wall = turned_by_wall = false;
    up_is_used = down_is_used = false;
    since_spin = falling_seconds = not_rising_seconds = 0;
    m220 = 0;
    rise = usual_rise;
    other_rise_seconds = -1;
    speed.z = 0;
    const Vector3 at = entity->place.place();
    jumped_at_x = at.x, jumped_at_y = at.y;
    highest = farthest_aside = 0;
}

void CSamusMovement::count_jump(float delta) {
    const auto count = [delta](float& seconds, bool goes_on) { seconds = goes_on ? canonical(seconds + delta) : 0; };
    count(relaxed_seconds, !(how_much > 0));
    // The step counts it down too (0x00344394), so it lasts half as long.
    if (float& left = through_creatures_seconds; left > 0) left = canonical(left - delta), left = left > 0 ? left : 0;
    if (float& left = lets_go_seconds; left > 0) left = canonical(left - delta), left = left > 0 ? left : 0;
    if (float& left = held_side_seconds; left > 0) left = canonical(left - delta), left = left > 0 ? left : 0;
    count(grapple_seconds, action_has(*entity, "Grapple"));
    const bool spins = in_air && action_has(*entity, "Spin Jump");
    count(spin_seconds, spins);
    count(since_spin, spins);
    count(space_jump_seconds, spins && space_jumps > 0);
    count(falling_seconds, in_air && speed.y < 0 && !near(speed.y, 0, 0x1.0624dep-10f));   // 0.001
    count(not_rising_seconds, in_air && speed.y < 0);
    if (in_air) {
        const Vector3 at = entity->place.place();
        if (const float aside = std::abs(canonical(at.x - jumped_at_x)); aside > farthest_aside) farthest_aside = aside;
        if (const float above = canonical(at.y - jumped_at_y); above > highest) highest = above;
    }
    const bool no_longer_rises = whole(not_rising_seconds) > whole(0.06f);
    if (!in_air || no_longer_rises) jumps_off_wall = false;
    if (!in_air) turned_by_wall = false;
    if (turned_by_wall && (no_longer_rises || action_has(*entity, "Hang"))) turned_by_wall = false, entity->face(entity->place.angles());
    if (m_stick_y >= 0) pushed_to_crouch = down_is_used = false;
    if (m_stick_y <= 0) stands_up = up_is_used = false;
    count(standing_up_seconds, stands_up);
    if (kept_side_seconds > 0) {
        kept_side_seconds = canonical(kept_side_seconds - delta);
        if (!(kept_side_seconds > 0)) kept_side = 0;
    }
}

// The way that is asked for is taken at once, but she never gets slower by it. Turning back she keeps what speed she had, to the other side.
void CSamusMovement::steer_in_air() {
    if (!in_air || cannot_steer()) return;
    const bool spins = action_has(*entity, "Spin Jump");
    const float most = spins ? spin_x : air_run_x;
    const float to = spins ? canonical(look.x * most) : how_much > 0 ? canonical(way.x * most) : 0;
    if (kept_side_seconds > 0 && canonical(kept_side * to) > 0) return;
    const bool turns = (to > 0 && speed.x <= 0) || (to < 0 && speed.x >= 0);
    if (!turns && !spins && !(std::abs(speed.x) < std::abs(to))) return;
    const float kept = std::abs(speed.x) < most ? std::abs(speed.x) : most;
    if (to > 0 && speed.x < 0) speed.x = kept;
    else if (to < 0 && speed.x > 0) speed.x = -kept;
    else speed.x = to;
}

void CSamusMovement::ask_to_go(const Vector3& to, const Vector3* to_look, float much) {
    if (!is_enabled || !entity || !entity->on || !entity->in_play()) return;
    way = to;
    if (to_look && !(keeps_look && held_side_seconds > 0) && !action_has(*entity, "Hang") && !action_has(*entity, "Ignore ViewDir Change") && !action_has(*entity, "Analog Aim")) look = *to_look;
    how_much = much;
}

void CSamusMovement::turn_round() {
    static const StringId kForced("Force Default Action"), kTweak("Tweak Turn Action");
    static const uint32_t kRelax = name_hash("relax"), kRun = name_hash("run");
    CAnimationComponent* const its = animation_of(*entity);
    if (!its || !its->m_tree || action_has(*entity, "Hang") || held_side_seconds > 0 || action_has(*entity, "Ignore Turn")) return;   // FIX (A): the original reads through null
    if (action_has(*entity, "Turn")) {
        if (near(m_stick_x, 0, 0x1.4f8b58p-17f)) return;   // 1e-5
        const Matrix after = product(entity->place.matrix(), its->motion_left(kMotionTurn));
        m_turns_back = canonical(angles_of(after, entity->place.angles().z).y * m_stick_x) < 0;
        NamedValues* const says = m_turns_back ? its->tag(kTweak) : nullptr;
        StringId name;
        if (says && names_action(*says, &name) && !name.empty() && its->play(name, -1.0f, 0x40 | kOnlyAfter)) m_turns_back = false;
        return;
    }
    const float turned = entity->place.angles().y;
    const bool to_right = whole(turned) > whole(1.5f), to_left = std::bit_cast<uint32_t>(turned) > std::bit_cast<uint32_t>(-1.5f);   // so NaN is turned too
    if (!(to_right && look.x < 0) && !(to_left && look.x > 0)) return;
    bool forced = false;
    if (NamedValues* const says = its->tag(kForced)) forced = says->get(kRelax, &forced) || says->get(kRun, &forced);
    start_turn(forced);
}

bool CSamusMovement::start_turn(bool forced) {
    static const StringId kTweak("Tweak Turn Action"), kCrouched("crouchturn"), kTurn("relaxturn"), kAimsTurn("relaxanalogwideturn");
    CAnimationComponent& its = *animation_of(*entity);
    if (NamedValues* const says = its.tag(kTweak)) {
        StringId name;
        if (!names_action(*says, &name) || name.empty() || !its.play(name, -1.0f, forced ? kOnlyAfter : 0)) return false;
    } else if (const bool crouches = action_has(*entity, "Crouch"); crouches || !in_air) {
        if (!its.play(crouches ? kCrouched : aims_freely_or_locked() ? kAimsTurn : kTurn, -1.0f, forced ? kAgain : 0)) return false;
    }
    m_turns_back = false;
    if (const CGunComponent* const hers = gun(); hers && hers->m_gun) hers->m_gun->turns();   // 0x002AC8B8
    return true;
}

void CSamusMovement::relax_or_run() {
    static const StringId kForced("Force Default Action"), kToRelax("To Relax"), kRunning("run");
    static const uint32_t kRelax = name_hash("relax"), kRun = name_hash("run"), kMaintain = name_hash("Maintain Frame"), kWhileAims = name_hash("WhileAimPressed");
    CAnimationComponent* const its = animation_of(*entity);
    if (!its || !its->m_tree || in_air || action_has(*entity, "Analog Aim")) return;   // FIX (A): the original reads through null
    const bool runs = how_much != 0;
    bool forced = false;
    CAnimatedNode* from = nullptr;
    if (const ActionCall::Span* const span = its->m_tree->tag(kForced, &from); span && span->arguments) {
        span->arguments->get(runs ? kRun : kRelax, &forced);
        bool while_aims = false;                     // else L held keeps her from running at once
        if (runs) span->arguments->get(kWhileAims, &while_aims);
        if (const CAimComponent* const hers = aim(); runs && !while_aims && hers && hers->m_holds) forced = false;
    }
    const auto turns_first = [this] {
        if (!m_turns_back) return false;
        const bool started = start_turn(true);
        m_turns_back = false;
        return started;
    };
    if (runs) {
        if (forced && turns_first()) return;
        if (held_side_seconds > 0 || action_has(*entity, "Ignore Turn")) {
            const Matrix& now = entity->place.matrix();
            if (crt::lt_or_nan(canonical(way.x * now.rows[0][2] + way.y * now.rows[1][2] + way.z * now.rows[2][2]), 0)) return;
        }
        const ActionAsked asked = to_run(forced);
        its->play(asked.name.empty() ? kRunning : asked.name, asked.seconds, (forced ? kOnlyAfter : 0u) | (asked.keeps_seconds ? kKeepsSeconds : 0u), asked.frame, from);
        return;
    }
    NamedValues* const says = its->tag(kToRelax);
    if (!says) {
        if (!forced || !turns_first()) its->play(its->m_default, -1.0f, forced ? kOnlyAfter : 0, 0, from);
        return;
    }
    bool keeps = false;
    StringId name;
    says->get(kMaintain, &keeps);
    if (!names_action(*says, &name) || turns_first()) return;
    its->play(name, -1.0f, (forced ? kOnlyAfter : 0u) | (keeps ? kKeepsSeconds : 0u), 0, keeps ? nullptr : from);
}

void CSamusMovement::fall_in_air() {
    static const StringId kFall("fall"), kAfterJump("jump2fall"), kTweak("Tweak Fall Action");
    static const uint32_t kMaintain = name_hash("Maintain Frame");
    CAnimationComponent* const its = animation_of(*entity);
    if (!its || !its->m_tree) return;                // FIX (A): the original reads through null
    if (in_air && !on_ground && !action_has(*entity, "Grapple")) {
        ActionAsked asked{.name = kFall};
        if (NamedValues* const says = its->tag(kTweak)) names_action(*says, &asked.name), says->get(kMaintain, &asked.keeps_seconds);
        its->play_named(asked.name, asked.seconds, asked.keeps_seconds, 0, true);
    }
    if (canonical(speed.y + kSpeedUp) < 0 && action_has(*entity, "Jump")) its->play(kAfterJump);
}

void CSamusMovement::find_rise(float delta) {
    const auto toward = [this](float to, float by) {
        const bool up = rise < to;
        rise = canonical(up ? rise + by : rise - by);
        if (up ? to < rise : to > rise) rise = to;
    };
    if (other_rise_seconds > 0) {
        if (to_other_rise < 0) rise = other_rise;
        else toward(other_rise, canonical(to_other_rise * delta));
        other_rise_seconds = canonical(other_rise_seconds - delta);
    } else if (!near(rise, usual_rise, 0x1.4f8b58p-17f)) {   // 1e-5
        if (to_usual_rise < 0) rise = usual_rise, other_rise_seconds = -1;
        else toward(usual_rise, canonical(to_usual_rise * delta));
    }
}

float CSamusMovement::gravity_of_action() const {
    static const StringId kTweak("Tweak Gravity"), kGravityIs("Gravity"), kSeconds("Min Time On Air To Apply");
    const CAnimationComponent* const its = animation_of(*entity);
    float pull = kHerGravity, after = 0;
    if (NamedValues* const says = its && its->m_tree ? its->tag(kTweak) : nullptr) says->get_number(kGravityIs, &pull), says->get_number(kSeconds, &after);
    if (its && action_has(*entity, "Grapple")) return canonical(CTunableSamusGrappleMovementState::s_tunable.gravity_multiplier * kHerGravity);
    return seconds_in_air < after ? kHerGravity : pull;
}

CSamusMovement::AirFriction CSamusMovement::air_friction() const {
    static const StringId kTweak("Tweak Air Friction"), kFriction("Friction"), kKept("NonAffectedSpeed");
    const CAnimationComponent* const its = animation_of(*entity);
    AirFriction out;
    if (!its || !its->m_tree) return out;
    if (NamedValues* const says = its->tag(kTweak)) {
        says->get_number(kFriction, &out.slows), says->get_number(kKept, &out.keeps);
        return out;
    }
    if (action_has(*entity, "Spin Jump")) return {1, spin_x};
    if (action_has(*entity, "Grapple")) return {0, std::numeric_limits<float>::max()};
    if (its->m_tree->plays("impact", false)) return {1, air_run_x};
    return out;
}

void CSamusMovement::add_her_gravity(const Vector3& along) {
    if (is_flying() || action_has(*entity, "Hang")) return;
    if (!falls()) {
        speed.y = 0;
        return;
    }
    float pull = gravity_of_action();
    if (!holds_jump && speed.y > 0 && !action_has(*entity, "Grapple")) pull = canonical(rise * pull);
    Vector3 down = times(kDown, pull);
    if (on_ground && !m_ground_turns) lose(down, along, canonical(dot(along, down)));   // so she doesn't slide down a slope
    added = plus(added, down);
}

// Without a way asked for.
void CSamusMovement::slow_in_air(float delta) {
    if (!in_air || !near(how_much, 0, 0x1.4f8b58p-17f)) return;   // 1e-5
    const AirFriction its = air_friction();
    const float more = canonical(std::abs(speed.x) - its.keeps);
    if (whole(more) <= kHardly) return;
    const float lost = canonical(delta * its.slows), share = lost >= 1.0f ? 1.0f : lost;
    speed.x = canonical(sign(speed.x) * canonical(its.keeps + canonical(canonical(1.0f - share) * more)));
}

void CSamusMovement::move_through_level(StepFrame& frame) {
    MoveOptions options;
    options.m_rounds = 2;
    options.m_leaves_ground = true;
    options.m0C = 2;
    options.m_thing = collider();
    if (!options.m_thing) return;                    // FIX (A): the original reads through null
    options.m_layers = options.m_pushing = goes_through_creatures() ? stopping : stopping_too;
    options.m_pushing_last = stopping;
    Motion motion;
    motion.m_seconds = frame.seconds;
    motion.m_place = frame.from.place();
    motion.m_more_speed = more_speed, motion.m_speed = speed, motion.m_added = added;
    motion.m40 = frame.m60, motion.m_carried = frame.carried;
    motion.m_flattest = kFlattest;
    MoveState state;
    const Moved moved = move(options, motion, &state, this);
    frame.to.put_at(moved.m_place);
    speed = moved.m_speed, added = moved.m_added;
    if (!on_ground) find_crushing(state);
}

bool CSamusMovement::slip_off() {
    if (!(m1B4 > 0) && (!was_on_ground || (on_ground && !gives_way(ground)))) return false;
    if (!is_over_gap()) {
        const CAnimationComponent* const its = animation_of(*entity);
        const bool runs = its && its->m_tree && its->m_tree->plays("run", false);
        if (!runs && !(its && its->m_tree && its->m_tree->plays("relax", false))) return false;
        speed.x = canonical(sign(real_speed.x) * (whole(how_much) > whole(0.5f) && runs ? running_fall_x : air_walk_x));
        m220 = 0.2f;
        return false;
    }
    if (action_has(*entity, "Hang")) return false;
    constexpr float kSeconds = 0.6f, kFastest = -300.0f;
    if (!(m1B4 > 0)) m220 = m1B4 = kSeconds;
    speed.x = canonical(sign(way.x) * 50.0f);
    speed.y = speed.y >= kFastest ? kFastest : speed.y;
    drop(canonical(late_jump + 0x1p-23f));           // too late for a jump
    return true;
}

bool CSamusMovement::is_past_edge(const Touch& touch, const MoveRound& round, const Vector2& middle, const Vector2& half) const {
    constexpr float kSame = 0x1.0624dep-10f, kTurned = 0.99f;   // 0.001
    const Contact& its = touch.m_contact;
    const auto same = [](const Vector3& a, const Vector3& b) {
        return near(canonical(a.x - b.x), 0, kSame) && near(canonical(a.y - b.y), 0, kSame) && near(canonical(a.z - b.z), 0, kSame);
    };
    const auto turns = [&](const Vector2& one, const Vector2& other) {
        const float along = canonical(plane::dot(other, one));
        return along >= 0 && along <= kTurned;
    };
    const auto close = [&](const Vector2& direction, const Vector2& at) { return std::abs(from_end(direction, middle, half, at)) < entity->mC0; };
    bool past = false;                               // what the last of the others says
    for (const Touch& each : round.m_touches) {
        if (&each == &touch) continue;
        if (same(each.m_contact.m_normal, its.m_normal) && !same(each.m_contact.m_at, its.m_at)) return false;
        const Vector2 other = xy(each.m_contact.m_normal);
        past = turns(xy(its.m_normal), other) && close(other, xy(its.m_at));
    }
    if (past) return true;

    // An edge of polygons: the next one, on the side that she goes to.
    const Shape& shape = *touch.m_collider->m_shape;
    if (shape.kind() != ShapeKind::kPolygons) return false;
    const auto& polygons = static_cast<const PolygonsShape&>(shape).m_polygons;
    const uint32_t number = touch.m_edge >> 16 & 0x7FFF, corner = touch.m_edge & 0xFFFF;
    if (number >= polygons.size()) return false;
    const Polygon& polygon = polygons.begin()[number];
    const uint32_t edges = plane::edges_of(polygon);
    const plane::Edge edge = plane::edge_of(polygon, corner);
    const Vector2 along = plane::minus(edge.to, edge.from);
    const bool on = !(0 > plane::dot(along, xy(round.m_step.m_far_way)));
    const plane::Edge next = plane::edge_of(polygon, on ? (edges - 1 == corner ? 0 : corner + 1) : (corner ? corner : edges) - 1);
    const Vector2 its_way = plane::minus(next.to, next.from), normal = plane::left_of(along), other = plane::left_of(its_way);
    // It rises there: no edge to fall from. The original takes the way back from the corner for this.
    const Vector2 from_corner = on ? its_way : plane::minus(next.from, next.to);
    if (plane::dot(from_corner, normal) > 0) return false;
    return turns(normal, other) && close(other, on ? edge.to : edge.from);
}

bool CSamusMovement::stops_in_flight(const Vector3& normal) { return !near(std::fabs(normal.x), 1, 0.1f) && !near(std::fabs(normal.y), 1, 0.1f); }

bool CSamusMovement::touched(const Touch& touch, const MoveRound& round) {
    if (m_moves_as == MovesAs::kGrapples) {          // @ 0x003F664C, 0x00329DC0
        if (hangs_by_grapple() && !stops_in_flight(touch.m_contact.m_normal)) return false;
        if (swings_by_grapple() && near(std::fabs(touch.m_contact.m_toward.x), 1, 0x1.4f8b58p-17f)) m_grapple.m_swing.m_has_hit = true;   // @ 0x0043CC0C
        return CCharacterMovement::touched(touch, round);
    }
    if (is_crushed_by(touch)) return false;
    const CSamusGunComponent* const breaks = own_gun();
    const bool slows = !(breaks && breaks->would_break(touch)) && !gives_way(touch);
    stop_way_into(touch, round);
    MoveState& state = round.m_state;
    const Motion& motion = round.m_motion;
    const Vector3& toward = touch.m_contact.m_toward;
    if (toward.y > kFlattest) state.m_carried_speed = within(canonical(motion.m40.y / motion.m_seconds), state.m_carried_speed, {0, 1, 0});
    const float goes = canonical(dot(state.m_speed, toward)), into = 0 > goes ? 0 : goes;

    Shape& shape = *(m_by_action ? m_by_action : m_usual)->m_shape;
    const Bounds3 box = shape.box(shape.m_place);
    const Vector2 middle{canonical(state.m_place.x + canonical(canonical(box.least.x + box.most.x) * 0.5f)),
                         canonical(state.m_place.y + canonical(canonical(box.least.y + box.most.y) * 0.5f))};
    const Vector2 half{canonical(canonical(box.most.x - box.least.x) * 0.5f), canonical(canonical(box.most.y - box.least.y) * 0.5f)};
    if ((round.m_touches.size() == 1 && is_at_end(touch, middle, half)) || is_past_edge(touch, round, middle, half)) {
        // Only the corner of something: it doesn't take what she has of speed, but for what gravity didn't bring in this step.
        if (toward.y < 0 || toward.x * motion.m_speed.x > 0) {
            const float more = canonical(into - canonical(gravity_of_action() * motion.m_seconds));
            state.m_speed.y = canonical(state.m_speed.y - canonical(toward.y * (more < 0 ? 0 : more)));
        }
    } else {
        if (slows) lose(state.m_speed, toward, into);
        if (whole(toward.y) > whole(0.1f)) {         // from below
            for (Vector3* const each : {&state.m_way_speed, &state.m_speed}) *each = within(motion.m_speed.x, *each, {1, 0, 0});
            state.m_carried_speed = {0, 0, 0};
        }
    }
    const Vector3& normal = touch.m_contact.m_normal;
    if (in_air && whole(normal.y) > whole(0.001f) && whole(std::abs(normal.x)) > whole(0.85f)) kept_side = -normal.x, kept_side_seconds = 0.05f;
    if (whole(normal.x) > 0x3F666666 || std::bit_cast<uint32_t>(normal.x) > 0xBF666666) m_wall = touch;   // 0.9
    return true;
}

// In the air her collider is shorter. Whether the usual one fits on the ground that was found under her.
bool CSamusMovement::stand_up(const Touch& found, const MoveRound& round, Collider& usual, float taller) {
    MoveState& state = round.m_state;
    Space& space = g_level_shapes->m_space;
    constexpr float kFrom = 5.0f;                    // it is moved down from that far above
    float short_of = 0;                              // the share of the way down that it can't go
    if (!state.m_ground.m_collider) {
        SoonestTouch touch;
        const Vector3 from = plus(state.m_place, {0, kFrom, 0});
        if (space.test_way(round.m_options.m_layers, *state.m_thing->m_shape, at_place(from), {0, canonical(-taller - kFrom)}, &touch)) {
            const float above = canonical(kFrom / canonical(taller + kFrom));
            float share = touch.m_touch.m_contact.m_share;
            if (above > 0) share = canonical(share - above);
            short_of = canonical((0 > share ? 0 : share) / canonical(1.0f - above));
        } else {
            short_of = 1.0f;
        }
    }
    const Vector3 there{state.m_place.x, canonical(state.m_place.y + canonical(taller * canonical(1.0f - short_of))), state.m_place.z};
    const float lowest = usual.m_shape->box(usual.m_shape->m_place).least.y;
    if (whole(canonical(there.y + lowest) - found.m_contact.m_at.y) > whole(20.0f)) return false;

    bool fits = true;
    if (usual.m_shape->kind() == ShapeKind::kCapsule) {   // FIX (A): the original reads any other through null
        CapsuleShape smaller = static_cast<const CapsuleShape&>(*usual.m_shape);
        smaller.m_half_length = canonical(smaller.m_half_length * 0.99f);
        smaller.m_radius = canonical(smaller.m_radius * 0.99f);
        fits = !space.test_shape(stopping, smaller, at_place(there), nullptr, 1);
    }
    if (!fits && can_crush(found)) {
        remember_crushing(found.m_collider, 0.5f);
        return false;
    }
    if (fits) state.m_place = there;
    else state.m_place = round.m_motion.m_place, state.m_carried_speed = state.m_way_speed = state.m_speed = {0, 0, 0};
    state.m_thing = &usual;
    use_collider(&usual);
    return true;
}

void CSamusMovement::round_done(const MoveRound& round) {
    if (m_moves_as == MovesAs::kGrapples && swings_by_grapple()) return;   // no ground counts then. @ 0x003F836C
    static const StringId kNotSupported("CharacterNotSupported");   // named at 0x00619908
    keep_smart_object(round);
    for (const Touch& each : round.m_touches)
        if (m_touched_count < std::size(m_touched)) m_touched[m_touched_count++] = each;   // FIX (A): the original writes past its end
    MoveState& state = round.m_state;
    Collider* const usual = usual_collider();
    if (state.m_ground.m_collider) {
        keep_touch(state.m_ground);
        if (in_air) in_air = false, air_changed();
    } else {
        kept_touch.m_collider = {}, kept_touch.m_contact.m_says = 0;
    }
    if (!usual || !usual->m_shape) return;           // FIX (A): the original reads through null

    const auto lowest = [](const Collider& each) { return each.m_shape->box(each.m_shape->m_place).least.y; };
    const float taller = canonical(lowest(*state.m_thing) - lowest(*usual));
    const float below = canonical((in_air ? 0x1.0624dep-10f : 20.0f) + taller);
    const uint32_t layers = goes_through_creatures() ? stopping : m1C8;
    Touch found;
    bool stands = find_ground(g_level_shapes->m_space, layers, *state.m_thing, state.m_place, {kDown, below, 20.0f, 0, kFlattest}, nullptr, &found) &&
                  (on_ground || dot(found.m_contact.m_toward, round.m_step.m_way) >= 0);
    const CSamusGunComponent* const breaks = own_gun();
    stands = stands && !(breaks && breaks->break_block(found)) && !gives_way(found);
    if (stands && state.m_thing->m_name == kNotSupported) stands = stand_up(found, round, *usual, taller);

    if (!stands) {
        if (on_ground) on_ground = false, ground_changed();
        leave_ground();
        kept_touch.m_collider = {}, kept_touch.m_contact.m_says = 0;
        if (may_step_up() && find_low_edge(state)) state.m_carried_speed = state.m_way_speed = state.m_speed = {0, 0, 0};
        see_if_ground_turns();
        return;
    }
    const bool last = round.m_options.m_rounds <= state.m_round + 1;
    if ((last || crt::le_or_nan(state.m_seconds_left, 0)) && !state.m_ground.m_collider) touched(found, round);
    keep_touch(found);
    if (!on_ground) on_ground = true, ground_changed();
    if (wind_blows_for() < 0 && (last || !m_ground_turns) && !action_has(*entity, "Ignore Fall End")) {
        const Vector3 along = along_floor(in_air, kept_touch);
        state.m_way_speed = within(0, state.m_way_speed, along);
        state.m_speed = within(0, state.m_speed, along);
    }
    stand_on(kept_touch.m_collider.get());
    see_if_ground_turns();
}

void CSamusMovement::done(const MoveOptions&, const Motion& motion, MoveState& state) {
    constexpr float kSeconds = 0.6f, kFastest = -300.0f, kStill = 0x1.0624dep-10f;   // 0.001
    constexpr uint32_t kHardlyLess = 0xB4000000;
    const auto bits = [](float of) { return std::bit_cast<uint32_t>(of); };
    const auto still = [](float by) { return crt::le_or_nan(by - kStill, 0) && crt::ge_or_nan(by + kStill, 0); };
    const std::span<Touch> all(m_touched, m_touched_count);
    const CSamusGunComponent* const breaks = own_gun();
    for (const Touch& touch : all) {
        if (breaks) breaks->break_block(touch);
        Block* const block = find_block(touch);
        if (!block || block->m_kind != BlockKind::kWeight) continue;
        const Vector3 &at = touch.m_contact.m_at, &normal = touch.m_contact.m_normal, &toward = touch.m_contact.m_toward;
        const bool on_top = whole(normal.y) >= kHardly && bits(toward.y) >= kHardlyLess;
        if (!on_top && (bits(normal.y) > kHardlyLess || whole(toward.y) > kHardly || crt::gt_or_nan(at.y, entity->place.place().y))) continue;
        // While she stands still only the one below her middle, else each that she touches.
        const Vector3& went = motion.m_speed;
        if (still(went.x) && still(went.y) && still(went.z) && near(motion.m_place.x, state.m_place.x, 0.1f)) {
            const float over = canonical(state.m_place.x - block->m_at.x);
            if (!(over > 0) || whole(over) >= whole(100.0f)) continue;
        }
        g_level_blocks->stand_on(*block);
        if (whole(g_time_speed) < whole(1.0f) || action_has(*entity, "Hang")) continue;
        if (m1B4 <= 0) {
            if (!in_air) m220 = kSeconds;
            m1B4 = kSeconds;
        }
        float down = kFastest;
        for (const float each : {state.m_way_speed.y, state.m_speed.y, speed.y}) down = each < down ? each : down;
        state.m_way_speed.y = 0;
        state.m_speed.y = down;
        drop(canonical(late_jump + 0x1p-23f));
    }
    std::ranges::fill(all, Touch());                 // it holds on to no collider
    m_touched_count = 0;
}

void CSamusMovement::air_changed() {
    if (!in_air || !on_ground) return;
    on_ground = false;
    ground_changed();
}

void CSamusMovement::stand_at(const Vector3& place) {
    CPlayerMovement::stand_at(place);
    const auto* const model = dynamic_cast<const CModelUpdaterComponent*>(entity->way(Way::kModelUpdater));
    if (Vector3 at; !model || !find_ground_below(entity->place.place(), model->m_floor, &at)) return;   // FIX (A): the original reads through null
    if (in_air) fall_ended();
    if (!on_ground) on_ground = true, ground_changed();
}

void CSamusMovement::ground_changed() {
    static const StringId kNotSupported("CharacterNotSupported");
    CPlayerMovement::ground_changed();
    CCollisionComponent* const its = colliders();
    use_collider(on_ground ? usual_collider() : its ? its->find(kNotSupported) : nullptr);
}

// None as the Grapple Beam draws her.
void CSamusMovement::choose_hittable() {
    static const StringId kSpinning("Spin Jump Collider"), kSmallest("To Morph Collider"), kCrouching("Crouch Collider"), kRunning("Run Collider"), kStanding("Stand Collider");
    CPlayerMovement::choose_hittable();
    CCollisionComponent* const its = colliders();
    if (!its) return;                                // FIX (A): the original reads through null
    constexpr uint32_t kHit = kHittablePlayer | kBreakableTileBlocker;
    const bool spins = action_has(*entity, "Spin Jump"), small = !spins && action_has(*entity, "Need Smallest Hittable");
    if (!spins && !small && m_moves_as == MovesAs::kGrapples && hangs_by_grapple() && m_grapple.m_hang == GrappleHang::kGoes) {
        if (m_hit_at == StringId()) return;
        its->take_layers(m_hit_at, kHit);
        m_hit_at = StringId();
        m_hittable = nullptr;
        return;
    }
    const StringId& now = spins ? kSpinning : small ? kSmallest : action_has(*entity, "Crouch") ? kCrouching
                        : action_has(*entity, "Run") ? kRunning : kStanding;
    if (m_hit_at == now) return;
    its->take_layers(m_hit_at, kHit);
    m_hit_at = now;
    m_hittable = its->add_layers(now, kHit);
}

void CSamusMovement::turned_on() {
    CCollisionComponent* const its = colliders();
    Collider* const usual = usual_collider();
    if (!its || !usual) return;                      // FIX (A): the original reads through null
    its->place(*usual, true);
    use_collider(usual);
}

ActionAsked CSamusMovement::fall_end() const {
    static const StringId kTweak("Tweak Fall End Action"), kNames[2][2] = {{StringId("fallend"), StringId("fallend2run")}, {StringId("spinfallend"), StringId("spinfallend2run")}};
    if (const CAnimationComponent* const its = animation_of(*entity); its && its->tag(kTweak)) return CPlayerMovement::fall_end();
    ActionAsked asked;
    asked.name = kNames[action_has(*entity, "Spin Jump")][how_much > 0];
    return asked;
}

void CSamusMovement::fall_ended() {
    speed = {0, 0, 0};
    if (in_air) in_air = false, air_changed();
    m220 = 0;
    rise = usual_rise;
    other_rise_seconds = -1;
    m_turns_back = false;
    relaxed_seconds = lets_go_seconds = held_side_seconds = spin_held_seconds = kept_side = kept_side_seconds = 0;
    jumps_off_wall = turned_by_wall = false;
}

void CSamusMovement::landed() {
    seconds_in_air = seconds_on_ground = 0;
    jumps_off_wall = turned_by_wall = false;
    if (m_stick_y < 0) down_is_used = true;
    up_is_used = action_has(*entity, "Crouch");
    since_spin = spin_seconds = space_jump_seconds = falling_seconds = not_rising_seconds = 0;
    rise = usual_rise;
    other_rise_seconds = -1;
    if (const CGunComponent* const hers = gun(); hers && hers->m_gun) hers->m_gun->landed();   // 0x002AD274
    if (aim_state() != AimState::kFree || action_has(*entity, "Hang") || action_has(*entity, "Climbing")) return;
    static const StringId kFalls("actors/samus/samus_genfall_01.wav"), kStep("actors/samus/samus_stepright_01.wav"), kOtherStep("actors/samus/samus_stepright_02.wav");
    crt::random();
    sound_of(*entity, kFalls, {.volume = 0.15f, .near = 500, .far = 3000, .pitch = 1.3f});
    sound_of(*entity, any_of({&kStep, &kOtherStep}), {.volume = 0.3f, .near = 500, .far = 3000, .pitch = 0.9f});
    static const StringId kDust("actors/characters/samus/fx/groundlanding.bcptl");
    auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX));
    if (!effects) return;
    for (const Vector3& at : {Vector3{55, 0, 60}, Vector3{-25, 0, -70}}) effects->set_off_on_floor(kDust, "DC_Floor", at);   // each at one foot
}

}  // namespace msr::game
