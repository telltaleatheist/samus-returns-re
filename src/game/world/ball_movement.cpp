#include "game/world/ball_movement.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <utility>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/math/angles.h"
#include "game/reflection/declare.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/actor_class.h"
#include "game/world/audio_component.h"
#include "game/world/blocks.h"
#include "game/world/collision_component.h"
#include "game/world/diggernaut_ai.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/held_player.h"
#include "game/world/inventory_component.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"
#include "game/world/player_in_water.h"
#include "game/world/player_life.h"
#include "game/world/queen_ai.h"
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

// How much of its speed the stick asks for.
float how_far(float pushed) { return whole(pushed) <= whole(0.1f) ? 0.0f : whole(pushed) <= whole(0.7f) ? 0.5f : 1.0f; }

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
    for (const Handle<Collider>& each : m_listens_to)
        if (Collider* const its = each.get()) its->remove(*this);
    if (CInputComponent* const heard = input_of(entity)) heard->remove(m_hears);
}

void CMorphBallMovement::prepare() {
    CInputComponent* const heard = input_of(entity);
    if (!heard) return;
    heard->remove(m_hears);
    heard->add(m_hears);
}

void CMorphBallMovement::begins_to_play(CEntity* before) {
    CPlayerMovement::begins_to_play(before);
    if (!before) return;
    before_samus_seconds = 0;
    const auto* const hers = dynamic_cast<const CSamusMovement*>(before->way(Way::kSamusMovement));
    if (hers && hers->jumps_off_wall) rises_off_wall = true;
}

void CMorphBallMovement::move_as(BallWay to, Looks how) {
    if (moves_as != to) return begin_moving_as(to, how);
    if (to != BallWay::kRolls || !m_holds_on) return;
    set_holds_on(false);
    if (how != Looks::kStays) look_like_spider(false, how == Looks::kFlashes);
}

void CMorphBallMovement::shaken_off() {
    if (moves_as != BallWay::kHolds) return;
    move_as(BallWay::kRolls, Looks::kChanges);
    no_hold_seconds = keeps_look_seconds = 1.0f;
    holds_what_is_new = false;
}

void CMorphBallMovement::begin_moving_as(BallWay to, Looks how) {
    end_rolling_sound();
    const BallWay before = moves_as;
    if (to == BallWay::kRolls || !holds_player()) {
        moves_as = to;
        if (how != Looks::kStays) look_like_spider(moves_as != BallWay::kRolls, how == Looks::kFlashes);
    }
    slides_back = false;
    use_collider(usual_collider());
    m_hittable = usual_collider();
    if (is_on_surface() && in_air) in_air = false, air_changed();
    if (auto* const life = dynamic_cast<CPlayerLifeComponent*>(entity->way(Way::kLife))) life->m_hurts_in_flight = to == BallWay::kFlies;
    if (before == BallWay::kFlies && !flies()) end_flight();
    switch (to) {
        case BallWay::kRolls: {
            m_lost_it = m_at_corner = false;
            in_oil_seconds = 0;
            set_holds_on(false);
            end_dust(), end_oil();
            const bool touches = kept_touch.m_collider.get() != nullptr;
            const float up = kept_touch.m_contact.m_normal.y;
            const bool is_ceiling = touches && up < 0;
            if (is_ceiling) go_on_from_ceiling(), jumped_off = true;
            else takes_stick = true;
            const bool holds = touches && whole(up) > whole(-kFlattest) && before != BallWay::kFlies;
            const auto air = [&] { if (in_air != !holds) in_air = !holds, air_changed(); };
            if (!is_ceiling) air();
            if (on_ground != holds) on_ground = holds, ground_changed();
            if (is_ceiling) air();
            if (!holds) seconds_in_air = canonical(late_jump + 0x1.4f8b58p-17f);   // too late for a jump
            if (is_ceiling) return;
            break;
        }
        case BallWay::kHolds:
            no_hold_seconds = in_oil_seconds = 0;
            takes_stick = true;
            if (before == BallWay::kSlides) return end_oil();
            if (!on_ground) on_ground = true, ground_changed();
            stops_once_it_holds = true;
            break;
        case BallWay::kFlies: return set_out();
        case BallWay::kSlides:
            no_hold_seconds = 0;
            end_dust();
            return ask_for_nothing();
        case BallWay::kRidesAlong:
            m_ground_angle = kept_touch.m_collider ? turn_of(*kept_touch.m_collider.get()) : 0;
            return;
    }
    ask_for_nothing();
    find_ground_below();
}

void CMorphBallMovement::level_changed() {
    CPlayerMovement::level_changed();
    move_as(BallWay::kRolls, Looks::kFlashes);
}

void CMorphBallMovement::start_over_from_here() {
    CPlayerMovement::start_over_from_here();
    if (moves_as == BallWay::kHolds) move_as(BallWay::kRolls, Looks::kFlashes);
}

