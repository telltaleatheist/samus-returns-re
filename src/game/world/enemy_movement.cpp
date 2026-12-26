#include "game/world/enemy_movement.h"

#include <cmath>
#include <cstring>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/base/memory_stream.h"
#include "game/engine/game_clock.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/life_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CEnemyMovement::s_class = a_class<CEnemyMovement, CCharacterMovement>("CEnemyMovement");
constinit CClass CSideEnemyMovement::s_class = a_class<CSideEnemyMovement, CEnemyMovement>("CSideEnemyMovement");
constinit CClass CGulluggMovement::s_class = a_class<CGulluggMovement, CSideEnemyMovement>("CGulluggMovement");

namespace {

bool off(float a, float b, float by) { return crt::gt_or_nan(a - by, b) || crt::lt_or_nan(a + by, b); }
bool off(const Vector3& a, const Vector3& b, float by) { return off(a.x, b.x, by) || off(a.y, b.y, by) || off(a.z, b.z, by); }

}  // namespace

void CEnemyMovement::declare(Declare<CEnemyMovement>& d) { d.told<&CEnemyMovement::set_state>("SetState", ""); }
void CSideEnemyMovement::declare(Declare<CSideEnemyMovement>&) {}
void CGulluggMovement::declare(Declare<CGulluggMovement>&) {}

CEnemyMovement::CEnemyMovement() {
    stopping = 3, stopping_too = 0x13, m1C8 = 3;
}

void CEnemyMovement::take_settings(CCharClassComponent* given, bool its_own) {
    CCharacterMovement::take_settings(given, its_own);
    its = dynamic_cast<const CCharClassEnemyMovement*>(given);
}

// Left out: one that walks on walls, by its AI's settings (+0x99 is 2), which looks for them on all four sides (0x002B71E4).
void CEnemyMovement::begin_play() {
    if (!its) return;
    const State first = its->initial_state;
    if (first != State::kNone && first != State::kIdle) change_state(first);
    if (first == State::kNone) change_state(is_flying() ? State::kFlying : is_a(*this, &CSideEnemyMovement::s_class) ? State::kSide : State::kWalking);
    shows_fall = false;
    looks_right = 0 < look.x;
    if (!in_air) in_air = true, air_changed();
    air_changed();
    if (on_ground) on_ground = false, ground_changed();
    ground_changed();
}

void CEnemyMovement::renew() {
    CCharacterMovement::renew();
    speed = {0, 0, 0};
    is_limited = true;
    since_turn = seconds_flying = seconds_not_flying = 0;
}

// Left out: the ground under it no longer tells it anything (its +0xD8, a list in that).
void CEnemyMovement::put_away() { change_state(State::kIdle); }

// Left out, all three: what a state does as it begins and ends, with the path of the AI (0x00371F74, 0x003B0F10, 0x003721E0).
void CEnemyMovement::change_state(State to) {
    if (has_states && State::kIdle <= to && to <= State::kSide) state = to;
}

void CEnemyMovement::set_state(MemoryStream& given) {
    char name[MemoryStream::kText + 1] = {};
    given.read_text(name);
    if (std::strcmp(name, "Idle") == 0) change_state(State::kIdle);
    if (std::strcmp(name, "Walking") == 0) change_state(State::kWalking);
    if (std::strcmp(name, "Flying") == 0) change_state(State::kFlying);
    if (std::strcmp(name, "Side") == 0) change_state(State::kSide);
}

// It falls, unless it is dead, flies, or has only begun.
void CEnemyMovement::air_changed() {
    static const StringId kFall("fall");
    static const uint32_t kMaintain = name_hash("Maintain Frame");
    if (in_air && on_ground) on_ground = false, ground_changed();
    if (!in_air) {
        if (auto* const ai = dynamic_cast<CAIComponent*>(entity->way(Way::kAI))) ai->on_ground_again();
        return;
    }
    if (!its || !its->can_fall || !shows_fall) return;   // FIX (A): without settings the original reads through null
    const auto* const life = dynamic_cast<const CLifeComponent*>(entity->way(Way::kLife));
    if ((life && life->is_dead()) || !entity->way(Way::kAnimation) || action_has(*entity, "Ignore Gravity") || is_flying()) return;
    ActionAsked asked;
    asked.name = kFall;
    asked.only_after = true;
    if (const ActionCall::Span* const tweak = action_tag(*entity, "Tweak Fall Action"); tweak && tweak->arguments) {
        names_action(*tweak->arguments, &asked.name);
        tweak->arguments->get(kMaintain, &asked.keeps_seconds);
    }
    if (!asked.name.empty()) start_action(*entity, asked);
}

