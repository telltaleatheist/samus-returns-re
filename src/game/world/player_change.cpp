#include "game/world/player_change.h"

#include <cmath>
#include <limits>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/level_shapes.h"
#include "game/world/players.h"
#include "game/world/samus_movement.h"
#include "game/world/sub_areas.h"
#include "game/world/trigger_component.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr float kNear = 5;

Vector3 plus(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }

CPlayerMovement& movement_of(const CEntity& player) { return static_cast<CPlayerMovement&>(*player.way(Way::kPlayerMovement)); }

// FIX (A): without a shape the original reads through null.
Bounds3 box_of(const Collider* of) { return of && of->m_shape ? of->m_shape->box(of->m_shape->m_place) : Bounds3{}; }

// The ground at most 20 below a player's collider, less steep than about 72 degrees.
bool ground_under(CPlayerMovement& of, const Collider* its, const Vector3& place, Vector3* stands_at, Touch* touch) {
    const GroundSearch how{.below = 20, .above = std::numeric_limits<float>::max(), .flattest = -0.3f};
    return g_level_shapes && its && find_ground(g_level_shapes->m_space, of.m1C8, *its, place, how, stands_at, touch);
}

void hear_at_once(const CEntity& player) {                       // @ 0x001F2850
    if (auto* const its = dynamic_cast<CInputComponent*>(player.way(Way::kInput))) its->m_listener.m_deaf_steps = 0;
}

bool is_faded_crossing() { return g_sub_areas && g_sub_areas->crossing() == SubAreas::Crossing::kFaded; }

void ask(GameObject& game, PlayerChange next, bool to_place, bool forced) {
    game.m_change_is_forced = forced || (game.m_change == next && game.m_change_is_forced);
    game.m_change = next;
    game.m_change_to_place = to_place;
}

}  // namespace

void ask_for_ball(GameObject& game, bool to_place, bool forced) {
    ask(game, PlayerChange::kToBall, to_place, forced);
    game.m_change_how = StandsUp::kNothing;
    game.m_change_action = StringId();
    game.m_change_tries_both = false;
    if (EntityLists& lists = game_entities(); !lists.m_player_is_stepping) change_player(game, lists);
}

void ask_for_samus(GameObject& game, bool to_place, bool forced, StandsUp how, const StringId& action, bool tries_both_sides) {
    ask(game, PlayerChange::kToSamus, to_place, forced);
    game.m_change_how = how;
    game.m_change_action = action;
    game.m_change_tries_both = tries_both_sides;
    if (EntityLists& lists = game_entities(); !lists.m_player_is_stepping) change_player(game, lists);
}

bool may_become_ball(const EntityLists& lists) { return lists.m_player.get() != lists.m_second_player.get() && !is_faded_crossing(); }

void change_player(GameObject& game, EntityLists& lists) {
    if (game.m_change == PlayerChange::kToSamus) {
        RoomForSamus room;
        if (find_room_for_samus(lists, room, game.m_change_tries_both) || game.m_change_is_forced)
            become_samus(lists, game.m_change_to_place ? &room : nullptr, game.m_change_how, game.m_change_action);
    } else if (game.m_change == PlayerChange::kToBall) {
        if (game.m_change_is_forced || may_become_ball(lists)) become_ball(lists);
    }
    game.m_change = PlayerChange::kNone;
}

bool find_room_for_samus(EntityLists& lists, RoomForSamus& found, bool tries_both_sides) {
    if (lists.m_player.get() == lists.m_first_player.get()) return false;
    const CEntity &samus = *lists.m_first_player.get(), &ball = *lists.m_second_player.get();
    auto& hers = static_cast<CSamusMovement&>(movement_of(samus));
    const auto try_side = [&](bool upper) {
        found.place = plus(ball.place.place(), from_ball_to_samus(lists, movement_of(ball), upper));
        const Vector3 from = plus(found.place, {0, kNear, 0});
        Vector3 stands_at = hers.drop_from(from, canonical(samus.mCC.y + kNear), &found.near_ground, nullptr);
        found.on_ground = found.near_ground && ground_under(hers, hers.usual_collider(), found.place, &stands_at, nullptr);
        return hers.find_room(found.place, hers.m1C8);
    };
    const bool has_room = try_side(false) || (tries_both_sides && try_side(true));
    return has_room && !is_faded_crossing();
}

Vector3 from_samus_to_ball(const EntityLists& lists, CPlayerMovement& hers) {
    const CEntity* const ball = lists.m_second_player.get();
    if (!ball) return {0, 0, 0};
    const CPlayerMovement& its = movement_of(*ball);
    const float low = box_of(hers.collider()).least.y;
    return {canonical(ball->mC0 - hers.entity->mC0), canonical(low - box_of(its.m_by_action ? its.m_by_action : its.m_usual).least.y), 0};
}