// The stick still says to go on, now by the side to which the ball went.
void CMorphBallMovement::go_on_from_ceiling() {
    const float to = static_cast<float>(side(m_goes.x)), much = std::abs(stick_taken.x);
    m_way = {whole(std::abs(m_goes.x)) > whole(0.3f) ? to : 0, 0, 0};
    m_way_much = how_far(much);
    ask_to_go(m_way, nullptr, m_way_much);
    m_stick_x = canonical(much * to), m_stick_y = 0;
}

void CMorphBallMovement::stops_playing(CEntity*) {
    end_flight();
    hold_inside(nullptr);
}

void CMorphBallMovement::turned_on() {
    find_ground_below();
    takes_stick = true;
    begin_moving_as(BallWay::kRolls, Looks::kFlashes);
    show_part_of_spider(false);
    set_holder(nullptr);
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
    move_as(BallWay::kRolls, Looks::kFlashes);
    use_collider(usual_collider());
    m_hittable = usual_collider();
    look_like_spider(false, false);
    stick_last = stick_taken = {0, 0};
    m_stick_x = m_stick_y = 0;
    asks_for_samus = StandsUp::kNothing;
    before_samus_seconds = 0;
    m_holds_on = m_is_spider = false;
    spider_seconds = 0;
    end_rolling_sound();
}

void CMorphBallMovement::stop(bool starts_action) {
    CPlayerMovement::stop(starts_action);
    slides_seconds = 0;
    no_fall_sound_seconds = 0;
    throws_since_ground = 0;
    rises_off_wall = m_meets_mouth = false;
}

void CMorphBallMovement::air_changed() {
    CPlayerMovement::air_changed();
    if (in_air || no_fall_sound_seconds > 0) return;
    static const StringId kFalls("actors/morphball/mball_fall_01.wav"), kOther("actors/morphball/mball_fall_02.wav");
    no_fall_sound_seconds = 0.35f;
    sound_of(*entity, any_of({&kFalls, &kOther}), {.volume = 0.35f, .near = 500, .far = 50000, .pitch = 1});
}

void CMorphBallMovement::stand_at(const Vector3& place) {
    CPlayerMovement::stand_at(place);
    const auto* const model = dynamic_cast<const CModelUpdaterComponent*>(entity->way(Way::kModelUpdater));
    if (Vector3 at; !model || !CCharacterMovement::find_ground_below(entity->place.place(), model->m_floor, &at)) return;   // FIX (A): the original reads through null
    if (in_air) fall_ended();
    landed();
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
    if (!flies()) how_much = 0;
    since_turned = 0;
    m_stick_x = m_stick_y = 0;
    stick_last = stick_taken = {0, 0};
    way = real_speed = {0, 0, 0};
    takes_stick = takes_button = true;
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
    rises_off_wall = m_was_in = false;
    m_inside = EntityHandle();
}

void CMorphBallMovement::find_collider() {
    if (!collider())
        if (Collider* const usual = usual_collider()) m_hittable = usual;
    if (m_waits_for_room) use_when_room(*m_waits_for_room);
    CPlayerMovement::find_collider();
}

void CMorphBallMovement::use_when_room(Collider& to) {
    constexpr float kSame = 0x1.0624dep-10f;         // 0.001
    if (collider() == &to) return;
    const Vector3 before = entity->place.place();
    Vector3 at = before;
    if (!find_room(at, stopping, to.m_shape.get())) {
        m_waits_for_room = &to;
        return;
    }
    use_collider(&to);
    m_hittable = &to;
    const auto is_same = [](float was, float now) { return !(was < canonical(now - kSame)) && !(canonical(now + kSame) < was); };
    if (!is_same(before.x, at.x) || !is_same(before.y, at.y) || !is_same(before.z, at.z)) entity->place.put_at(at);
    m_waits_for_room = nullptr;
}

void CMorphBallMovement::use_collider_of_held(bool held) {
    static const StringId kOwn("Character"), kHeld("CharacterAbsorbing");
    auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision));
    if (Collider* const its = colliders ? colliders->find(held ? kHeld : kOwn) : usual_collider()) use_when_room(*its);   // FIX (A): without one the original reads through null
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
                       find_ground(g_level_shapes->m_space, m1C8, *usual, entity->place.place(), {toward_ground(), 20, std::numeric_limits<float>::max(), 0, flattest()}, nullptr, &found);
    if (gives_way(found)) {
        if (on_ground) on_ground = false, ground_changed();
        keep_touch(Touch());
    } else {
        if (!in_air && on_ground != holds) on_ground = holds, ground_changed();
        keep_touch(found);
    }
    forget_edges();
}

void CMorphBallMovement::keep_touch(const Touch& given) {
    if (gives_way(given)) return find_ground_below();
    if (const Collider* const its = given.m_collider.get()) find_outline(given, *its);
    CPlayerMovement::keep_touch(given);
}

// The outline that it lies on, if it isn't the one before.
void CMorphBallMovement::find_outline(const Touch& given, const Collider& on) {
    if (!on.m_shape || on.m_shape->kind() != ShapeKind::kPolygons) {
        m_polygons = nullptr, m_polygon = nullptr;
        m_made_of = 1;
        return;
    }
    m_polygons = static_cast<const PolygonsShape*>(on.m_shape.get());
    const uint32_t number = given.m_edge >> 16 & 0x7FFF;
    const Polygon* const its = number < m_polygons->m_polygons.size() ? m_polygons->m_polygons.begin() + number : nullptr;
    if (its == m_polygon) return;
    const Vector3& normal = given.m_contact.m_normal;
    if (kept_touch.m_collider && dot(m_goes, {-normal.y, normal.x, 0}) == 0) m_goes = kept_touch.m_contact.m_normal;
    m_polygon = its;
    m_edge = kNoEdge;
    find_edges(given, true);
}