float CEnemyMovement::motion_speed() const {
    const float speed = CCharacterMovement::motion_speed();
    const auto* const ai = dynamic_cast<const CAIComponent*>(entity->way(Way::kAI));
    return ai ? canonical(ai->m_speed_factor * speed) : speed;
}

void CEnemyMovement::find_ground_height(StepFrame& frame) {
    if (has_ground_height && !action_has(*entity, "Ignore Rail")) CCharacterMovement::find_ground_height(frame);
}

void CEnemyMovement::ask_for(const Vector3* to, const Vector3* to_look, const float* much) {
    CCharacterMovement::ask_for(to, to_look, much);
    if (to) asked_way = *to;
    if (to_look) asked_look = *to_look;
    if (much) asked_how_much = *much;
}

void CEnemyMovement::ask_next(const Vector3* to, const Vector3* to_look, const float* much) {
    asked_way = to ? *to : way;
    asked_look = to_look ? *to_look : look;
    asked_how_much = much ? *much : how_much;
    was_asked = true;
}

void CEnemyMovement::ask_to_go(const Vector3* to, const Vector3* to_look, const float* much) {
    if (enabled()) ask_next(to, to_look, much);
}

void CEnemyMovement::take_step(float delta) {
    CCharacterMovement::take_step(delta);
    if (!entity || !entity->way(Way::kAnimation) || !its) return;   // FIX (A): without settings the original reads through null
    since_turn = canonical(since_turn + delta);
    way = asked_way, look = asked_look, how_much = asked_how_much;
    if (!its->along_ground) fly(delta);
}

// Left out: what the class has left out, and how its interpolation part goes to the new angles (its +0x5C, +0x64).
void CEnemyMovement::fly(float delta) {
    constexpr float kSame = 0x1.4f8b58p-17f;             // 1e-5, from 0x002BB0E4
    StepFrame frame;
    frame.seconds = delta;
    frame.from = frame.to = entity->place;
    origin = frame.from.place();
    origin_angles = frame.from.angles();
    Vector3 new_look{0, 0, 0};
    go_by_action(delta, frame.to, frame.m60, frame.carried, frame.turn, new_look);
    show_move(frame, new_look);
    if (off(new_look, look, kSame)) look = asked_look = new_look;
    farthest = canonical(entity->mC0 / g_clock->m_delta);
    count_through_creatures(delta);
    if (action_has(*entity, "Ignore Movement")) {
        real_speed = {0, 0, 0};
        real_speed_length = 0;
        return;
    }
    add_gravity();
    frame.go(takes_class_scale ? entity->actor_class->scale : -1.0f, speed, added);
    find_ground_height(frame);
    entity->place.put_at(frame.to.place());
    entity->was_placed = true;
    if ((!keeps_its_angles() || turns_as_it_moves()) && was_asked) {
        Vector3 angles = frame.to.angles();
        set_angles(angles);
        entity->place.take_angles(angles);
        entity->was_turned = true;
    }
    if (0 < delta) find_real_speed(delta);
    end_fall();
    const bool flies = is_flying();
    seconds_flying = flies ? canonical(seconds_flying + delta) : 0;
    seconds_not_flying = flies ? 0 : canonical(seconds_not_flying + delta);
}

// Left out: that it is stopped, and shows 6, where it may not go; and a function that has the say in place of its state (+0x3C4).
void CEnemyMovement::show_move(StepFrame& frame, Vector3& new_look) {
    const ActionAsked asked = action_to_show();
    if (asked.name.empty() || !start_action(*entity, asked)) return;
    frame.m60 = frame.carried = {0, 0, 0};
    go_by_action(frame.seconds, frame.to, frame.m60, frame.carried, frame.turn, new_look);
}