Vector3 from_ball_to_samus(const EntityLists& lists, CPlayerMovement& balls, bool upper) {
    const CEntity *const samus = lists.m_first_player.get(), &ball = *balls.entity;
    if (!samus) return {0, 0, 0};
    CComponent *const its = ball.way(Way::kPlayerMovement), *const hers = samus->way(Way::kPlayerMovement);
    if (!its || !hers)
        return {canonical(samus->mC0 - ball.mC0), canonical(canonical(ball.mD8 - samus->mD8) + canonical(canonical(samus->mCC.y - ball.mCC.y) * 0.5f)), 0};
    const Bounds3 small = box_of(static_cast<CPlayerMovement*>(its)->usual_collider()), tall = box_of(static_cast<CPlayerMovement*>(hers)->usual_collider());
    const auto along = [&](float Vector3::*axis) {
        const auto middle = [axis](const Bounds3& of) { return canonical(canonical(of.least.*axis + of.most.*axis) * 0.5f); };
        const auto size = [axis](const Bounds3& of) { return canonical(of.most.*axis - of.least.*axis); };
        const float between = canonical(middle(small) - middle(tall)), more = canonical(canonical(size(tall) - size(small)) * 0.5f);
        return canonical(upper ? between - more : between + more);
    };
    return {along(&Vector3::x), along(&Vector3::y), 0};
}

void become_ball(EntityLists& lists) {
    CEntity* const ball = lists.m_second_player.get();
    if (!ball) return;
    if (auto* const rolls = dynamic_cast<CMorphBallMovement*>(&movement_of(*ball))) rolls->asks_for_samus = StandsUp::kNothing;
    if (lists.m_player.get() == ball) return;
    CEntity& samus = *lists.m_first_player.get();
    CPlayerMovement &hers = movement_of(samus), &its = movement_of(*ball);
    // In a spin and from an edge her place is the ball's.
    const bool same_place = action_has(samus, "Spin Jump") || action_has(samus, "Hang");
    const Vector3 place = plus(samus.place.place(), same_place ? Vector3{0, 0, 0} : from_samus_to_ball(lists, hers));
    let_play(lists, ball);
    samus.turn(false);
    ball->put_at(place);
    ball->turn(true);
    its.set_speed(hers.speed);
    its.look = hers.look;
    hear_at_once(*ball);
    Touch ground;
    if (ground_under(its, its.collider(), place, nullptr, &ground)) its.keep_touch(ground);
    else its.leave_ground();
    hers.m_ground_turns = false;
    hand_over_triggers(samus, *ball);
}

const StringId& stands_up_with(StandsUp how, bool on_ground, const StringId& action) {
    static const StringId kFalls("mb2fall"), kCrouched("mb2crouch"), kUpright("mb2relax"), kNone;
    if (!action.empty()) return action;
    if (!on_ground) return kFalls;
    return how == StandsUp::kCrouched ? kCrouched : how == StandsUp::kUpright ? kUpright : kNone;
}

void become_samus(EntityLists& lists, const RoomForSamus* room, StandsUp how, const StringId& action) {
    constexpr float kLeastSpeed = 0.1f, kPushed = 150;
    CEntity* const samus = lists.m_first_player.get();
    if (!samus) return;
    auto& hers = static_cast<CSamusMovement&>(movement_of(*samus));
    hers.asks_for_ball = false;
    if (lists.m_player.get() == samus) return;
    CEntity& ball = *lists.m_second_player.get();
    CPlayerMovement& its = movement_of(ball);
    const bool near_ground = room && room->near_ground, on_ground = room && room->on_ground;
    Vector3 place = room ? room->place : ball.place.place();
    if (!room) place.y = canonical(place.y + canonical(canonical(samus->mC8 - ball.mC8) + canonical(canonical(samus->mCC.y - ball.mCC.y) * 0.5f)));

    const StringId& begins = stands_up_with(how, on_ground, action);
    if (CAnimationComponent* const plays = animation_of(*samus); plays && !begins.empty()) plays->play(begins, -1, kOnlyAfter);
    ball.turn(false);
    let_play(lists, samus);
    samus->put_at(place);
    samus->face(CMovementComponent::angles_along(its.look));
    samus->turn(true);
    hear_at_once(*samus);
    if (near_ground && !on_ground) {                 // on a slope or an edge: aside
        const float along = its.speed.x;
        if (canonical(std::fabs(along) - kLeastSpeed) > 0) hers.set_speed({along > 0 ? kPushed : -kPushed, hers.speed.y, hers.speed.z});
    } else if (its.in_air) {
        hers.set_speed(its.speed);
        hers.look = its.look;
    }
    if (const bool in_air = !(near_ground && on_ground); hers.in_air != in_air) {
        hers.in_air = in_air;
        hers.air_changed();
    }
    if (hers.on_ground != on_ground) {
        hers.on_ground = on_ground;
        hers.ground_changed();
    }
    if (Touch ground; on_ground && ground_under(hers, hers.collider(), place, nullptr, &ground)) hers.keep_touch(ground);
    its.m_ground_turns = false;
    if (const auto* const rolled = dynamic_cast<const CMorphBallMovement*>(&its)) rolled->end_change_of_look();
    hand_over_triggers(ball, *samus);
}

}  // namespace msr::game