void CMorphBallMovement::take_step(float delta) {
    CPlayerMovement::take_step(delta);
    if (!g_level_shapes) return;
    farthest = canonical(entity->mC0 / g_clock->m_delta);
    if (before_samus_seconds > 0) before_samus_seconds = canonical(before_samus_seconds - delta), before_samus_seconds = before_samus_seconds > 0 ? before_samus_seconds : 0;
    hear(delta);
    if (is_inside_queen()) step_inside(delta);
    else roll(delta);
    if (!std::exchange(m_meets_mouth, false)) return;
    const CEntity* const boss = game_entities().m_boss.get();
    if (auto* const queen = boss ? dynamic_cast<CQueenAIComponent*>(boss->way(Way::kAI)) : nullptr) queen->takes_in();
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

// As it flies off by the Spider Boost only the button that holds on is heard. Left out: the free aim's stick (+0x1FC), which nothing of its own reads.
void CMorphBallMovement::hear(float delta) {
    const auto* const input = dynamic_cast<const CInputComponent*>(entity->way(Way::kInput));
    if (!input || input->m_is_deaf) {
        m_hears.m_messages.clear();
    } else {
        since_turned = canonical(since_turned + delta);
        since_x = canonical(since_x + delta);
        since_y = canonical(since_y + delta);
        if (!m_hears.m_messages.empty()) set_holds_on(false);
    }
    if (m_stick_is_forced) hear_forced_stick();
    bool asked = false, held = false;
    const auto turns = [this] { m_way_before = m_way, since_turned = 0; };
    const auto turns_round = [](float last, float now) { return std::abs(last) > 0 && std::abs(now) > 0 && side(last) != side(now); };
    for (size_t i = 0; i < m_hears.m_messages.size(); ++i) {   // the rest is lost when its input ignores something from now on
        const PlayerActionMessage message = m_hears.m_messages[i];
        const float value = message.value;
        if (flies() && message.action != PlayerAction::kAim) continue;
        const bool to_side = message.action == PlayerAction::kMove;
        if (message.action == PlayerAction::kLoosingInputs && message.event == InputEvent::kPressed) input_ends();
        if (message.action == PlayerAction::kJump) {
            if (message.event == InputEvent::kPressed && may_jump()) jump();
            if (message.event == InputEvent::kHeld && !is_on_surface()) held = true;
        }
        if (message.action == PlayerAction::kAim) {
            if (message.event == InputEvent::kHeld) set_holds_on(!is_player_drained());
            if (message.event == InputEvent::kPressed || (message.event == InputEvent::kHeld && takes_button)) m_asks_to_hold = true;
            if (message.event == InputEvent::kReleased) m_asks_to_hold = false;
        }
        if (!to_side && message.action != PlayerAction::kLook) continue;
        switch (message.event) {
            case InputEvent::kPressed:
                if (to_side) pushed_x = true, since_x = 0; else pushed_y = true, since_y = 0;
                break;
            case InputEvent::kHeld:
                if (to_side) {
                    if (turns_round(stick_last.x, value)) pushed_x = true, turns();
                    stick_last.x = value;
                    if (!takes_stick && is_on_surface() && !(pushed_x && whole(std::abs(value)) >= whole(0.75f))) break;
                    stick_taken.x = value;
                    pushed_x = false;
                    asked = true;
                    break;
                }
                if (turns_round(stick_last.y, value)) pushed_y = true, turns();
                stick_last.y = value;
                if (!takes_stick && !(pushed_y && whole(std::abs(value)) >= whole(0.75f))) break;
                stick_taken.y = value;
                pushed_y = false;
                asked = true;
                break;
            case InputEvent::kReleased:
                turns();
                (to_side ? stick_taken.x : stick_taken.y) = (to_side ? stick_last.x : stick_last.y) = 0;
                asked = true;
                break;
        }
    }
    m_hears.m_messages.clear();
    takes_stick = takes_button = false;
    if (!held) holds_jump = false;
    if (!asked) {
        m_stick_x = m_stick_y = 0;
        return;
    }
    float much = std::abs(stick_taken.x);
    if (is_on_surface()) {
        if (!follow_stick(much)) return;
    } else {
        const float x = stick_taken.x;
        m_way = times({x, 0, 0}, canonical(1.0f / canonical(canonical(std::sqrt(canonical(x * x))) + 0x1.a36e2ep-14f)));   // 0.0001
    }
    m_way_much = how_far(much);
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
    if (moves_as != BallWay::kRolls) return true;
    Touch found;
    const Collider* const its = collider();
    if (!g_level_shapes || !its) return false;       // FIX (A): the original reads through null
    return find_ground(g_level_shapes->m_space, stopping_too, *its, entity->place.place(), {kDown, 20, std::numeric_limits<float>::max(), 0, kFlattest}, nullptr, &found) && !gives_way(found);
}

void CMorphBallMovement::jump() {
    static const StringId kBoots("ITEM_HIGH_JUMP_BOOTS");
    if (!on_ground && crt::gt_or_nan(seconds_in_air, late_jump)) return;
    auto* const items = dynamic_cast<CInventoryComponent*>(entity->way(Way::kInventory));
    float speed_up = items && items->whole_amount(kBoots) >= 1 ? high_jump_y : jump_y;
    if (is_slowed()) speed_up = canonical(CTunablePlayerMovement::s_tunable.slow_down_impulse_factor * speed_up);
    if (moves_as != BallWay::kRolls) jump_off(speed_up);
    else speed.y = speed_up;
    jump_began();
}

void CMorphBallMovement::jump_began() {
    static const StringId kJumps("actors/morphball/mball_jump_01.wav"), kOther("actors/morphball/mball_jump_02.wav");
    if (!in_air) in_air = true, air_changed();
    jumps = holds_jump = true;
    falling_seconds = m220 = 0;
    speed.z = 0;
    const float share = canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f);
    sound_of(*entity, whole(share) > whole(0.5f) ? kJumps : kOther, {.volume = 0.22f, .near = 5000, .far = 20000, .pitch = 1.5f});
}

