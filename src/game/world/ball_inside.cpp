// The ball inside the Metroid Queen: her mouth takes it in, and from then on her throat moves it, not its own rolling. docs/queen.md, "Her mouth".
#include <bit>
#include <numbers>

#include "crt/arm_float.h"
#include "game/engine/easing.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/math/matrix.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/queen_ai.h"
#include "game/world/special_energy_component.h"

namespace msr::game {
namespace {

using crt::canonical;

constexpr Vector3 kEntrance{0x1.6547aep+4f, 11242, 0};   // in the level of Area 10: where her mouth is while she is stunned. 0x00791554, set by 0x00638E04

const StringId kArmor("EnergyShield"), kSlowsTime("PhaseDisplacement"), kScan("ScanningPulse"), kBeams("EnergyWave");

float held(float x, float low, float high) { return x <= low ? low : x >= high ? high : x; }

// The ball's, or else Samus's.
CAbilityComponent* abilities_for(const CEntity& ball) {
    if (CAbilityComponent* const its = abilities_of(ball)) return its;
    const CEntity* const samus = game_entities().m_first_player.get();
    return samus ? abilities_of(*samus) : nullptr;
}

}  // namespace

void CMorphBallMovement::hold_inside(CEntity* whose) {
    if (m_inside.get() == whose) return;
    m_inside = EntityHandle(whose);
    m_was_in = m_is_led_in = false;
    CAnimationComponent* const plays = animation_of(*entity);
    if (whose) {
        if (moves_as == BallWay::kHolds || flies()) move_as(BallWay::kRolls, Looks::kChanges);
        Vector3 at = kEntrance;
        const float here = entity->place.place().y;
        m_comes_down = canonical(kEntrance.y - here);
        if (m_comes_down > 0) m_comes_down = 0;
        else at.y = here;
        entity->put_at(at);
        entity->face({0, std::numbers::pi_v<float> / 2, 0});
        m_is_led_in = true;
        constexpr uint16_t kActions = bit_of(PlayerAction::kMove) | bit_of(PlayerAction::kLook) | bit_of(PlayerAction::kFire) | bit_of(PlayerAction::kJump) | bit_of(PlayerAction::kMelee);
        if (auto* const input = dynamic_cast<CInputComponent*>(entity->way(Way::kInput))) input->ignore({.actions = kActions, .to_right = true, .to_left = true}, true);
        if (plays) plays->play(StringId("queeninside"), -1.0f, 0), plays->hold(true);
        m_ability_before = StringId("");
    } else {
        if (plays) plays->play(StringId("relax"), -1.0f, kOnlyAfter), plays->hold(false);
    }

    CAbilityComponent* const abilities = abilities_for(*entity);
    if (!abilities) return;
    for (const StringId* const name : {&kSlowsTime, &kScan, &kBeams}) {
        CAbility* const each = abilities->ability(*name);
        if (each) each->make_available(!whose), each->m_can_be_chosen = !whose;
    }
    if (whose) {
        const StringId chosen = abilities->m_chosen ? abilities->m_chosen->m_kind->m_name : StringId("");
        if (chosen == kArmor) return;
        abilities->choose(abilities->ability(kArmor), true);
        m_ability_before = chosen;
        return;
    }
    if (!m_ability_before.empty()) {
        abilities->choose(abilities->ability(m_ability_before), true);
        m_ability_before = StringId("");
    }
    if (const CSpecialEnergyComponent* const aeion = aeion_of(*abilities->entity); aeion && aeion->amount() == 0)
        for (const StringId* const name : {&kSlowsTime, &kScan, &kArmor, &kBeams})
            if (CAbility* const each = abilities->ability(*name)) each->turn_off(false);
}

// First it rolls in by itself, slower and slower. From then on the stick takes it further in, and back to there, but never out by the mouth.
void CMorphBallMovement::step_inside(float delta) {
    constexpr float kLedFor = 0x1.133334p+2f, kThere = 3.75f, kComesDown = 150;   // 4.3 seconds
    CAnimationComponent* const plays = animation_of(*entity);
    const Action* const action = plays ? plays->action_in("FullBody") : nullptr;
    if (!action) return;                             // FIX (A): the original reads through null
    Vector3 at = entity->place.place();
    const float all = action->seconds, was = plays->seconds_in("FullBody");
    float now = was;
    const auto go = [&](float from, float seconds, float way) {
        const Matrix moves = plays->motion_from(from, seconds, false, false, kMotionPlace);
        at = {canonical(at.x + way * moves.rows[2][3]), canonical(at.y + way * moves.rows[1][3]), canonical(at.z - way * moves.rows[0][3])};
    };
    if (!m_was_in && was < kLedFor) {
        const float share = canonical(1.0f - canonical(canonical(kLedFor - was) / kLedFor));
        float goes = 1;
        if (std::bit_cast<int32_t>(share) < 0x3F000000) goes = follow_curve(canonical(share * 2.0f), "s");
        else if (std::bit_cast<int32_t>(share) >= 0x3F400000) goes = canonical(canonical(follow_curve(canonical(canonical(share - 0.75f) * 4.0f), "is") * 1.8f) - 0.8f);
        const float seconds = canonical(delta * canonical(goes + 1.0f));
        now = held(canonical(was + seconds), 0, all);
        go(was, seconds, 1);
        if (m_comes_down < 0) {
            const float left = canonical(m_comes_down + canonical(delta * kComesDown));
            at.y = canonical(left >= 0 ? at.y + m_comes_down : at.y - canonical(delta * kComesDown));
            m_comes_down = left >= 0 ? 0 : left;
        }
        plays->set_time(now, false);
    }
    if (now >= kThere) {
        if (m_is_led_in) {
            m_is_led_in = false;
            if (auto* const input = dynamic_cast<CInputComponent*>(entity->way(Way::kInput))) input->ignore_nothing();
            m_way = {0, 0, 0};
        }
        if (m_way.x != 0) {
            if (m_was_in) {
                const bool deeper = m_way.x < 0;
                const float to = held(canonical(deeper ? now + delta : now - delta), kThere, all), seconds = canonical(std::abs(canonical(was - to)));
                go(deeper ? was : to, seconds, deeper ? 1.0f : -1.0f);
                plays->set_time(to, false);
            }
            m_was_in = true;
        }
    }
    entity->place.put_at(at);
    entity->was_placed = true;
}

}  // namespace msr::game
