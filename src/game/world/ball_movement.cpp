#include "game/world/ball_movement.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <utility>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/math/angles.h"
#include "game/reflection/declare.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/actor_class.h"
#include "game/world/blocks.h"
#include "game/world/entity.h"
#include "game/world/inventory_component.h"
#include "game/world/level_shapes.h"
#include "game/world/player_in_water.h"
#include "game/world/samus_movement.h"

namespace msr::game {

using crt::canonical;
using plane::near;
using plane::whole;

namespace {

constexpr float kFlattest = -0.3f;                   // +0x204, which 0x002DEF1C sets
constexpr float kNothing = 0x1.0624dep-10f;          // 0.001

float dot(const Vector3& a, const Vector3& b) { return canonical(a.x * b.x + a.y * b.y + a.z * b.z); }
Vector3 plus(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
Vector3 times(const Vector3& a, float by) { return {canonical(a.x * by), canonical(a.y * by), canonical(a.z * by)}; }
int side(float of) { return (of > 0) - (of < 0); }
Vector3 over_length(const Vector3& of) { return times(of, canonical(1.0f / canonical(canonical(std::sqrt(dot(of, of))) + 0x1.a36e2ep-14f))); }   // and 0.0001. @ 0x00522F8C

// Up, down, a side, or half way between two of them. Up or down and the sides only for what hardly differs. @ 0x005B1DF8
Vector3 one_of_eight(const Vector3& way) {
    const auto unless_small = [](float x) { return std::abs(x) < 0.995f ? 0.0f : x; };
    const Vector3 slant_right = over_length({1, 1, 0}), slant_left = over_length({-1, 1, 0});
    const std::pair<float, Vector3> all[] = {{unless_small(way.y), {0, 1, 0}}, {unless_small(way.x), {1, 0, 0}}, {dot(slant_right, way), slant_right}, {dot(slant_left, way), slant_left}};
    float most = std::abs(all[0].first);
    for (const auto& [much, axis] : all)
        if (most < std::abs(much)) most = std::abs(much);
    for (const auto& [much, axis] : all)
        if (std::abs(much) == most) return times(axis, static_cast<float>(side(much)));
    return {0, 1, 0};
}

}  // namespace

constinit CClass CMorphBallMovement::s_class = a_class<CMorphBallMovement, CPlayerMovement>("CMorphBallMovement");

// @ 0x0033DF50
void CMorphBallMovement::declare(Declare<CMorphBallMovement>& d) {
    using C = CMorphBallMovement;
    d.read_only<&C::is_ball>("bIsMorphBall");
    d.read_only<&C::is_samus>("bIsSamus");
    d.read_only<&C::is_inside_queen>("bIsInQueenInsideMode");
    d.field<&C::running_x>("m_fRunningSpeedX", 700.0f);
    d.field<&C::walking_x>("m_fWalkingSpeedX", 400.0f);
    d.field<&C::spider_running_x>("m_fSpiderRunningSpeedX", 350.0f);
    d.field<&C::spider_walking_x>("m_fSpiderWalkingSpeedX", 200.0f);
    d.field<&C::spider_impulse_x>("m_fSpiderImpulseSpeedX", 4000.0f);
    d.field<&C::air_running_x>("m_fAirRunningSpeedX", 600.0f);
    d.field<&C::air_walking_x>("m_fAirWalkingSpeedX", 400.0f);
    d.field<&C::jump_y>("m_fSpeedY", 1490.0f);
    d.field<&C::high_jump_y>("m_fHighJumpBootSpeedY", 1720.0f);
    d.field<&C::fastest_down>("m_fMinSpeedY", -2000.0f);
    d.field<&C::fastest_up>("m_fMaxSpeedY", 2085.0f);
    d.field<&C::late_jump>("m_fTimeOnAirAllowingJump", 0.1f);
    d.field<&C::usual_rise>("m_fNoJumpingGravityFactor", 2.5f);
    d.field<&C::hit_without_stick>("m_fImpactIgnoreInputTime", 0.45f);
    d.field<&C::hit_without_friction>("m_fImpactIgnoreFrictionTime", 0.45f);
    d.field<&C::moving_effect>("m_sMovingFX", "rolldust");
    d.field<&C::oil_effect>("m_sMovingOilFX", "rolloil");
    d.field<&C::sliding_effect>("m_sMovingOilSlidingFX", "rolloilsliding");
    d.field<&C::change_material>("m_sTransformationCustomMaterialFX", "transformation");
    d.field<&C::change_effect>("m_sTransformationParticlesFX", "transformation_glow");
    d.field<&C::impulse_effect>("m_sImpulseFX", "impulse");
    d.field<&C::fall_effect>("m_sFallDustFX", "system/fx/generic/fall.bcptl");
    d.field<&C::oil_fall_effect>("m_sFallOilFX", "actors/characters/morphball/fx/oilimpact.bcptl");
    d.field<&C::oil_seconds>("m_fMinTimeInOilState", 0.25f);
    d.field<&C::spider_waits>("m_fTotalTimeIgnoringGoToSpider", 0.2f);
    d.field<&C::impulse_shake>("m_sSpiderImpulseEndShake", "");
}

CMorphBallMovement::CMorphBallMovement() {
    way = {0, 0, 0};
    stopping = 0x009, stopping_too = 0x249, m1C8 = 0x209, m_hears.m_most = 20, m_hears.m_part = this;
}

CMorphBallMovement::~CMorphBallMovement() {
    if (m_heard) m_heard->remove(m_hears);
}

void CMorphBallMovement::prepare() {
    if (m_heard) m_heard->remove(m_hears);
    m_heard = entity ? dynamic_cast<CInputComponent*>(entity->way(Way::kInput)) : nullptr;
    if (m_heard) m_heard->add(m_hears);
}

void CMorphBallMovement::begins_to_play(CEntity* before) {
    CPlayerMovement::begins_to_play(before);
    if (!before) return;
    before_samus_seconds = 0;
    const auto* const hers = dynamic_cast<const CSamusMovement*>(before->way(Way::kSamusMovement));
    if (hers && hers->jumps_off_wall) rises_off_wall = true;
}

void CMorphBallMovement::begin_rolling() {
    use_collider(usual_collider());
    m_hittable = usual_collider();
    // Left out: from under a ceiling (0x00342864), where only the Spider Ball is.
    takes_stick = true;
    const bool holds = kept_touch.m_collider && whole(kept_touch.m_contact.m_normal.y) > whole(-kFlattest);
    if (in_air != !holds) in_air = !holds, air_changed();
    if (on_ground != holds) on_ground = holds, ground_changed();
    if (!holds) seconds_in_air = canonical(late_jump + 0x1.4f8b58p-17f);   // too late for a jump
    ask_for_nothing();
    find_ground_below();
}

void CMorphBallMovement::turned_on() {
    find_ground_below();
    takes_stick = true;
    begin_rolling();
    use_collider(usual_collider());
    m_hittable = usual_collider();
}

Vector3 CMorphBallMovement::drop_from(const Vector3& from, float below, bool* touches, Touch* touch) {
    if (!g_level_shapes) return from;
    const Collider* const its = m_by_action ? m_by_action : m_usual;
    SoonestTouch first;
    const Vector2 way{0, -below};
    // FIX (A): without a collider or its shape the original reads through null.
    const bool found = its && its->m_shape && g_level_shapes->m_space.test_way(stopping, *its->m_shape, place_and_scale(from, {1, 1, 1}), way, &first);
    if (touches) *touches = found;
    if (!found) return from;
    if (touch) *touch = first.m_touch;
    return plus(from, times({way.x, way.y, 0}, first.m_touch.m_contact.m_share));
}

void CMorphBallMovement::turned_off() {
    use_collider(usual_collider());
    m_hittable = usual_collider();
    stick_last = stick_taken = {0, 0};
    m_stick_x = m_stick_y = 0;
    asks_for_samus = StandsUp::kNothing;
    before_samus_seconds = 0;
}

void CMorphBallMovement::stop(bool starts_action) {
    CPlayerMovement::stop(starts_action);
    slides_seconds = 0;
    throws_since_ground = 0;
    rises_off_wall = false;
}

void CMorphBallMovement::ground_changed() {
    CPlayerMovement::ground_changed();
    if (on_ground) throws_since_ground = 0;
}

void CMorphBallMovement::lose_speed_again() {
    loses_speed = true, loses_on_ground = loses_once_turned = false;
    slides_seconds = 0;
}

void CMorphBallMovement::input_ends() {
    lose_speed_again();
    how_much = 0;
    m_stick_x = m_stick_y = 0;
    stick_last = stick_taken = {0, 0};
    way = real_speed = {0, 0, 0};
    takes_stick = true;
}

void CMorphBallMovement::input_begins() {
    input_ends();
    free_stick();
}

void CMorphBallMovement::landed() {
    seconds_in_air = seconds_on_ground = 0;
    jumps = holds_jump = false;
    falling_seconds = 0;
}

void CMorphBallMovement::fall_ended() {
    if (in_air) in_air = false, air_changed();
    lose_speed_again();
    speed.y = speed.z = 0;
    rises_off_wall = false;
}

void CMorphBallMovement::find_collider() {
    if (!collider())
        if (Collider* const usual = usual_collider()) m_hittable = usual;
    CPlayerMovement::find_collider();
}

void CMorphBallMovement::ask_for_nothing() {
    m_way = {0, 0, 0};
    m_way_much = 0;
    ask_to_go(m_way, nullptr, m_way_much);
    m_stick_x = m_stick_y = 0;
}

void CMorphBallMovement::find_ground_below() {
    Touch found;
    Collider* const usual = usual_collider();
    // FIX (A): without a level or a collider the original reads through null.
    const bool holds = g_level_shapes && usual &&
                       find_ground(g_level_shapes->m_space, m1C8, *usual, entity->place.place(), {kDown, 20, std::numeric_limits<float>::max(), 0, kFlattest}, nullptr, &found);
    if (gives_way(found)) {
        if (on_ground) on_ground = false, ground_changed();
        keep_touch(Touch());
        return;
    }
    if (!in_air && on_ground != holds) on_ground = holds, ground_changed();
    keep_touch(found);
}

void CMorphBallMovement::keep_touch(const Touch& given) {
    if (gives_way(given)) return find_ground_below();
    CPlayerMovement::keep_touch(given);
}

void CMorphBallMovement::take_step(float delta) {
    CPlayerMovement::take_step(delta);
    if (!g_level_shapes) return;
    farthest = canonical(entity->mC0 / g_clock->m_delta);
    if (before_samus_seconds > 0) before_samus_seconds = canonical(before_samus_seconds - delta), before_samus_seconds = before_samus_seconds > 0 ? before_samus_seconds : 0;
    hear(delta);
    roll(delta);
}

// Forced to the left or down the stick is only pressed, not held, so the ball doesn't go there.
void CMorphBallMovement::hear_forced_stick() {
    const auto hears = [this](PlayerAction action, InputEvent event, float value) {
        if (m_hears.m_messages.size() < m_hears.m_most) m_hears.m_messages.push_back({.action = action, .event = event, .value = value});
    };
    const Vector2 last = stick_last;
    for (const auto& [action, now, before] : {std::tuple{PlayerAction::kMove, m_stick.x, last.x}, std::tuple{PlayerAction::kLook, m_stick.y, last.y}}) {
        if (before == 0 && now != 0) hears(action, InputEvent::kPressed, now);
        if (now > 0) hears(action, InputEvent::kHeld, now);    // and as the free aim's stick, which only the Spider Ball asks for
        else if (before != 0 && now == 0) hears(action, InputEvent::kReleased, now);
    }
}

// Left out: the Spider Ball's button and the free aim's stick, which it goes by.
void CMorphBallMovement::hear(float delta) {
    const auto* const input = dynamic_cast<const CInputComponent*>(entity->way(Way::kInput));
    if (!input || input->m_is_deaf) {
        m_hears.m_messages.clear();
    } else {
        since_x = canonical(since_x + delta);
        since_y = canonical(since_y + delta);
    }
    if (m_stick_is_forced) hear_forced_stick();
    bool asked = false, held = false;
    for (const PlayerActionMessage& message : std::exchange(m_hears.m_messages, {})) {
        const float value = message.value;
        const bool to_side = message.action == PlayerAction::kMove;
        if (message.action == PlayerAction::kLoosingInputs && message.event == InputEvent::kPressed) input_ends();
        if (message.action == PlayerAction::kJump) {
            if (message.event == InputEvent::kPressed && may_jump()) jump();
            if (message.event == InputEvent::kHeld) held = true;
        }
        if (!to_side && message.action != PlayerAction::kLook) continue;
        switch (message.event) {
            case InputEvent::kPressed:
                if (to_side) since_x = 0; else pushed_y = true, since_y = 0;
                break;
            case InputEvent::kHeld:
                if (to_side) {
                    stick_last.x = stick_taken.x = value;
                    asked = true;
                    break;
                }
                if (std::abs(stick_last.y) > 0 && std::abs(value) > 0 && side(stick_last.y) != side(value)) pushed_y = true;
                stick_last.y = value;
                if (!takes_stick && !(pushed_y && whole(std::abs(value)) >= whole(0.75f))) break;
                stick_taken.y = value;
                pushed_y = false;
                asked = true;
                break;
            case InputEvent::kReleased:
                (to_side ? stick_taken.x : stick_taken.y) = (to_side ? stick_last.x : stick_last.y) = 0;
                asked = true;
                break;
        }
    }
    takes_stick = false;
    if (!held) holds_jump = false;
    if (!asked) {
        m_stick_x = m_stick_y = 0;
        return;
    }
    const float x = stick_taken.x, much = std::abs(x);
    m_way = times({x, 0, 0}, canonical(1.0f / canonical(canonical(std::sqrt(canonical(x * x))) + 0x1.a36e2ep-14f)));   // 0.0001
    m_way_much = whole(much) <= whole(0.1f) ? 0.0f : whole(much) <= whole(0.7f) ? 0.5f : 1.0f;
    ask_to_go(m_way, whole(much) > whole(0.3f) ? &m_way : nullptr, m_way_much);
    constexpr float kFresh = 0.2f;
    m_stick_x = whole(since_x) < whole(kFresh) ? stick_taken.x : 0;
    m_stick_y = whole(since_y) < whole(kFresh) ? stick_taken.y : 0;
}

bool CMorphBallMovement::may_jump() {
    static const StringId kSpringBall("ITEM_SPRING_BALL");
    auto* const items = dynamic_cast<CInventoryComponent*>(entity->way(Way::kInventory));
    if (!items || items->whole_amount(kSpringBall) < 1 || in_air) return false;
    if (kept_touch.m_collider) return std::bit_cast<uint32_t>(kept_touch.m_contact.m_toward.y) <= 0xBF7AE148 || !gives_way(kept_touch);   // -0.98: a floor that is nearly level
    Touch found;
    const Collider* const its = collider();
    if (!g_level_shapes || !its) return false;       // FIX (A): the original reads through null
    return find_ground(g_level_shapes->m_space, stopping_too, *its, entity->place.place(), {kDown, 20, std::numeric_limits<float>::max(), 0, kFlattest}, nullptr, &found) && !gives_way(found);
}

void CMorphBallMovement::jump() {
    static const StringId kBoots("ITEM_HIGH_JUMP_BOOTS");
    if (!on_ground && crt::gt_or_nan(seconds_in_air, late_jump)) return;
    auto* const items = dynamic_cast<CInventoryComponent*>(entity->way(Way::kInventory));
    speed.y = items && items->whole_amount(kBoots) >= 1 ? high_jump_y : jump_y;
    if (is_slowed()) speed.y = canonical(CTunablePlayerMovement::s_tunable.slow_down_impulse_factor * speed.y);
    jump_began();
}

// Left out: one of two sounds, by chance (0x00593378).
void CMorphBallMovement::jump_began() {
    if (!in_air) in_air = true, air_changed();
    jumps = holds_jump = true;
    falling_seconds = m220 = 0;
    speed.z = 0;
}

// Away from the ground that it lies on, straight up without any, and to the side when the bomb isn't under its middle.
// Left out: that something forbids it (the game's +0x130 and +0x134), which nothing ported does; and the Spider Ball, which lets go when the bomb is near enough.
void CMorphBallMovement::thrown_by_bomb(const Vector3& from) {
    static const StringId kBoots("ITEM_HIGH_JUMP_BOOTS");
    ++throws_since_ground;
    constexpr float kAside = 600, kFastestFall = 880, kNoStick = 0.2f;
    const Vector3& toward = kept_touch.m_contact.m_toward;
    const Vector3 up = kept_touch.m_collider ? one_of_eight({-toward.x, -toward.y, -toward.z}) : Vector3{0, 1, 0};
    const Vector3 at = entity->place.place(), off{canonical(at.x - from.x), canonical(at.y - from.y), 0};
    Vector3 then{0, 0, 0};
    const auto keeps_speed = [this] { loses_speed = false, loses_on_ground = loses_once_turned = true; };
    if (dot(off, up) > 0) {
        if (!in_air) throws_since_ground = 1, in_air = true, air_changed();
        const float goes = dot(speed, up);
        auto* const items = dynamic_cast<CInventoryComponent*>(entity->way(Way::kInventory));
        float throws = items && items->whole_amount(kBoots) != 0 ? high_jump_y : jump_y;
        if (is_slowed()) {                           // each throw is weaker than the one before
            const CTunableMorphBallMovement& its = CTunableMorphBallMovement::s_tunable;
            const float by[] = {its.water_bomb_first_impact_factor, its.water_bomb_first_impact_factor, its.water_bomb_second_impact_factor, its.water_bomb_third_impact_factor,
                                its.water_bomb_fourth_impact_factor, its.water_bomb_fifth_impact_factor};
            throws = canonical(by[std::min(throws_since_ground, 5u)] * canonical(CTunablePlayerMovement::s_tunable.slow_down_impulse_factor * throws));
        }
        if (canonical(throws * throws) < goes) then = times(up, goes);   // the original compares with the square, so hardly ever
        else then = up.y > 0 ? times(up, throws) : times(times(up, throws), 0.5f);
        keeps_speed();
        constexpr uint16_t kActions = uint16_t(PlayerAction::kJump) | uint16_t(PlayerAction::kMove) | uint16_t(PlayerAction::kLook);
        if (whole(then.y) < whole(0.7f))
            if (auto* const input = dynamic_cast<CInputComponent*>(entity->way(Way::kInput))) input->ignore_for(kNoStick, {.actions = kActions, .to_right = true, .to_left = true}, false);
    }
    const Vector3 aside{canonical(up.y - up.z * 0.0f), canonical(up.z * 0.0f - up.x), canonical(up.x * 0.0f - up.y * 0.0f)};
    then = plus(then, times(aside, dot(speed, aside)));
    const float is_aside = dot(off, aside), much = canonical(entity->mC0 * 0.5f);
    if (is_aside > much || is_aside < -much) {
        const float by = is_aside > much ? kAside : -kAside;
        then = plus(then, times(aside, by));
        if (is_aside > much ? aside.y > 0.9f : aside.y < -0.9f) then = plus(then, times(aside, by));
        keeps_speed();
    }
    if (then.y < -kFastestFall) then.y = -kFastestFall, then = times(over_length(then), kFastestFall);
    speed = then;
    jumps = false;
}

void CMorphBallMovement::ask_to_go(const Vector3& to, const Vector3* to_look, float much) {
    if (!is_enabled || !entity || !entity->on || !entity->in_play()) return;
    was_asked = true;
    const bool stays = cannot_steer();
    way = to;
    if (in_air) {
        if (stays) way.x = 0;
        else if (side(way.x) * side(speed.x) < 0) {
            speed.x = -speed.x;                      // it turns round at once, as fast as before
            if (!loses_speed && loses_once_turned) lose_speed_again();
        }
    }
    if (to_look) {
        look = *to_look;
        if (in_air && stays && side(speed.x)) look = {static_cast<float>(side(speed.x)), 0, 0};
    }
    how_much = much;
}

// The time in which it goes through creatures runs out here a second time, as Samus's does.
void CMorphBallMovement::count(float delta) {
    const auto runs_out = [delta](float& seconds) {
        if (seconds > 0) seconds = canonical(seconds - delta), seconds = seconds <= 0 ? 0 : seconds;
    };
    runs_out(slides_seconds);
    runs_out(through_creatures_seconds);
    if (!in_air) {
        jumps = holds_jump = false;
        falling_seconds = 0;
        rises_off_wall = false;
        return;
    }
    falling_seconds = crt::ge_or_nan(speed.y, 0) ? 0 : canonical(falling_seconds + delta);
    if (rises_off_wall && whole(falling_seconds) > whole(0.06f)) rises_off_wall = false;
}

bool CMorphBallMovement::stands() const {
    if (in_air || !kept_touch.m_collider) return false;
    return on_ground || (m1B4 == 0 && !(near(way.x, 0, kNothing) && near(way.y, 0, kNothing) && near(way.z, 0, kNothing)));
}

void CMorphBallMovement::go_faster(const Vector3& along, float delta) {
    if (!(how_much > 0)) return;
    const float goes = dot(along, speed), kept = std::abs(canonical(goes * (in_air ? 0.75f : 0.0f)));
    float then = way.x > 0 && goes < 0 ? kept : way.x < 0 && goes > 0 ? -kept : goes;
    then = canonical(then + canonical(way.x * canonical(delta * 2000.0f)));
    const float most = !stands() ? air_running_x : is_slowed() ? canonical(g_slowed_time * running_x) : running_x;   // @ 0x005B2348
    then = then <= -most ? -most : then >= most ? most : then;
    speed = plus(speed, times(along, canonical(then - goes)));
}

// A speed that would turn round is none.
void CMorphBallMovement::slow_down(const Vector3& along, float delta) {
    if (!loses_speed || !near(how_much, 0, kNothing) || !near(slides_seconds, 0, kNothing)) return;
    const float goes = dot(along, speed);
    float left = canonical(goes - canonical(friction * canonical(goes * delta)));
    if (goes > 0 ? left < 0 : left > 0) left = 0;
    speed = plus(speed, times(along, canonical(left - goes)));
}

// More of it on the way up of a jump whose button was let go.
void CMorphBallMovement::add_its_gravity(const Vector3& along) {
    constexpr float kPull = 3700;                    // from 0x00339574
    if (!falls()) return;
    Vector3 down = times(kDown, !holds_jump && jumps && speed.y > 0 ? canonical(usual_rise * kPull) : kPull);
    if (stands()) down = plus(down, times(along, -dot(along, down)));
    added = plus(added, down);
}

// One turn for each length of its edge, by how wide the entity is. Left out: on ground that turns itself (+0x208), and six times as much
// while +0x460 is set, which its way 1 never leaves set.
Vector3 CMorphBallMovement::turned_by_rolling(const Vector3& angles, float to_x) const {
    constexpr float kTurn = 0x1.921fb6p+2f;          // 6.283185
    const float turns = canonical(std::abs(canonical(to_x - origin.x)) / canonical(entity->mC0 * kTurn));
    float z = angles.z;
    if (to_x > origin.x) z = canonical(z - canonical(turns * kTurn));
    else if (to_x < origin.x) z = canonical(z + canonical(turns * kTurn));
    return within_half_turn({angles.x, angles.y, z});
}

void CMorphBallMovement::fall_into_gap() {
    constexpr float kSeconds = 0.6f, kLeast = 70.0f, kFastest = -500.0f;   // the last two from 0x006C5788
    m220 = m1B4 = kSeconds;
    const float kept = canonical(std::abs(real_speed.x) * kSeconds), down = canonical(canonical(speed.y + kFastest) * 0.5f);
    speed.x = canonical(static_cast<float>(side(real_speed.x)) * (kept < kLeast ? kLeast : kept));
    speed.y = kFastest < down ? kFastest : down;
    drop(canonical(late_jump + 0x1p-23f));           // too late for a jump
}

void CMorphBallMovement::move_through_level(StepFrame& frame) {
    MoveOptions options;
    options.m_rounds = 2;
    options.m0C = 2;
    options.m_thing = collider();
    if (!options.m_thing) return;                    // FIX (A): the original reads through null
    options.m_layers = options.m_pushing = goes_through_creatures() ? stopping : stopping_too;
    options.m_pushing_last = stopping;
    Motion motion;
    motion.m_seconds = frame.seconds;
    motion.m_place = frame.from.place(), motion.m_angles = frame.from.angles(), motion.m_angles.z = 0;
    motion.m_more_speed = more_speed, motion.m_speed = speed, motion.m_added = added;
    motion.m40 = frame.m60, motion.m_carried = frame.carried;
    motion.m_flattest = kFlattest;
    MoveState state;
    const Moved moved = move(options, motion, &state, this);
    frame.to.put_at(moved.m_place);
    speed = moved.m_speed, added = moved.m_added;
    find_crushing(state);
}

// A block that gives way under the ball lets it through, and it falls.
bool CMorphBallMovement::touched(const Touch& touch, const MoveRound& round) {
    if (is_crushed_by(touch)) return false;
    CCharacterMovement::touched(touch, round);
    const Vector3 &at = touch.m_contact.m_at, from = entity->place.place();
    const Vector3 toward{canonical(at.x - from.x), canonical(at.y - from.y), canonical(at.z - from.z)};
    Block* const block = find_block(touch, &toward);
    if (!block || block->m_kind != BlockKind::kWeight) return true;
    if (std::bit_cast<uint32_t>(touch.m_contact.m_normal.y) > 0xB4000000 || whole(touch.m_contact.m_toward.y) > 0x34000000) return true;
    g_level_blocks->stand_on(*block);
    if (whole(g_time_speed) < whole(1.0f)) return true;
    fall_into_gap();
    round.m_state.m_speed = speed;
    return true;
}

bool CMorphBallMovement::find_ground_at(const MoveOptions& options, const MoveState& state, float below, Touch& found) const {
    return find_ground(g_level_shapes->m_space, m1C8, *options.m_thing, state.m_place, {kDown, below, std::numeric_limits<float>::max(), 0, kFlattest}, nullptr, &found);
}

// Nothing holds it up. If it was on the ground, there may still be some a little below.
void CMorphBallMovement::look_below(const MoveOptions& options, const MoveState& state) {
    if (in_air) return;
    Touch found;
    if (const bool holds = find_ground_at(options, state, 40, found); on_ground != holds) on_ground = holds, ground_changed();
    if (on_ground) return;
    if (!in_air) in_air = true, air_changed();
    kept_touch.m_collider = {}, kept_touch.m_contact.m_says = 0;
}

void CMorphBallMovement::round_done(const MoveRound& round) {
    keep_smart_object(round);
    MoveState& state = round.m_state;
    if (!state.m_ground.m_collider) return look_below(round.m_options, state);
    // Left out: the queen's mouth, which holds the ball (+0x4E4).
    constexpr uint32_t kSmart = 0x40;
    const Vector3 before = along_floor(in_air, kept_touch);
    if (state.m_ground.m_collider->m_layers & (m1C8 | kSmart)) keep_touch(state.m_ground);
    const bool lands = in_air;
    if (lands) in_air = false, air_changed();
    Touch found;
    const bool holds = find_ground_at(round.m_options, state, 20, found) && !gives_way(found);
    if (on_ground != holds) on_ground = holds, ground_changed();
    if (lands) landed();
    if (lands && stands()) {                         // what it had along x goes along the floor now
        const Vector3 along = along_floor(false, kept_touch);
        for (Vector3* const each : {&state.m_speed, &state.m_way_speed}) *each = plus(*each, times(along, canonical(dot(*each, before) - dot(*each, along))));
    }
    if (holds) stand_on(kept_touch.m_collider.get());
}

void CMorphBallMovement::done(const MoveOptions& options, const Motion&, MoveState& state) {
    if (!state.m_ground.m_collider) return look_below(options, state);
    Touch found;
    const bool holds = find_ground_at(options, state, 20, found);
    if (holds && in_air) in_air = false, air_changed();
    if (on_ground != holds) on_ground = holds, ground_changed();
}

void CMorphBallMovement::ask_to_stand_up() {
    if (asks_for_samus == StandsUp::kNothing && whole(m_stick_y) >= whole(0.65f)) asks_for_samus = StandsUp::kCrouched;
    const StandsUp how = std::exchange(asks_for_samus, StandsUp::kNothing);
    if (before_samus_seconds <= 0 && how != StandsUp::kNothing) ask_for_samus(*g_game, true, false, how, StringId(), false);
}

// Left out: the boost, which only some hits end.
void CMorphBallMovement::thrown(const Vector3& by) {
    ask_for_nothing();
    set_speed(by);
    constexpr uint16_t kActions = uint16_t(PlayerAction::kJump) | uint16_t(PlayerAction::kMove) | uint16_t(PlayerAction::kLook);
    if (auto* const input = dynamic_cast<CInputComponent*>(entity->way(Way::kInput))) input->ignore_for(hit_without_stick, {.actions = kActions, .to_right = true, .to_left = true}, false);
    no_stick_seconds = hit_without_stick;
    slides_seconds = hit_without_friction;
    takes_stick = true;
}

// Left out: what holds the ball, the queen, lets go of it (0x00306D4C).
void CMorphBallMovement::dies() { ask_for_samus(*g_game, false, true, StandsUp::kCrouched, StringId(), false); }

// Left out: a push to the right of all that move while the game object's +0x14C is set (0x002DD6F0); ground that turns with it (0x002DD7F4).
void CMorphBallMovement::roll(float delta) {
    if (!is_enabled || !entity->on || !entity->in_play()) return;
    count_through_creatures(delta);
    if (!loses_speed && loses_on_ground && !in_air) lose_speed_again();
    count(delta);
    StepFrame frame;
    frame.seconds = delta;
    frame.from = frame.to = entity->place;
    origin = frame.from.place();
    origin_angles = frame.from.angles();
    const Vector3 along = along_floor(in_air, kept_touch);
    go_faster(along, delta);
    const float wanted_x = canonical(origin.x + canonical(speed.x * delta));   // it turns as if nothing were in its way
    add_its_gravity(along);
    slow_down(along, delta);
    constexpr float kFastestDown = -10000;           // from 0x0033BCE0
    speed.y = speed.y <= kFastestDown ? kFastestDown : speed.y >= fastest_up ? fastest_up : speed.y;
    frame.go(entity->actor_class->scale, speed, added);
    if (!goes_through_all()) move_through_level(frame);
    if (!(jumps && speed.y != 0) && is_over_gap()) {
        fall_into_gap();
        const Vector3 there = frame.to.place(), here = frame.from.place();
        frame.to.put_at(times(plus(there, here), 0.5f));
    }
    find_ground_height(frame);
    frame.to.take_angles(turned_by_rolling(frame.to.angles(), wanted_x));
    frame.put(*entity);
    find_real_speed(delta);
    if (no_stick_seconds > 0) {
        no_stick_seconds = canonical(no_stick_seconds - delta);
        if (no_stick_seconds < 0) takes_stick = true;
    }
    ask_to_stand_up();
}

}  // namespace msr::game