// --- what is heard as it rolls ---

CMorphBallMovement::Rolling CMorphBallMovement::rolling() {
    static const StringId kRolls("actors/morphball/loop_morphball.wav"), kSpider("actors/morphball/loop_spiderball.wav");
    static const StringId kOil("actors/morphball/spiderball_oil_loop.wav"), kOilBack("actors/morphball/spiderball_oilmove_loop.wav");
    if (moves_as == BallWay::kSlides) return slides_back ? Rolling{kOilBack, m_oil_back_sound, 1, 0.1f, true} : Rolling{kOil, m_oil_sound, 1, 1, false};
    return moves_as == BallWay::kHolds ? Rolling{kSpider, m_spider_sound, 0.6f, 0.1f, true} : Rolling{kRolls, m_rolls_sound, 0.8f, 0.1f, true};
}

// It is given a loudness as it begins, but has never more than 0.4: this sets it in the same step.
void CMorphBallMovement::sound_rolling(float delta) {
    const Rolling its = rolling();
    if (!look_at_sound(its.sound)) its.sound = sound_of(*entity, its.file, {.volume = its.volume, .near = 500, .far = 5000, .pitch = its.pitch, .loops = true, .ends_with_action = true});
    const auto* const heard = look_at_sound(its.sound);
    if (!heard) return;
    const float by = canonical(delta * 1.8f), louder = canonical(heard->volume + by), higher = canonical(heard->pitch + by);
    set_sound_loudness(its.sound, std::clamp(louder, 0.0f, 0.4f));
    set_sound_pitch(its.sound, its.rises ? std::clamp(higher, 0.0f, 1.1f) : 1.0f);
    place_sound(its.sound, entity->place.place());
}

void CMorphBallMovement::quiet_rolling(float delta) {
    const Rolling its = rolling();
    const auto* const heard = look_at_sound(its.sound);
    if (!heard) return end_rolling_sound();
    if (!(heard->volume > 0)) return;
    const float quieter = canonical(heard->volume - canonical(delta * 2.0f)), lower = canonical(heard->pitch - canonical(delta * 3.0f));
    set_sound_loudness(its.sound, std::clamp(quieter, 0.0f, 0.4f));
    set_sound_pitch(its.sound, std::clamp(lower, 0.3f, 1.1f));
    place_sound(its.sound, entity->place.place());
    if (quieter <= 0) end_sound_of(*entity, its.file, 0);
}

void CMorphBallMovement::end_rolling_sound() {
    const BallWay way = moves_as;
    const bool back = slides_back;
    for (const auto& [as, goes_back] : {std::pair{BallWay::kSlides, true}, {BallWay::kSlides, false}, {BallWay::kHolds, false}, {BallWay::kRolls, false}}) {
        moves_as = as, slides_back = goes_back;
        const Rolling each = rolling();
        end_sound_of(*entity, each.file, 0);
        each.sound = 0;
    }
    moves_as = way, slides_back = back;
}

