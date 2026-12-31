#include "game/world/ridley_grab.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/collision/plane.h"
#include "game/engine/game_object.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ball_movement.h"
#include "game/world/entity.h"
#include "game/world/grab_component.h"
#include "game/world/player_change.h"
#include "game/world/ridley_ai.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassRidleyGrabAttack::s_class = a_class<CCharClassRidleyGrabAttack, CCharClassRidleyAttack>("CCharClassRidleyGrabAttack");
constinit CClass CRidleyGrabAttack::s_class = a_class<CRidleyGrabAttack, CRidleyAttack>("CRidleyGrabAttack");

namespace {

CRidleyAIComponent* ridley_of(const CEntity& entity) { return dynamic_cast<CRidleyAIComponent*>(entity.way(Way::kAI)); }

bool is_held_by_floor(const CMorphBallMovement* ball) { return ball && ball->kept_touch.m_collider && ball->kept_touch.m_contact.m_normal.y > 0; }
const CMorphBallMovement* ball_of(const CEntity& her) { return dynamic_cast<const CMorphBallMovement*>(her.way(Way::kMorphBallMovement)); }

}  // namespace

void CRidleyGrabAttack::take_settings(const CCharClassAttack* its) {
    CRidleyAttack::take_settings(its);
    if (its) m_its_grab = dynamic_cast<const CCharClassRidleyGrabAttack*>(its);
}

void CRidleyGrabAttack::begins() {
    CRidleyAttack::begins();
    m_is_on_its_way = m_is_past = m_has_her = m_beats_her = m_takes_hold = false;
    CRidleyAIComponent* const ai = ridley_of(*m_entity);
    if (!ai || !ai->own()) return;
    const Vector3 at = m_entity->place.place();
    m_entity->place.put_at({at.x, canonical(ai->settings().m_flies_at + ai->m_room.least.y), at.z});
    m_entity->was_placed = true;
    ai->m_has_grabbed = true;
}

float CRidleyGrabAttack::ahead(const CEntity& target) const {
    const float here = m_entity->place.place().x, there = target.place.place().x;
    return m_entity->place.angles().y > 0 ? canonical(there - here) : canonical(here - there);
}

bool CRidleyGrabAttack::action_ended(const Action& ended) {
    static const StringId kInit("attackgrabinit"), kWall("attackgrabwall"), kFlies("attackgrab"), kTurns("attackgrabturn"), kLeaves("attackgrabwallend"), kLeavesTurned("attackgrabwallendturn");
    CAnimationComponent* const animation = animation_of(*m_entity);
    const CEntity* const target = target_of(*m_entity);
    if (!animation) return CRidleyAttack::action_ended(ended);
    if (ended.name == kInit) {
        m_is_on_its_way = true;
        // FIX (A): without settings of its kind the original reads through null
        const bool turns = target && m_its_grab && ahead(*target) < -m_its_grab->m_turns_past;
        animation->play(turns ? kTurns : kFlies, -1.0f);
        if (turns) m_is_past = true;
    } else if (ended.name == kWall && target) {
        const float here = m_entity->place.place().x, there = target->place.place().x, turned = m_entity->place.angles().y;
        const bool is_behind = (turned > 0 && here > there) || (turned < 0 && here < there);
        animation->play(is_behind ? kLeavesTurned : kLeaves, -1.0f);
    }
    return CRidleyAttack::action_ended(ended);
}

void CRidleyGrabAttack::step(float) {
    const CGrabComponent* const holds = grab_of(*m_entity);
    if (m_takes_hold) {
        m_takes_hold = false;
        take_hold();
    } else if (holds && holds->is_in_grab()) {
        carry_her();
    } else if (m_is_on_its_way && !m_is_past) {
        fly();
    }
}

// Her part holds him, as his action says; his place leads.
void CRidleyGrabAttack::take_hold() {
    static const StringId kToLeft("grabridleysamusleftinit"), kToRight("grabridleysamusrightinit");
    const CGrabComponent* const own = grab_of(*m_entity);
    const auto* const its = own ? dynamic_cast<const CCharClassGrabComponent*>(own->settings) : nullptr;
    const CEntity* target = target_of(*m_entity);
    if (!its || !target) return;
    const StringId& wanted = m_entity->place.angles().y < 0 ? kToLeft : kToRight;
    for (const Grab& kind : its->m_kinds) {
        if (!(kind.m_action == wanted)) continue;
        if (target->way(Way::kMorphBallMovement)) {
            ask_for_samus(*g_game, true, true, StandsUp::kCrouched, StringId(""), false);
            target = target_of(*m_entity);
        }
        if (CGrabComponent* const hers = target ? grab_of(*target) : nullptr) hers->ask(kind, *m_entity);   // FIX (A): without a target the original reads through null
        m_has_her = true;
        return;
    }
}

void CRidleyGrabAttack::carry_her() {
    static const StringId kLeftEnd("grabridleysamusleftend"), kRightEnd("grabridleysamusrightend");
    constexpr float kNearEnd = 800.0f;
    CAnimationComponent* const animation = animation_of(*m_entity);
    if (m_beats_her || !animation || plays_action(*m_entity, kLeftEnd.c_str()) || plays_action(*m_entity, kRightEnd.c_str()) || plane::whole(to_edge()) > plane::whole(kNearEnd)) return;
    if (plays_action(*m_entity, "grabridleysamusleft")) m_beats_her = animation->play(kLeftEnd, -1.0f);
    else if (plays_action(*m_entity, "grabridleysamusright")) m_beats_her = animation->play(kRightEnd, -1.0f);
}

void CRidleyGrabAttack::fly() {
    static const StringId kStops("attackgrabend"), kTurns("attackgrabturn"), kWall("attackgrabwall");
    if (!m_its_grab) return;                         // FIX (A): the original reads through null
    const CEntity* const target = target_of(*m_entity);
    const float in_front = target ? ahead(*target) : 0.0f;
    const bool is_near = to_edge() <= m_its_grab->m_stops_from_wall, is_far_past = target && in_front < -m_its_grab->m_goes_past;
    CAnimationComponent* const animation = animation_of(*m_entity);
    if ((!is_near && !is_far_past) || !animation) return;
    m_is_past = true;
    const bool turns_at_wall = target && (in_front < 0 || is_held_by_floor(ball_of(*target)));
    animation->play(!is_near ? kTurns : turns_at_wall ? kWall : kStops, -1.0f);
}

bool CRidleyGrabAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    const CRidleyAIComponent* const ai = ridley_of(*m_entity);
    const CEntity* const target = target_of(*m_entity);
    if (ai && !ai->can_come_down(0)) return false;
    if (target && in_space_jump(*target)) return false;
    const CMorphBallMovement* const ball = target ? ball_of(*target) : nullptr;
    if (ball && !ball->in_air && is_held_by_floor(ball)) return false;
    return CRidleyAttack::may_be_chosen(asked, number);
}

void CRidleyGrabAttack::distances(int32_t number, float* least, float* most) const {
    constexpr float kFar = 1800.0f;
    const CEntity* const target = target_of(*m_entity);
    if (!target) return CRidleyAttack::distances(number, least, most);
    const float here = m_entity->place.place().x, there = target->place.place().x, turned = m_entity->place.angles().y;
    if (plane::whole(std::fabs(canonical(here - there))) >= plane::whole(kFar)) return;
    if ((turned > 0 && here < there) || (turned < 0 && there < here)) *least = *most = kFar;
}

}  // namespace msr::game
