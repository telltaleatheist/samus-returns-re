#include "game/world/gamma_movement.h"

#include <bit>

#include "crt/arm_float.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/gamma_ai.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassGammaMovement::s_class = a_class<CCharClassGammaMovement, CCharClassEnemyMovement>("CCharClassGammaMovement");
constinit CClass CGammaMovement::s_class = a_class<CGammaMovement, CEnemyMovement>("CGammaMovement");

void CCharClassGammaMovement::declare(Declare<CCharClassGammaMovement>& d) {
    using C = CCharClassGammaMovement;
    d.property<&C::frozen_relax>("m_sFrozenWalkingRelaxAnim", "frozenrelax");
    d.property<&C::frozen_front>("m_sFrozenWalkingFrontAnim", "frozenwalk");
    d.property<&C::frozen_back>("m_sFrozenWalkingBackAnim", "frozenback");
    d.property<&C::frozen_front_begins>("m_sFrozenWalkingFrontInitAnim", "frozenwalkinit");
    d.property<&C::frozen_back_begins>("m_sFrozenWalkingBackInitAnim", "frozenbackinit");
    d.property<&C::frozen_front_ends>("m_sFrozenWalkingFrontEndAnim", "frozenwalkend");
    d.property<&C::frozen_back_ends>("m_sFrozenWalkingBackEndAnim", "frozenbackend");
}

bool CGammaMovement::touched(const Touch& touch, const MoveRound& round) {
    const bool begins = action_has(*entity, "Fall Init");
    if (begins || action_has(*entity, "Fall")) {
        const Vector3 toward = touch.m_contact.m_toward;
        const bool against = (real_speed.x > 0 && toward.x > 0) || (real_speed.x < 0 && toward.x < 0);
        if (against && toward.y <= 0) {
            const float side = toward.x <= 0 ? -1.0f : 1.0f;
            const bool steep = 0 <= canonical(canonical(toward.x * side) + toward.y);
            start_action(*entity, steep ? begins ? "fallinitdown" : "falldown" : begins ? "fallinitfront" : "fallfront", 8);
        }
    }
    return CEnemyMovement::touched(touch, round);
}

bool front_touched(MoveListener& whom, const Touch& touch, const MoveRound& round) {
    return std::bit_cast<int32_t>(canonical(touch.m_contact.m_normal.y)) >= 0x3F733333 || whom.touched(touch, round);   // 0.95
}

ActionAsked CGammaMovement::walking_action() {
    const auto* const ai = dynamic_cast<const CGammaAIComponent*>(entity->way(Way::kAI));
    const auto* const own = dynamic_cast<const CCharClassGammaMovement*>(its);
    if (!ai || !ai->m_is_frozen || !own) return CEnemyMovement::walking_action();
    ActionAsked asked;
    StringId& name = asked.name;
    const CAnimationComponent* const animation = animation_of(*entity);
    const auto plays = [this](const StringId& of) { return !of.empty() && plays_action(*entity, of.c_str()); };
    const auto has = [&](const StringId& of) { return !of.empty() && animation->find_action(StringId("FullBody"), of, false); };
    if (animation && how_much == 0) {
        name = own->frozen_relax;
        if (shows == 2 && has(own->frozen_front_ends) && !plays(own->frozen_front)) name = own->frozen_front_ends;
        if (shows == 3 && has(own->frozen_back_ends)) name = own->frozen_back_ends;
        if (plays(own->frozen_front_ends)) name = own->frozen_front_ends;
        else if (plays(own->frozen_back_ends)) name = own->frozen_back_ends;
        shows = 1;
    } else if (animation && ((0 <= way.x && 0 <= look.x) || !(crt::gt_or_nan(way.x, 0) || crt::gt_or_nan(look.x, 0)))) {
        const bool begins = shows != 2 && has(own->frozen_front_begins) && !plays(own->frozen_front);
        name = begins || plays(own->frozen_front_begins) ? own->frozen_front_begins : own->frozen_front;
        shows = 2;
    } else if (animation) {
        const bool begins = shows != 3 && has(own->frozen_back_begins);
        name = begins || plays(own->frozen_back_begins) ? own->frozen_back_begins : own->frozen_back;
        shows = 3;
    }
    if (name.empty()) name = own->frozen_relax;
    return asked;
}

namespace {
struct FrontContacts : MoveListener {
    explicit FrontContacts(MoveListener& whom) : m_whom(whom) {}
    bool touched(const Touch& touch, const MoveRound& round) override { return front_touched(m_whom, touch, round); }

    MoveListener& m_whom;
};
}  // namespace

void CGammaMovement::move_front(StepFrame& frame, MoveState& state) {
    static const StringId kParts[] = {StringId("CharacterFront002"), StringId("CharacterFront001")};
    FrontContacts listener(*this);
    for (const StringId& each : kParts) {
        CCollisionComponent* const its_colliders = colliders();
        MoveOptions options;
        options.m_leaves_ground = true;
        options.m_thing = its_colliders ? its_colliders->find(each) : nullptr;
        if (!options.m_thing) continue;
        options.m0C = its->stops_in_last_round ? 1 : 0;
        options.m_layers = options.m_pushing = options.m_pushing_last = stopping;
        take_moved(move(options, motion_of(frame), &state, &listener), frame);
    }
}

}  // namespace msr::game