// Away from the ground that it lies on, straight up without any, and to the side when the bomb isn't under its middle.
// The Spider Ball holds on to the Diggernaut's stunned head all the same.
void CMorphBallMovement::thrown_by_bomb(const Vector3& from) {
    static const StringId kStunnedHead("manicminerbotstunnedhead");
    static const StringId kBoots("ITEM_HIGH_JUMP_BOOTS");
    if (moves_as == BallWay::kRidesAlong || !may_bomb_throw_ball() || is_inside_queen()) return;
    const Collider* const held = moves_as == BallWay::kHolds ? kept_touch.m_collider.get() : nullptr;
    if (held && held->m_part && held->m_part->kind_of(*held) == kStunnedHead) return;
    ++throws_since_ground;
    constexpr float kAside = 600, kFastestFall = 880, kNoStick = 0.2f;
    const Vector3& toward = kept_touch.m_contact.m_toward;
    const Vector3 up = kept_touch.m_collider ? one_of_eight({-toward.x, -toward.y, -toward.z}) : Vector3{0, 1, 0};
    const Vector3 at = entity->place.place(), off{canonical(at.x - from.x), canonical(at.y - from.y), 0};
    if (is_on_surface()) {                           // it lets go, if the bomb is near enough
        if (CTunableMorphBallMovement::s_tunable.squared_distance_to_spider_jump_with_bomb < dot(off, off)) return;
        move_as(BallWay::kRolls, Looks::kStays);
        set_holds_on(true);
    }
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
    was_thrown_now = true;
    jumps = false;
}

