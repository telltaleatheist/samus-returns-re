#include "game/world/enemy_movement.h"

#include <bit>
#include <cmath>
#include <cstring>
#include <limits>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/base/memory_stream.h"
#include "game/base/named_values.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/collision/shape_tests.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_tree.h"
#include "game/math/angles.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/interpolation_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/player_movement.h"
#include "game/world/spawn_point.h"

namespace msr::game {

using crt::canonical;

constinit CClass CEnemyMovement::s_class = a_class<CEnemyMovement, CCharacterMovement>("CEnemyMovement");
constinit CClass CSideEnemyMovement::s_class = a_class<CSideEnemyMovement, CEnemyMovement>("CSideEnemyMovement");
constinit CClass CGulluggMovement::s_class = a_class<CGulluggMovement, CSideEnemyMovement>("CGulluggMovement");

namespace {

constexpr uint32_t kOnTheLeft = 1, kOnTheRight = 2;      // of the places where an animation is; its settings' +0x98 and +0xA0

bool off(float a, float b, float by) { return crt::gt_or_nan(a - by, b) || crt::lt_or_nan(a + by, b); }
bool off(const Vector3& a, const Vector3& b, float by) { return off(a.x, b.x, by) || off(a.y, b.y, by) || off(a.z, b.z, by); }

constexpr float kFlattest = -0.3f;                       // from 0x002B8490, 0x002BC464
float dot(const Vector3& a, const Vector3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vector3 plus(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
Vector3 minus(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
// Of length 1, or a little less.
Vector3 direction(const Vector3& way) {
    constexpr float kHardly = 0x1.a36e2ep-14f;           // 0.0001, from 0x002BAAE0
    return scaled(way, canonical(1.0f / canonical(std::sqrt(dot(way, way)) + kHardly)));
}

// The player, if anything can hurt her. In 0x002B80C4, 0x002BA748
CEntity* player_to_hurt() {
    CEntity* const player = game_entities().m_player.get();
    const CLifeComponent* const life = player ? life_of(*player) : nullptr;
    return life && !life->m_cannot_be_hurt && !(life->m_not_hurt_for > 0) ? player : nullptr;   // @ 0x005A9960
}

Bounds2 box_of(CEntity& player) {
    Vector3 at = player.place.place();
    at.y = canonical(player.mD8 + at.y);
    const Vector3 half = scaled(player.mCC, 0.5f);
    if (const auto* const its = dynamic_cast<const CPlayerMovement*>(player.way(Way::kPlayerMovement)); its && its->m_hittable) {
        if (its->m_hittable->m_bounds_are_old) its->m_hittable->find_bounds();
        return its->m_hittable->m_bounds;
    }
    return {plane::xy(minus(at, half)), plane::xy(plus(at, half))};
}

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

void CEnemyMovement::begin_play() {
    if (!its) return;
    const State first = its->initial_state;
    if (first != State::kNone && first != State::kIdle) change_state(first);
    if (first == State::kNone) change_state(is_flying() ? State::kFlying : is_a(*this, &CSideEnemyMovement::s_class) ? State::kSide : State::kWalking);
    shows_fall = false;
    const auto* const ai = dynamic_cast<const CAIComponent*>(entity->way(Way::kAI));
    if (ai && ai->own() && ai->own()->m_follows == CCharClassAIComponent::Follows::kWalls) return stand_on_wall();
    walk.m_onward = 0 < look.x;
    if (!in_air) in_air = true, air_changed();
    air_changed();
    if (on_ground) on_ground = false, ground_changed();
    ground_changed();
}

// It stands on the wall that is beside it: under it, over it, to the right or to the left. Without one it is as if there were one at 0, 0.
void CEnemyMovement::stand_on_wall() {
    constexpr float kReach = 50.0f;                      // from 0x002B725C
    Touch wall;
    const Collider* const own = usual_collider();
    if (own && g_level_shapes)                           // FIX (A): without them the original reads through null
        for (const Vector3& down : {Vector3{0, -1, 0}, Vector3{0, 1, 0}, Vector3{1, 0, 0}, Vector3{-1, 0, 0}})
            if (find_ground(g_level_shapes->m_space, m1C8, *own, entity->place.place(), {down, kReach, std::numeric_limits<float>::max(), 0, 1.0f}, nullptr, &wall)) break;
    looks_for_ground = false;
    keep_touch(wall);
    if (in_air) in_air = false, air_changed();
    air_changed();
    if (!on_ground) on_ground = true, ground_changed();
    ground_changed();
    walk.m_at = plane::xy(wall.m_contact.m_at), walk.m_normal = plane::xy(wall.m_contact.m_normal);
    walk.m_on_curve = false;
    if (!keeps_its_angles()) entity->face(angles_on_path());
}

// FIX (A): without settings, or in no level, the original reads through null.
void CEnemyMovement::find_ground_again() {
    constexpr float kReach = 10.0f;                      // from 0x002B99D4
    Vector3 down{0, -1, 0};
    if (its && its->along_ground) down = {-walk.m_normal.x, -walk.m_normal.y, 0};
    else if (ground.m_collider) down = ground.m_contact.m_toward;
    Touch under;
    const Collider* const own = usual_collider();
    if (own && g_level_shapes && find_ground(g_level_shapes->m_space, m1C8, *own, entity->place.place(), {down, kReach, std::numeric_limits<float>::max(), 0, 1.0f}, nullptr, &under)) {
        keep_touch(under);
        walk.m_at = plane::xy(under.m_contact.m_at);
        return;
    }
    keep_touch({});
    if (!in_air) in_air = true, air_changed();
}

void CEnemyMovement::renew() {
    CCharacterMovement::renew();
    speed = {0, 0, 0};
    is_limited = true;
    since_turn = seconds_flying = seconds_not_flying = 0;
}

// Left out: the ground under it no longer tells it anything (its +0xD8, a list in that).
void CEnemyMovement::put_away() { change_state(State::kIdle); }

void CEnemyMovement::change_state(State to) {
    if (!has_states || to < State::kIdle || State::kSide < to || to == state) return;
    state = to;
    auto* const ai = dynamic_cast<CAIComponent*>(entity->way(Way::kAI));
    if (!ai) return;                                     // FIX (A): the original reads through null
    if (to == State::kIdle) ai->m_path.clear();          // @ 0x00371F74
    const bool walks = to == State::kWalking || to == State::kSide;
    if (to == State::kSide && its) side_walk = its->side_walk;
    if (walks && ai->own() && ai->own()->m_follows == CCharClassAIComponent::Follows::kGround) ai->m_path_is_old = true;   // @ 0x003B0F10, 0x003721E0
}

void CEnemyMovement::go_over_to(State to) {
    if (to == state) return;
    change_state(to);
    if (auto* const ai = dynamic_cast<CAIComponent*>(entity->way(Way::kAI))) ai->movement_changed();
}

void CEnemyMovement::take_path(const GroundPath& path) {
    looks_for_ground = shows_fall = true;
    if (!walk.m_on_curve) {
        if (CAnimationComponent* const animation = animation_of(*entity); animation && action_has(*entity, "Turn")) animation->listen(*this);
    } else if (walk.stay_on_curve(path, plane::xy(entity->place.place()), its->on_two_legs)) {
        way = {0, 0, 0};
        return;
    }
    find_line(path);
}

bool CEnemyMovement::action_ended(const Action&) {
    if (CAnimationComponent* const animation = animation_of(*entity)) animation->stop_listening(*this);
    if (const auto* const ai = dynamic_cast<const CAIComponent*>(entity->way(Way::kAI))) find_line(ai->m_path);
    return true;
}

// FIX (A): a collider without a shape the original reads through null.
void CEnemyMovement::find_radius() {
    if (walk.m_radius != 0) return;
    if (const Collider* const own = collider(); own && own->m_shape) walk.m_radius = canonical(half_side() - own->m_shape->m_place.rows[1][3]);
}

void CEnemyMovement::find_line(const GroundPath& path) {
    if (its->along_ground) find_radius();
    float share;
    if (!walk.find_line(path, plane::xy(entity->place.place()), &share)) {
        if (!in_air) in_air = true, air_changed();
        return;
    }
    Vector2 to_look = plane::xy(msr::turned(turn_by(entity->place.angles()), {0, 0, 1}));
    if (const CAnimationComponent* const animation = animation_of(*entity); animation && animation->m_place == kOnTheLeft) to_look = {-to_look.x, -to_look.y};
    walk.begin_on_line(path, share, to_look);
}

void CEnemyMovement::set_state(MemoryStream& given) {
    char name[MemoryStream::kText + 1] = {};
    given.read_text(name);
    change_state(name);
}

void CEnemyMovement::change_state(const char* name) {
    if (std::strcmp(name, "Idle") == 0) change_state(State::kIdle);
    if (std::strcmp(name, "Walking") == 0) change_state(State::kWalking);
    if (std::strcmp(name, "Flying") == 0) change_state(State::kFlying);
    if (std::strcmp(name, "Side") == 0) change_state(State::kSide);
}

void CEnemyMovement::happened(int16_t kind, NamedValues& arguments) {
    static const StringId kState("State");
    String name;
    if (kind == 95 && arguments.get(kState.hash(), &name)) change_state(name.c_str());   // FIX (A): without a name the original reads through null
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
    walk.m_on_curve = false;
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
    return ai ? canonical(canonical(ai->speed_factor()) * speed) : speed;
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
    if (!its->along_ground) {
        fly(delta);
        pushed_by_electric_blow = false;
        return;
    }
    auto* const ai = dynamic_cast<CAIComponent*>(entity->way(Way::kAI));
    if (!ai) return;                                     // FIX (A): the original reads through null
    if (!in_air && ai->m_path.lines() > 0) return step_on_path(delta, *ai);
    if (looks_for_ground) step_to_ground(delta);
    if (ai->m_path.lines() == 0) ai->m_path_is_old = true;
}

// Left out: what the class has left out.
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
    if (was_asked && !keeps_its_angles() && !turned_by_action() && is_turned(frame) && turn_round()) frame.to.take_angles(frame.from.angles());
    if (!goes_through_all()) move_through_level(frame);
    Vector3 there = frame.to.place();
    if (!may_go(frame.from.place(), frame.to.place(), &there)) shows = 6;
    frame.to.put_at(there);
    find_ground_height(frame);
    take_place(frame.to.place());
    if ((!keeps_its_angles() || turns_as_it_moves()) && was_asked) {
        Vector3 angles = frame.to.angles();
        set_angles(angles);
        entity->place.take_angles(angles);
        entity->was_turned = true;
        show_turn();
    }
    end_step(delta);
}

void CEnemyMovement::show_turn() {
    CInterpolationComponent* const seen = interpolation_of(*entity);
    if (!seen) return;
    seen->m_how_turned = turned_by_action() ? CInterpolationComponent::How::kAtOnce : CInterpolationComponent::How::kEased;
    if (turned_by_action()) return;
    const bool flies = in_air || is_flying();
    seen->m_turn_speed = !flies ? 6.0f : its->has_flying_turn_speed ? its->flying_turn_speed : 3.0f;
}

void CEnemyMovement::take_place(const Vector3& there) {
    entity->place.put_at(there);
    entity->was_placed = true;
}

void CEnemyMovement::end_step(float delta) {
    if (0 < delta) find_real_speed(delta);
    end_fall_or_stop();
    tell_step();
    const bool flies = is_flying();
    seconds_flying = flies ? canonical(seconds_flying + delta) : 0;
    seconds_not_flying = flies ? 0 : canonical(seconds_not_flying + delta);
}

void CEnemyMovement::step_on_path(float delta, CAIComponent& ai) {
    constexpr float kSame = 0x1.4f8b58p-17f;             // 1e-5, from 0x002B9EA8
    find_radius();
    StepFrame frame;
    frame.seconds = delta;
    frame.from = frame.to = entity->place;
    origin = frame.from.place();
    origin_angles = frame.from.angles();
    Vector3 new_look{0, 0, 0};
    go_by_action(delta, frame.to, frame.m60, frame.carried, frame.turn, new_look);
    go_along_path(frame, ai.m_path, new_look);
    if (off(new_look, look, kSame)) look = asked_look = new_look;
    farthest = canonical(entity->mC0 / g_clock->m_delta);
    count_through_creatures(delta);
    if (action_has(*entity, "Ignore Movement")) {
        real_speed = {0, 0, 0};
        real_speed_length = 0;
        return;
    }
    if (was_asked && !keeps_its_angles() && !turned_by_action() && is_turned(frame) && turn_round()) frame.to.take_angles(frame.from.angles());
    take_place(frame.to.place());
    const bool turns = (!keeps_its_angles() || turns_as_it_moves()) && was_asked;
    if (turns || (!its->on_two_legs && !action_has(*entity, "Turn"))) {
        Vector3 angles = frame.to.angles();
        if (turns) set_angles(angles);
        else angles = {angles.x, frame.from.angles().y, frame.from.angles().z};   // it only leans with the ground
        entity->place.take_angles(angles);
        entity->was_turned = true;
        if (turns) show_turn();
    }
    end_step(delta);
}

// Without an action for it, it stays where it is.
void CEnemyMovement::go_along_path(StepFrame& frame, const GroundPath& path, Vector3& new_look) {
    frame.to = frame.from;
    if (state == State::kUnset) return;
    const ActionAsked asked = action_to_show();
    if (asked.name.empty()) return;
    const Vector2 ahead = walk.m_next_toward ? *walk.m_next_toward : looks_on_path();
    walk.m_next_toward.reset();
    bool began_curve = false, at_end = false;
    const Vector2 there = walk.go(path, plane::xy(frame.carried), ahead, its->on_two_legs, &began_curve, &at_end);
    if (began_curve) way = {0, 0, 0};
    if (at_end && !action_has(*entity, "Turn")) shows = 6;
    frame.to.put_at({there.x, there.y, 0});
    if (keeps_its_angles()) frame.to.take_angles(looking_angles(frame.to.angles()));
    else if (its->on_two_legs || action_has(*entity, "Turn")) frame.to.take_matrix(product(frame.to.matrix(), frame.turn));
    else frame.to.take_angles(angles_on_path());
    if (start_action(*entity, asked)) go_by_action(frame.seconds, frame.to, frame.m60, frame.carried, frame.turn, new_look);
}

Vector2 CEnemyMovement::looks_on_path() const {
    const Matrix& stands = entity->place.matrix();
    return {stands.rows[0][2], stands.rows[1][2]};
}

Vector2 CEnemyMovement::stands_up() const {
    if (its->on_two_legs) return {0, 1};
    return walk.m_on_curve ? Vector2{crt::f32_cos(walk.m_angle), crt::f32_sin(walk.m_angle)} : walk.m_normal;
}

float CEnemyMovement::leans_on_path() const {
    constexpr float kQuarter = 0x1.921fb6p+0f;
    const Vector2 up = stands_up();
    return canonical(crt::f32_atan2(-up.y, -up.x) + kQuarter);
}

// FIX (A): without a player or an AI the original reads through null; here it doesn't turn.
void CEnemyMovement::turn_to_player() {
    const CEntity* const player = game_entities().m_player.get();
    const auto* const ai = dynamic_cast<const CAIComponent*>(entity->way(Way::kAI));
    if (!its->along_ground || !player || !ai) return;
    const Vector3 hers = player->place.place(), own = entity->place.place();
    const Vector2 toward{canonical(hers.x - own.x), canonical(hers.y - own.y)};
    walk.turn_toward(ai->m_path, toward);
    walk.m_next_toward = toward;
    auto* const navigation = dynamic_cast<CAINavigationComponent*>(entity->way(Way::kAINavigation));
    if (!navigation) return;
    look = asked_look = {float(int(toward.x > 0) - int(toward.x < 0)), 0, 0};
    NavigationOrder stand;
    stand.look = look, stand.kind = NavigationOrder::Kind::kStand;
    navigation->order(stand, false);
}

Vector3 CEnemyMovement::angles_on_path() const {
    constexpr float kQuarter = 0x1.921fb6p+0f;
    const float leans = leans_on_path();
    return within_half_turn(Vector3{walk.m_onward || keeps_its_angles() ? -leans : leans, walk.m_onward ? kQuarter : -kQuarter, 0});
}

void CEnemyMovement::step_to_ground(float delta) {
    constexpr float kQuarter = 0x1.921fb6p+0f;
    StepFrame frame;
    frame.seconds = delta;
    frame.from = frame.to = entity->place;
    add_gravity();
    frame.go(-1.0f, speed, added);
    if (!goes_through_all()) move_through_level(frame);
    Vector3 there = frame.to.place();
    if (!may_go(frame.from.place(), frame.to.place(), &there)) shows = 6;
    frame.to.put_at(there);
    find_ground_height(frame);
    take_place(frame.to.place());
    if ((keeps_its_angles() && !turns_as_it_moves()) || !was_asked) return;
    Vector3 angles{0, walk.m_onward ? kQuarter : -kQuarter, 0};
    set_angles(angles);
    entity->place.take_angles(angles);
    entity->was_turned = true;
    show_turn();
}

// One that does already goes last.
void CEnemyMovement::tells(StepListener& who) {
    no_longer_tells(who);
    listeners.append(&who);
}

void CEnemyMovement::no_longer_tells(const StepListener& who) {
    const auto at = std::find(listeners.begin(), listeners.end(), &who);
    if (at != listeners.end()) listeners.remove_at(uint32_t(at - listeners.begin()));
}

void CEnemyMovement::tell_step() const {
    using How = StepListener::How;
    if (shows == 0 || (shows == 6 && action_has(*entity, "Ignore Stopped"))) return;
    const How how = shows == 6 ? How::kStopped : shows > 2 ? How::kBack : How(shows);
    const List<StepListener*> all(listeners);            // who joins or leaves meanwhile does so after this
    for (StepListener* const each : all) each->stepped(how);
}

// Left out: a function that has the say in place of its state (+0x3C4).
void CEnemyMovement::show_move(StepFrame& frame, Vector3& new_look) {
    const ActionAsked asked = action_to_show();
    if (asked.name.empty()) return;
    constexpr float kHardly = 0.1f;                      // from 0x002BA5AC
    const Vector3 from = frame.from.place(), to = plus(from, frame.carried);
    Vector3 there = to;
    if (off(frame.carried, {0, 0, 0}, kHardly) && !may_go(from, to, &there) && !off(from, there, kHardly)) {
        shows = 6;
        frame.m60 = frame.carried = {0, 0, 0};
        return;
    }
    if (!start_action(*entity, asked)) return;
    frame.m60 = frame.carried = {0, 0, 0};
    go_by_action(frame.seconds, frame.to, frame.m60, frame.carried, frame.turn, new_look);
}

// In its idle state it is 0x00371F64.
ActionAsked CEnemyMovement::action_to_show() {
    if (state == State::kWalking) return walking_action();
    if (state == State::kSide) return side_action();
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

// With an action to begin with, that plays first, and one to end with as it stops: until those are over.
ActionAsked CEnemyMovement::walking_action() {
    const WalkingActions names = its->walking_actions(*entity);
    ActionAsked asked;
    StringId& name = asked.name;
    const CAnimationComponent* const animation = animation_of(*entity);
    const auto* const ai = dynamic_cast<const CAIComponent*>(entity->way(Way::kAI));
    const auto plays = [this](const StringId& of) { return !of.empty() && plays_action(*entity, of.c_str()); };
    const auto has = [&](const StringId& of) { return !of.empty() && animation->find_action(StringId("FullBody"), of, false); };
    const auto begin_or = [&](uint8_t what, const StringId& begin, const StringId& usual) {
        const bool begins = shows != what && has(begin) && !plays(*names.front);   // that one for both ways, as in the original
        name = begins || plays(begin) ? begin : usual;
        shows = what;
    };
    if (ai && ai->own() && animation) {
        if (how_much == 0) {
            const StringId& end = shows == 2 ? *names.front_ends : *names.back_ends;
            if ((shows == 2 || shows == 3) && has(end)) name = end;
            if (plays(*names.front_ends)) name = *names.front_ends;
            else if (plays(*names.back_ends)) name = *names.back_ends;
            shows = 1;
        } else if ((0 <= way.x && 0 <= look.x) || !(crt::gt_or_nan(way.x, 0) || crt::gt_or_nan(look.x, 0))) {
            asked = to_run(false);
            if (name.empty()) begin_or(2, *names.front_begins, *names.front);
            shows = 2;
        } else {
            begin_or(3, *names.back_begins, *names.back);
        }
    }
    if (name.empty()) name = *names.relax;
    return asked;
}

// As it goes the other way than in the step before it turns round, and shows how it stands.
ActionAsked CEnemyMovement::side_action() {
    ActionAsked asked;
    CAnimationComponent* const animation = animation_of(*entity);
    const auto* const ai = dynamic_cast<const CAIComponent*>(entity->way(Way::kAI));
    asked.name = its->side_relax;
    if (!animation || !ai || !ai->own() || in_air) return asked;
    const bool against = (0 <= last_way.x && way.x < 0) || (0 >= last_way.x && way.x > 0);
    if (how_much == 0 || (!against && !(way.x > 0) && !(way.x < 0))) return shows = 1, asked;
    if (against) {
        if (animation->m_place != (way.x > 0 ? kOnTheRight : kOnTheLeft)) turn_round(true);
    } else {
        animation->m_place = way.x > 0 ? (animation->m_place & ~kOnTheLeft) | kOnTheRight : (animation->m_place & ~kOnTheRight) | kOnTheLeft;
        if (!side_walk.empty()) asked.name = side_walk;
    }
    shows = 2;
    return asked;
}

StringId CEnemyMovement::stopped_action() const {
    switch (state) {
        case State::kIdle: return its->idle;
        case State::kWalking: return *its->walking_actions(*entity).relax;
        case State::kFlying: return its->flying_relax;
        case State::kSide: return its->side_relax;
        default: return StringId("");
    }
}

void CEnemyMovement::end_fall_or_stop() {
    end_fall();
    ActionAsked asked;
    if (shows == 6) asked.name = stopped_action();
    if (!asked.name.empty()) start_action(*entity, asked);
}

bool CEnemyMovement::turned_by_action() const {
    const CAnimationComponent* const animation = animation_of(*entity);
    return animation && animation->m_tree && animation->m_tree->m149;
}

bool CEnemyMovement::is_turned(StepFrame& frame) const {
    using Turn180 = CCharClassEnemyMovement::Turn180;
    const Vector3 from = frame.from.angles(), to = frame.to.angles();
    const auto other_side = [](float a, float b) {       // one more than 1, the other less than -1, as bits
        return std::bit_cast<int32_t>(a) > 0x3F800000 && std::bit_cast<uint32_t>(b) > 0xBF800000;
    };
    switch (its->turn_180) {
        case Turn180::kAxisX: return other_side(from.x, to.x) || other_side(to.x, from.x);
        case Turn180::kAxisY: return other_side(from.y, to.y) || other_side(to.y, from.y);
        case Turn180::kDot: {
            const auto alike = [&](const Vector3& of) { return std::bit_cast<uint32_t>(canonical(dot(msr::turned(turn_by(from), of), msr::turned(turn_by(to), of)))); };
            constexpr uint32_t kBack = 0xBF666666;       // -0.9: what is below it is above that, as bits
            return alike({0, 0, 1}) > kBack && (!its->along_ground || alike({0, 1, 0}) < kBack);   // on the ground not one that is upside down now
        }
        default: return false;
    }
}

bool CEnemyMovement::turn_round(bool only_after) {
    auto* const ai = dynamic_cast<CAIComponent*>(entity->way(Way::kAI));
    if (!ai || !ai->own()) return false;
    const StringId action = ai->own()->turn_action(*entity);
    if (!has_action(*entity, action.c_str())) return false;
    ActionAsked asked;
    asked.name = action;
    asked.only_after = only_after;
    if (!action_has(*entity, "Ignore Turn") && !turned_by_action() && start_action(*entity, asked)) since_turn = 0, ai->turned_round();
    if (its->along_ground && !action_has(*entity, "Ignore Turn")) walk.turn_round(ai->m_path);
    return true;
}

Motion CEnemyMovement::motion_of(StepFrame& frame) const {
    Motion motion;
    motion.m_seconds = frame.seconds;
    motion.m_place = frame.from.place(), motion.m_angles = frame.from.angles();
    motion.m_more_speed = more_speed, motion.m_speed = speed, motion.m_added = added;
    motion.m40 = motion.m_carried = scaled(scaled(frame.carried, canonical(1.0f / frame.seconds)), frame.seconds);
    motion.m_flattest = kFlattest;
    return motion;
}

void CEnemyMovement::take_moved(const Moved& moved, StepFrame& frame) {
    frame.to.put_at(moved.m_place);
    speed = moved.m_speed, added = moved.m_added;
}

// First against the player, who only stops what goes at her, then against the level: that goes on with the speeds and the contacts of the first.
void CEnemyMovement::move_through_level(StepFrame& frame) {
    MoveState move_state;
    MoveOptions options;
    options.m_leaves_ground = true;
    options.m_down = down();
    const auto go = [&] { take_moved(move(options, motion_of(frame), &move_state, this), frame); };
    static const StringId kAgainstPlayer("CharacterPlayerCollision");   // what kind of collider it is
    if (player_to_hurt() && !action_has(*entity, "Ignore Character Player Collision")) {
        CCollisionComponent* const its_colliders = colliders();
        options.m_thing = its_colliders ? its_colliders->find_kind(kAgainstPlayer) : nullptr;   // FIX (A): the original reads through null
        options.m_layers = options.m_pushing = kCharacterPlayer;
        options.m_pushing_last = stopping;
        if (options.m_thing) go();
    }
    move_front(frame, move_state);
    options.m_thing = collider();
    if (!options.m_thing) return;
    options.m_rounds = static_cast<uint32_t>(its->collision_rounds);
    options.m_layers = options.m_pushing = options.m_pushing_last = stopping;
    options.m0C = its->stops_in_last_round ? 1 : 2;
    if (pushed_by_electric_blow && options.m_rounds < 2) options.m_rounds = 2, options.m0C = 1;
    options.m_in_level = its->only_its_scenery;
    if (const CSpawnPointComponent* const point = entity->way(Way::kLife) ? point_of(*entity) : nullptr; point && point->m_within)
        options.m_spaces[options.m_other_spaces++] = point->m_within.get();
    go();
}

bool CEnemyMovement::touched(const Touch& touch, const MoveRound& round) {
    const Contact& contact = touch.m_contact;
    if (touch.m_collider && touch.m_collider->m_layers & kCharacterPlayer && contact.m_says & Contact::kToward &&
        std::bit_cast<uint32_t>(contact.m_toward.y) > 0xBF19999A)   // it comes down on her: below -0.6
        return false;
    if (!CCharacterMovement::touched(touch, round)) return false;
    const bool beside = std::bit_cast<int32_t>(std::abs(contact.m_normal.y)) < 0x3ECCCCCD;   // 0.4
    const auto* const ai = dynamic_cast<const CAIComponent*>(entity->way(Way::kAI));
    if (!ai) return true;
    if (is_flying() || beside) ai->met(touch);
    if (beside && !its->along_ground) {
        shows = 6;
        ai->met_wall(touch);
    }
    return true;
}

void CEnemyMovement::round_done(const MoveRound& round) {
    keep_smart_object(round);
    MoveState& now = round.m_state;
    if (now.m_ground.m_collider) {
        keep_touch(now.m_ground);
        if (in_air) in_air = false, air_changed();
    } else {
        kept_touch.m_collider = {}, kept_touch.m_contact.m_says = 0;
    }
    if (in_air || !g_level_shapes) return;               // FIX (A): without a level the original reads through null
    GroundSearch how;
    how.down = down();
    how.below = its->ground_tolerance;
    how.above = std::numeric_limits<float>::max();
    how.flattest = kFlattest;
    Touch found;
    if (!find_ground(g_level_shapes->m_space, m1C8, *round.m_options.m_thing, now.m_place, how, nullptr, &found)) {
        if (on_ground) on_ground = false, ground_changed();
        if (!in_air) in_air = true, air_changed();
        kept_touch.m_collider = {}, kept_touch.m_contact.m_says = 0;
        return;
    }
    // On the ground it keeps what goes along that, and what goes up from it.
    const Vector3 toward = found.m_contact.m_toward, up{-toward.x, -toward.y, -toward.z};
    const float rises = canonical(dot(up, now.m_way_speed));
    const Vector3 lifts = scaled(up, 0 > rises ? 0 : rises);
    if (m80) {
        now.m_speed = {0, 0, 0};
        now.m_way_speed = lifts;
    } else {
        now.m_speed = minus(now.m_way_speed, scaled(up, rises));
        now.m_way_speed = plus(now.m_speed, lifts);
    }
    keep_touch(found);
    if (!on_ground) on_ground = true, ground_changed();
    if (its->along_ground) walk.m_at = plane::xy(found.m_contact.m_at);
}

bool CEnemyMovement::past_path(const CAIComponent& ai, const Vector3& from, const Vector3& to, Vector3* out) const {
    const float goes = canonical(to.x - from.x), more = ai.own()->m_past_path;
    if (0 < goes) {
        if (crt::le_or_nan(to.x, canonical(ai.m_path.line(ai.m_path.lines() - 1).to.x + more))) return false;
        *out = crt::le_or_nan(to.x, from.x) ? to : from;
    } else {
        if (!(goes < 0) || crt::ge_or_nan(to.x, canonical(ai.m_path.line(0).from.x - more))) return false;
        *out = crt::ge_or_nan(to.x, from.x) ? to : from;
    }
    return true;
}

// What its navigation says takes the place of the end before the player's box, as in the original.
bool CEnemyMovement::may_go(const Vector3& from, const Vector3& to, Vector3* out) const {
    if (!is_limited) return true;
    *out = to;
    const auto* const ai = dynamic_cast<const CAIComponent*>(entity->way(Way::kAI));
    if (ai && ai->own() && !ai->own()->m_leaves_path && !is_flying() && ai->m_path.lines() > 0 && !action_has(*entity, "Ignore Cant Fall") && past_path(*ai, from, to, out)) return false;
    if (CEntity* const player = player_to_hurt()) {
        Contacts contacts;
        box_meets_segment(box_of(*player), plane::xy(from), plane::xy(to), true, contacts);
        if (contacts.m_count != 0) {
            const Vector3 along = direction(minus(to, from));
            *out = minus(contacts.m_all[0].m_at, scaled(along, entity->mC0));
            if (crt::le_or_nan(canonical(dot(along, direction(minus(*out, from)))), 0)) *out = from;
        }
    }
    const CAINavigationComponent* const navigation = entity->way(Way::kAI) ? navigation_of(*entity) : nullptr;
    return navigation && navigation->mode() ? navigation->mode()->may_go(from, to, out) : true;
}

void CSideEnemyMovement::begin_play() {
    CEnemyMovement::begin_play();
    first_angles = entity->place.angles();
}

void CEnemyMovement::was_frozen() {
    if (!its->moves_when_frozen) return;
    const Vector3 angles = entity->place.angles();
    entity->face({0, angles.y, angles.z});
}

void CSideEnemyMovement::was_frozen() {
    const auto* const ai = dynamic_cast<const CAIComponent*>(entity->way(Way::kAI));
    if (ai && ai->own() && ai->own()->m_follows == CCharClassAIComponent::Follows::kWalls) return;
    entity->face({0, 0x1.921fb6p+0f, 0});
}

bool CSideEnemyMovement::keeps_its_angles() const { return !its || !its->along_ground || CEnemyMovement::keeps_its_angles(); }

Vector3 CSideEnemyMovement::angles_on_path() const { return within_half_turn(Vector3{-leans_on_path(), entity->place.angles().y, 0}); }

bool CSideEnemyMovement::turn_round(bool only_after) {
    const bool turns = CEnemyMovement::turn_round(only_after);
    if (CAnimationComponent* const animation = animation_of(*entity)) {
        if (animation->m_place == kOnTheLeft) animation->m_place = kOnTheRight;
        else animation->m_place = (animation->m_place & ~kOnTheRight) | kOnTheLeft;
    }
    return turns;
}

// On a curve the way that it goes, whichever its side is.
Vector3 CSideEnemyMovement::line_it_looks_along() const {
    const CAnimationComponent* const animation = animation_of(*entity);
    if (!animation) return {0, 0, 0};
    if (walk.m_on_curve) return {walk.m_way.x, walk.m_way.y, 0};
    const Vector2 along = plane::minus(walk.m_now.to, walk.m_now.from);
    return animation->m_place & kOnTheLeft ? Vector3{-along.x, -along.y, -0.0f} : Vector3{along.x, along.y, 0};
}

void CSideEnemyMovement::ask_to_go(const Vector3* to, const Vector3*, const float* much) {
    if (!enabled() || !entity->way(Way::kAnimation)) return;
    const Vector3 to_look = to ? Vector3{0 < to->x ? 1.0f : -1.0f, look.y, look.z} : look;
    ask_next(to, &to_look, much);
}

// The faster it goes, the more it is turned to that side and leans.
void CSideEnemyMovement::set_angles(Vector3& angles) {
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

void CGulluggMovement::set_angles(Vector3& angles) {
    if (looks_along)
        angles = looking_angles(angles);
    else
        CSideEnemyMovement::set_angles(angles);
}

}  // namespace msr::game