// Left out: what it shows while it walks (0x003B0AE4) and seen from the side (0x00371FBC). In its idle state it is 0x00371F64.
ActionAsked CEnemyMovement::action_to_show() {
    ActionAsked asked;
    if (state == State::kIdle) asked.name = its->idle;
    if (state == State::kFlying) asked.name = flying_action(&asked.seconds);
    return asked;
}

StringId CEnemyMovement::flying_action(float* seconds) {
    constexpr float kHardly = 0x1.0624dep-10f;           // 0.001, from 0x003A15A4
    const auto name_or_relax = [this](const StringId& name) { return name.empty() ? its->flying_relax : name; };
    const auto* const ai = dynamic_cast<const CAIComponent*>(entity->way(Way::kAI));
    if (!ai || !ai->own()) return its->flying_relax;
    if (shows == 0) {
        shows = 1;
        return its->flying_relax;
    }
    const auto show = [&](uint8_t what, const StringId& name) {
        if (shows != what) shows = what, *seconds = its->flying_blend;
        return name_or_relax(name);
    };
    if (!off(how_much, 0, kHardly)) return show(1, its->flying_relax);
    const float toward = canonical(way.x * look.x + way.y * look.y + way.z * look.z), angle = crt::f32_acos(toward);
    const float across = way.x * look.y - way.y * look.x;
    if (!its->flying_up.empty() && its->flying_up_from < angle && ((look.x < 0 && 0 < across) || (0 < look.x && across < 0))) return show(4, its->flying_up);
    if (!its->flying_down.empty() && its->flying_down_from < angle && ((look.x < 0 && across < 0) || (0 < look.x && 0 < across))) return show(5, its->flying_down);
    return toward < 0 ? show(3, its->flying_back) : show(2, its->flying_front);
}

void CSideEnemyMovement::begin_play() {
    CEnemyMovement::begin_play();
    first_angles = entity->place.angles();
}

bool CSideEnemyMovement::keeps_its_angles() const { return !its || !its->along_ground || CEnemyMovement::keeps_its_angles(); }

void CSideEnemyMovement::ask_to_go(const Vector3* to, const Vector3*, const float* much) {
    if (!enabled() || !entity->way(Way::kAnimation)) return;
    const Vector3 to_look = to ? Vector3{0 < to->x ? 1.0f : -1.0f, look.y, look.z} : look;
    ask_next(to, &to_look, much);
}

// The faster it goes, the more it is turned to that side and leans.
void CSideEnemyMovement::set_angles(Vector3& angles) const {
    constexpr float kToTheRight = 0x1.921fb6p+0f;        // a quarter turn
    if (!its) return;
    angles.y = kToTheRight;
    if (!its->turns_as_it_moves || action_has(*entity, "Ignore Rotate When Moving")) return;
    const float least = its->least_speed_to_turn, full = its->full_speed_to_turn, now = real_speed_length;
    float y = 0, z = 0;
    if (now >= full) {
        y = its->most_turn_y, z = its->most_turn_z;
    } else if (!crt::lt_or_nan(now, least)) {
        const float share = canonical(canonical(now - least) / canonical(full - least));
        y = canonical(share * its->most_turn_y), z = canonical(share * its->most_turn_z);
    }
    const float side = asked_way.x > 0 ? 1.0f : asked_way.x < 0 ? -1.0f : 0.0f;
    angles.z = canonical(its->usual_turn_z - canonical(side * z));
    angles.y = canonical(canonical(its->usual_turn_y + kToTheRight) + canonical(side * y));
}

void CGulluggMovement::ask_to_go(const Vector3* to, const Vector3* to_look, const float* much) {
    if (!looks_along) return CSideEnemyMovement::ask_to_go(to, to_look, much);
    if (!enabled() || !entity->way(Way::kAnimation)) return;
    ask_next(to, to ? to_look : nullptr, much);          // FIX (A): with a way and no look the original reads through null
}

void CGulluggMovement::set_angles(Vector3& angles) const {
    if (looks_along)
        angles = looking_angles();
    else
        CSideEnemyMovement::set_angles(angles);
}

}  // namespace msr::game