// Up, down, a side, or half way between two of them. Up or down and the sides only for what hardly differs.
Vector3 CMorphBallMovement::one_of_eight(const Vector3& way) {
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
    runs_out(no_fall_sound_seconds);
    runs_out(slides_seconds);
    runs_out(through_creatures_seconds);
    if (in_oil_seconds > 0) {
        in_oil_seconds = canonical(in_oil_seconds - delta);
        if (in_oil_seconds < 0) in_oil_seconds = 0, move_as(BallWay::kHolds, Looks::kFlashes);
    }
    runs_out(no_hold_seconds);
    runs_out(keeps_look_seconds);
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

float CMorphBallMovement::running_speed() const {
    const float its = flies() ? spider_impulse_x : is_on_surface() ? spider_running_x : running_x;
    return is_slowed() ? canonical(g_slowed_time * its) : its;
}

void CMorphBallMovement::go_faster(const Vector3& along, float delta) {
    const bool is_asked = how_much > 0;
    if (!is_asked && !(is_on_surface() && in_oil_seconds > 0 && !m_lost_it)) return;
    if (flies()) {                                   // all of it at once
        speed = plus(speed, times(along, canonical(spider_impulse_x - dot(along, speed))));
        return;
    }
    const float goes = dot(along, speed), kept = std::abs(canonical(goes * (in_air ? 0.75f : 0.0f)));
    float then = way.x > 0 && goes < 0 ? kept : way.x < 0 && goes > 0 ? -kept : goes;
    then = canonical(then + canonical(way.x * canonical(delta * 2000.0f)));
    float most = !stands() ? air_running_x : running_speed();
    if (!is_asked) {
        most = !stands() ? air_walking_x : is_on_surface() ? spider_walking_x : walking_x;
        if (stands() && is_slowed()) most = canonical(g_slowed_time * most);
    }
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

// Toward the surface that it holds on to, and none in the Spider Boost. More of it on the way up of a jump whose button was let go.
void CMorphBallMovement::add_its_gravity(const Vector3& along) {
    constexpr float kPull = 3700;                    // from 0x00339574
    if (!falls() || flies()) return;
    const Vector3 up = is_on_surface() ? surface_normal() : Vector3{0, 1, 0};
    Vector3 down = times({-up.x, -up.y, -up.z}, !holds_jump && jumps && speed.y > 0 ? canonical(usual_rise * kPull) : kPull);
    if (stands()) down = plus(down, times(along, -dot(along, down)));
    added = plus(added, down);
}

// One turn for each length of its edge, by how wide the entity is; six times as much where it slides back on oil. As it comes from oil to what is
// none, it doesn't turn. On ground that turns it goes round by the stick's way, as far as it went and the ground brought it.
Vector3 CMorphBallMovement::turned_by_rolling(const Vector3& angles, const Vector3& to, float turned) const {
    constexpr float kTurn = 0x1.921fb6p+2f;          // 6.283185
    const Vector3 goes{canonical(to.x - origin.x), canonical(to.y - origin.y), canonical(to.z - origin.z)};
    const bool oils = in_oil_seconds > 0;
    float far = std::abs(goes.x);
    int way = side(goes.x);
    const bool surface = is_on_surface() && kept_touch.m_collider && (oils || !was_in_air);
    if (surface) {
        const Vector3& toward = kept_touch.m_contact.m_toward;
        far = canonical(std::sqrt(dot(goes, goes)));
        way = oils && m_made_of != 2 ? 0 : -side(canonical(-toward.x * goes.y - -toward.y * goes.x));
    }
    if (flies()) {
        far = std::abs(canonical(std::sqrt(dot(goes, goes))));
        way = m_boost_up.y > 0 ? -1 : 1;
    }
    if (m_ground_turns && !surface && !flies()) {
        const float brought = canonical(m_ground_radius * canonical(crt::f32_sin(canonical(turned * 0.5f)) * 2.0f));
        far = std::abs(canonical(far + brought));
        way = side(m_way.x);
    }
    float turns = canonical(far / canonical(entity->mC0 * kTurn));
    if (slides_back) turns = canonical(turns * 6);
    const float z = canonical(angles.z - static_cast<float>(way) * canonical(turns * kTurn));
    return within_half_turn({angles.x, angles.y, canonical(z + turned)});
}

void CMorphBallMovement::fall_into_gap() {
    constexpr float kSeconds = 0.6f, kLeast = 70.0f, kFastest = -500.0f;   // the last two from 0x006C5788
    m220 = m1B4 = kSeconds;
    const float kept = canonical(std::abs(real_speed.x) * kSeconds), down = canonical(canonical(speed.y + kFastest) * 0.5f);
    speed.x = canonical(static_cast<float>(side(real_speed.x)) * (kept < kLeast ? kLeast : kept));
    speed.y = kFastest < down ? kFastest : down;
    drop(canonical(late_jump + 0x1p-23f));           // too late for a jump
    no_fall_sound_seconds = std::max(no_fall_sound_seconds, 0.05f);
}

void CMorphBallMovement::move_through_level(StepFrame& frame) {
    MoveOptions options;
    options.m_rounds = 2;
    options.m0C = 2;
    options.m_thing = collider();
    if (!options.m_thing) return;                    // FIX (A): the original reads through null
    options.m_layers = options.m_pushing = goes_through_creatures() ? stopping : stopping_too;
    options.m_pushing_last = stopping;
    if (is_on_surface()) {
        const Vector3 up = surface_normal();
        options.m_down = {-up.x, -up.y, -up.z};
    }
    if (flies()) options.m_down = m_goes;
    Motion motion;
    motion.m_seconds = frame.seconds;
    motion.m_place = frame.from.place(), motion.m_angles = frame.from.angles(), motion.m_angles.z = 0;
    motion.m_more_speed = more_speed, motion.m_speed = speed, motion.m_added = added;
    motion.m40 = frame.m60, motion.m_carried = frame.carried;
    motion.m_flattest = flattest();
    MoveState state;
    const Moved moved = move(options, motion, &state, this);
    frame.to.put_at(moved.m_place);
    speed = moved.m_speed, added = moved.m_added;
    find_crushing(state);
}

// A block that gives way under the ball lets it through, and it falls. With the button held it holds on to what it meets, unless a bomb just threw it off that.
bool CMorphBallMovement::touched(const Touch& touch, const MoveRound& round) {
    if (is_crushed_by(touch)) return false;
    if (flies() && hits_in_flight(touch, round.m_state)) return true;
    if (moves_as != BallWay::kRolls && !stops_at(touch)) {
        if (touch.m_collider) remember_crushing(touch.m_collider, 0.05f);   // from 0x00337D6C
        return false;
    }
    CCharacterMovement::touched(touch, round);
    const Vector3 &at = touch.m_contact.m_at, from = entity->place.place();
    const Vector3 toward{canonical(at.x - from.x), canonical(at.y - from.y), canonical(at.z - from.z)};
    Block* const block = find_block(touch, &toward);
    if (block && block->m_kind == BlockKind::kWeight && std::bit_cast<uint32_t>(touch.m_contact.m_normal.y) <= 0xB4000000 &&
        whole(touch.m_contact.m_toward.y) <= 0x34000000) {
        g_level_blocks->stand_on(*block);
        const bool falls_now = whole(g_time_speed) >= whole(1.0f);
        if (falls_now) fall_into_gap(), round.m_state.m_speed = speed;
        if (falls_now || !is_on_surface()) return true;
    }
    if (moves_as != BallWay::kRolls) return true;
    const auto was_on_it = [&] {
        constexpr uint32_t kSays = Contact::kNormal;
        const Contact &stood = ground.m_contact, &its = touch.m_contact;
        return !ground.m_collider || !(stood.m_says & kSays) || !(its.m_says & kSays) || (near(stood.m_normal.x, its.m_normal.x, kNothing) &&
               near(stood.m_normal.y, its.m_normal.y, kNothing) && near(stood.m_normal.z, its.m_normal.z, kNothing));
    };
    if (!m_holds_on || !has_spider_ball() || (was_thrown_now && was_on_it())) {
        set_holds_on(false);
    } else if (may_begin_to_hold(touch)) {
        begin_to_hold(touch);
        round.m_state.m_speed = round.m_state.m_way_speed = {0, 0, 0};
    }
    return true;
}

Vector3 CMorphBallMovement::toward_ground_in_move() const {
    return kept_touch.m_collider && (flies() || (is_on_surface() && may_hold(m_meets))) ? kept_touch.m_contact.m_toward : kDown;
}

bool CMorphBallMovement::find_ground_at(const MoveOptions& options, const MoveState& state, const Vector3& down, float below, Touch& found) const {
    return find_ground(g_level_shapes->m_space, m1C8, *options.m_thing, state.m_place, {down, below, std::numeric_limits<float>::max(), 0, flattest()}, nullptr, &found);
}

// Nothing holds it up. If it was on the ground, there may still be some a little below.
void CMorphBallMovement::look_below(const MoveOptions& options, const MoveState& state) {
    if (in_air || is_on_surface()) return;
    Touch found;
    if (const bool holds = find_ground_at(options, state, kDown, 40, found); on_ground != holds) on_ground = holds, ground_changed();
    if (on_ground) return;
    if (!in_air) in_air = true, air_changed();
    kept_touch.m_collider = {}, kept_touch.m_contact.m_says = 0;
}

// What it is on is lost, or a smart object's: it rolls off, and may hold on again after a little.
void CMorphBallMovement::let_go_in_move(MoveState& state) {
    if (m_made_of == 2 && std::bit_cast<uint32_t>(m_normal.y) < 0xB4000000) {
        state.m_speed = state.m_way_speed = {0, -400, state.m_speed.z};
    }
    move_as(BallWay::kRolls, Looks::kChanges);
    look_like_spider(true, false);
    set_holds_on(true);
    m_lost_it = holds_what_is_new = false;
    no_hold_seconds = spider_waits;
    constexpr uint16_t kActions = uint16_t(PlayerAction::kJump) | uint16_t(PlayerAction::kMove) | uint16_t(PlayerAction::kLook);
    if (auto* const input = dynamic_cast<CInputComponent*>(entity->way(Way::kInput))) input->ignore_for(spider_waits, {.actions = kActions, .to_right = true, .to_left = true}, false);
}

void CMorphBallMovement::round_done(const MoveRound& round) {
    keep_smart_object(round);
    MoveState& state = round.m_state;
    if (m_lost_it && !state.m_ground.m_collider) state.m_ground = kept_touch;
    if (state.m_ground.m_collider) come_to_ground(round);
    else look_below(round.m_options, state);
    if (moves_as == BallWay::kHolds && kept_touch.m_collider && (kept_touch.m_collider->m_layers & kRotating)) move_as(BallWay::kRidesAlong, Looks::kFlashes);
    if (moves_as != BallWay::kRidesAlong) see_if_ground_turns();
}

namespace {

bool is_mouth_of_stunned(const Collider& what) {
    const auto* const part = what.m_part;
    const auto* const queen = part ? dynamic_cast<const CQueenAIComponent*>(part->entity->way(Way::kAI)) : nullptr;
    return queen && queen->is_stunned();
}

}  // namespace

void CMorphBallMovement::come_to_ground(const MoveRound& round) {
    MoveState& state = round.m_state;
    constexpr uint32_t kSmart = 0x40;
    const Vector3 before = along_surface(false);
    m_goes = times(before, way.x);
    const uint32_t layers = state.m_ground.m_collider->m_layers;
    if (layers & kSmart && is_mouth_of_stunned(*state.m_ground.m_collider.get())) m_meets_mouth = true;
    if (!m_meets_mouth && layers & (m1C8 | kSmart)) {
        if (flies()) {
            const Vector3& normal = state.m_ground.m_contact.m_normal;
            if (dot(normal, m_goes) <= 0) end_at_wall(state);
            if (moves_as == BallWay::kRolls && whole(normal.y) < whole(0.7f)) {   // it doesn't lie there
                m_has_met = false;
                kept_touch.m_collider = {}, kept_touch.m_contact.m_says = 0;
                return;
            }
        } else if (!is_on_surface()) keep_touch(state.m_ground);
        else if (m_lost_it || (layers & kSmart)) let_go_in_move(state);
    }
    const bool lands = in_air;
    if (lands && moves_as == BallWay::kRolls && !m_holds_on) in_air = false, air_changed();
    Touch found;
    const bool holds = ((m_has_met && may_hold(m_meets)) || find_ground_at(round.m_options, state, toward_ground_in_move(), 20, found)) && !gives_way(found);
    if (holds) {
        if (jumped_off) {
            jumped_off = false, takes_stick = true;
            if (auto* const input = dynamic_cast<CInputComponent*>(entity->way(Way::kInput))) input->ignore_nothing();
        }
        if (m_is_spider && stops_once_it_holds) {
            state.m_speed = state.m_way_speed = {0, 0, 0};
            m_lost_it = moves_as != BallWay::kRolls && state.m_ground.m_surface == 3;
            const Vector3& toward = state.m_ground.m_contact.m_toward;
            show_impact(state.m_ground, turn_to({-toward.x, -toward.y, -toward.z}), 0.5f);
            stops_once_it_holds = false;
        }
        if (in_air) in_air = false, air_changed();
    }
    if (on_ground != holds) on_ground = holds, ground_changed();
    m_goes = state.m_way_speed;
    if (lands) landed();
    if (lands && stands()) {                         // what it had along x goes along the floor now
        const Vector3 along = along_surface(true);
        for (Vector3* const each : {&state.m_speed, &state.m_way_speed}) *each = plus(*each, times(along, canonical(dot(*each, before) - dot(*each, along))));
    }
    if (holds) stand_on(kept_touch.m_collider.get());
}

void CMorphBallMovement::done(const MoveOptions& options, const Motion&, MoveState& state) {
    if (m_lost_it && !state.m_ground.m_collider) state.m_ground = kept_touch;
    if (!state.m_ground.m_collider) return look_below(options, state);
    bool holds = m_has_met && may_hold(m_meets);
    if (!holds) {
        Touch found;
        holds = find_ground_at(options, state, toward_ground_in_move(), 20, found);
        if (holds) m_meets = found;
    }
    if (holds && jumped_off) jumped_off = false, takes_stick = true;
    if (holds && in_air) in_air = false, air_changed();
    if (on_ground != holds) on_ground = holds, ground_changed();
    if (!holds || !m_has_met || gives_way(m_meets)) return;
    listen_to_what_it_meets();
    keep_touch(m_meets);
}

void CMorphBallMovement::change_or_hold() {
    if (asks_for_samus == StandsUp::kNothing && whole(m_stick_y) >= whole(0.65f)) asks_for_samus = StandsUp::kCrouched;
    const StandsUp how = std::exchange(asks_for_samus, StandsUp::kNothing);
    if (before_samus_seconds <= 0 && how != StandsUp::kNothing && !m_holds_on) ask_for_samus(*g_game, true, false, how, StringId(), false);
    if (moves_as == BallWay::kRolls && !was_thrown_now && m_asks_to_hold && has_spider_ball() && !holds_player()) {
        look_for_something_to_hold();
    } else {
        was_thrown_now = false;
        look_like_spider(m_holds_on, true);
    }
    m_asks_to_hold = false;
}

// From a wall or a ceiling the Spider Ball only drops, but the Diggernaut's hits throw it from there too.
void CMorphBallMovement::thrown(const Vector3& way, const CEntity* by) {
    const bool by_diggernaut = by && dynamic_cast<const CManicMinerBotAIComponent*>(by->way(Way::kAI));
    const bool drops = is_on_surface() && kept_touch.m_collider && std::bit_cast<uint32_t>(kept_touch.m_contact.m_toward.y) < 0xBF333333 && !by_diggernaut;   // -0.7
    if (flies()) stop_flight_when_hit();
    move_as(BallWay::kRolls, Looks::kChanges);
    if (drops) {
        takes_stick = true;
        return;
    }
    ask_for_nothing();
    set_speed(way);
    constexpr uint16_t kActions = uint16_t(PlayerAction::kJump) | uint16_t(PlayerAction::kMove) | uint16_t(PlayerAction::kLook);
    if (auto* const input = dynamic_cast<CInputComponent*>(entity->way(Way::kInput))) input->ignore_for(hit_without_stick, {.actions = kActions, .to_right = true, .to_left = true}, false);
    no_stick_seconds = hit_without_stick;
    slides_seconds = hit_without_friction;
    takes_stick = true;
}

void CMorphBallMovement::dies() {
    ask_for_samus(*g_game, false, true, StandsUp::kCrouched, StringId(), false);
    hold_inside(nullptr);
}

void CMorphBallMovement::roll(float delta) {
    if (!is_enabled || !entity->on || !entity->in_play()) return;
    const float turned = moves_as == BallWay::kRidesAlong ? ride_along() : moves_as == BallWay::kRolls && m_ground_turns ? turn_with_ground(delta) : 0;
    count_through_creatures(delta);
    if (!loses_speed && loses_on_ground && !in_air) lose_speed_again();
    count(delta);
    StepFrame frame;
    frame.seconds = delta;
    frame.from = frame.to = entity->place;
    origin = frame.from.place();
    origin_angles = frame.from.angles();
    const Vector3 along = along_surface(false);
    go_faster(along, delta);
    m_goes = times(along, way.x);
    if (is_on_surface()) find_edges(kept_touch, true);
    const Vector3 wanted = plus(origin, times(speed, delta));   // it turns as if nothing were in its way
    if (!flies()) blown_by_wind(frame, delta, moves_as == BallWay::kRolls);
    add_its_gravity(along);
    slow_down(along, delta);
    constexpr float kFastestDown = -10000;           // from 0x0033BCE0
    if (!flies()) speed.y = speed.y <= kFastestDown ? kFastestDown : speed.y >= fastest_up ? fastest_up : speed.y;
    if (is_on_surface() && in_oil_seconds > 0 && !m_lost_it) slide_on_oil();
    frame.go(entity->actor_class->scale, speed, added);
    if (!goes_through_all()) {
        m_has_met = false;
        m_meets = Touch();
        move_through_level(frame);
    }
    if (!(jumps && speed.y != 0) && is_over_gap()) {
        fall_into_gap();
        const Vector3 there = frame.to.place(), here = frame.from.place();
        frame.to.put_at(times(plus(there, here), 0.5f));
    }
    find_ground_height(frame);
    frame.to.take_angles(turned_by_rolling(frame.to.angles(), wanted, turned));
    frame.put(*entity);
    find_real_speed(delta);
    const float fast = running_speed(), length = canonical(canonical(speed.x * speed.x + speed.y * speed.y) + canonical(speed.z * speed.z));
    if (!in_air && whole(length) >= whole(canonical(canonical(fast * fast) * 0.25f))) sound_rolling(delta);
    else quiet_rolling(delta);
    if (no_stick_seconds > 0) {
        no_stick_seconds = canonical(no_stick_seconds - delta);
        if (no_stick_seconds < 0) takes_stick = true;
    }
    if (flies()) show_flight(delta);
    if (!is_on_surface()) return change_or_hold();
    const bool slides = moves_as == BallWay::kSlides;
    step_on_surface(delta);
    if (!slides || moves_as == BallWay::kSlides) find_oil();
}

}  // namespace msr::game
