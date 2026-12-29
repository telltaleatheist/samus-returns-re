#include "game/world/ai_attack_component.h"

#include <cmath>
#include <numbers>

#include "crt/arm_float.h"
#include "game/base/named_values.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/reflection/declare.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/charge_attack.h"
#include "game/world/enemy_movement_settings.h"
#include "game/world/entity.h"
#include "game/world/grab_component.h"
#include "game/world/level_shapes.h"

namespace msr::game {

using crt::canonical;

constinit CClass CAttack::s_class = a_class<CAttack, CTypedObject>("CAttack");
constinit CClass CAIAttackComponent::s_class = a_class<CAIAttackComponent, CAttackComponent>("CAIAttackComponent");

namespace {

constexpr HitResult kNotNow = HitResult(5);          // it counts as a hit all the same, unless that was to be without a reaction

CAIComponent* ai_of(const CEntity& entity) { return dynamic_cast<CAIComponent*>(entity.way(Way::kAI)); }

}  // namespace

void CAIAttackComponent::listen_to(CEnemyMovement* moves) {
    if (auto* const last = static_cast<CEnemyMovement*>(m_moves.get())) last->no_longer_tells(*this);
    m_moves.clear();
    if (!moves) return;
    m_moves = ObjectRef(moves);
    moves->tells(*this);
}

void CAIAttackComponent::prepare() {
    if (auto* const moves = dynamic_cast<CEnemyMovement*>(entity->way(Way::kEnemyMovement))) listen_to(moves);
}

void CAIAttackComponent::stepped(How how) {
    if (how != How::kStopped) return;
    if (auto* const charge = dynamic_cast<CChargeAttack*>(m_attack)) charge->was_stopped();
    if (auto* const charge = dynamic_cast<CTripleChargeAttack*>(m_attack)) charge->was_stopped();
}

void CAIAttackComponent::declare(Declare<CAIAttackComponent>& d) {
    d.field<&CAIAttackComponent::m_fail_shield_energy>("m_fFailAttackShieldEnergyConsumed", 0.0f);
}

bool CAIAttackComponent::is_held() const {
    const auto* const moves = dynamic_cast<const CEnemyMovement*>(entity->way(Way::kEnemyMovement));
    return moves && moves->in_air && moves->its && moves->its->along_ground;   // FIX (A): the original reads settings through null
}

// Left out: that its AI has it wait for the next one's turn (0x00255EA8). Its AI hears of one without an action too, which doesn't begin.
bool CAIAttackComponent::begin(float seconds, CAttack* attack, uint32_t flags, const StringId& action, int32_t frame) {
    if (!attack || !may_begin(*attack, flags)) return false;
    const StringId plays = action.empty() ? attack->action(*entity) : action;
    if (!plays.empty()) {
        if (!start_attack(seconds, plays, flags, false, frame)) return false;
        m_attack = attack;
        m_attack_hurt = false;
        attack->begins();
    }
    if (CAIComponent* const ai = ai_of(*entity)) ai->attack_begun(*attack);
    return true;
}

bool CAIAttackComponent::may_begin(CAttack& attack, uint32_t flags) const {
    return !is_held() && may_start(attack.action(*entity), flags);
}

void CAIAttackComponent::end_attack() {
    CAIComponent* const ai = ai_of(*entity);
    const CAttack* const attack = m_attack;
    if (ai && m_attack) {
        ai->remember(*m_attack);
        ai->m1A4 = m_attack->pause_after(*entity, ai->m_preset);
    }
    CAttackComponent::end_attack();
    if (!m_keeps && ai) ai->attack_ended(attack);
}

// The original asks for the ground under her too, and makes nothing of the answer.
void CAIAttackComponent::countered(CEntity& by, const Grab* kind) {
    static const StringId kAbility("ABILITY"), kJoint("DC_Grab");
    constexpr float kHardly = 0.001f, kShare = 0.9f;
    constexpr uint32_t kWalls = 3;
    const ActionCall::Span* const says = action_tag(*entity, "Attack Fail Action");
    if (!says || !says->arguments) return;
    mD8 = m_fail_seconds;
    String action;
    if (!says->arguments->get(name_hash(kind ? "SyncBlockAction" : "SyncBlockNoGrabAction"), &action) || !action.length() || !start_action(*entity, action.c_str())) return;
    if (const auto* const melee = dynamic_cast<const CAbilityComponent*>(by.part(kAbility))) m_countered_by = melee->m_blow;

    const Vector3 from = entity->place.place();
    Vector3 to = from, angles = entity->place.angles();
    const Matrix as_it_is = turn_by(angles);
    const Vector3 looks = msr::turned(as_it_is, {0, 0, 1});
    if (kind) {
        angles = {0, looks.x < 0 ? -std::numbers::pi_v<float> / 2 : std::numbers::pi_v<float> / 2, 0};
        const CAnimationComponent* const its = kind->m_level_with ? animation_of(*entity) : nullptr;
        if (Matrix joint; its && its->joint_in(0, its->find_for_joint(StringId(action.c_str()), kJoint), kJoint, &joint, false))
            to.y = canonical(from.y + canonical(by.place.place().y - canonical(joint.rows[1][3] + from.y)));
    } else if (const float ahead = canonical(canonical(looks.x * looks.x) + canonical(looks.y * looks.y)); plane::whole(ahead) > 0x34000000) {   // 1.2e-7
        const Vector3 up = msr::turned(as_it_is, {0, 1, 0});
        if (const float high = canonical(canonical(up.x * up.x) + canonical(up.y * up.y)); high != 0) {
            const float one = canonical(1.0f / canonical(std::sqrt(ahead))), other = canonical(1.0f / canonical(std::sqrt(high)));
            const Vector2 z{canonical(looks.x * one), canonical(looks.y * one)}, y{canonical(up.x * other), canonical(up.y * other)};
            Matrix flat = scale_matrix(1, 1, 1);
            flat.rows[0][0] = 0, flat.rows[1][0] = 0, flat.rows[2][0] = canonical(canonical(y.x * z.y) - canonical(y.y * z.x));
            flat.rows[0][1] = y.x, flat.rows[1][1] = y.y, flat.rows[2][1] = 0;
            flat.rows[0][2] = z.x, flat.rows[1][2] = z.y, flat.rows[2][2] = 0;
            angles = angles_of(flat, angles.z);
        }
    }
    const auto is_off = [kHardly](float is, float was) { return canonical(was - kHardly) > is || canonical(was + kHardly) < is; };
    auto* const moves = dynamic_cast<CCharacterMovement*>(entity->way(Way::kMovement));
    Collider* const its = moves ? moves->collider() : nullptr;
    if ((is_off(to.x, from.x) || is_off(to.y, from.y) || is_off(to.z, from.z)) && g_level_shapes && its && its->m_shape) {
        const Vector2 way{canonical(to.x - from.x), canonical(to.y - from.y)};
        SoonestTouch first;
        if (g_level_shapes->m_space.test_way(kWalls, *its->m_shape, place_and_scale(from, {1, 1, 1}), way, &first)) {
            const float share = first.m_touch.m_contact.m_share;
            to = {canonical(from.x + canonical(canonical(way.x * share) * kShare)), canonical(from.y + canonical(canonical(way.y * share) * kShare)), from.z};
        }
    }
    entity->put_at(to);
    entity->place.take_angles(angles);
    entity->was_turned = true;
}

void CAIAttackComponent::begins() {
    CAttackComponent::begins();
    m_bump = nullptr;
}

void CAIAttackComponent::ends() {
    CAttackComponent::ends();
    CAttack* const its = m_attack;
    if (!its) return;
    m_attack = nullptr;
    m_attack_hurt = false;
    its->ends();
}

HitResult CAIAttackComponent::hurt(CEntity& who, Hit& hit, Collider* theirs) {
    const HitResult result = CAttackComponent::hurt(who, hit, theirs);
    if (result != HitResult::kHurt && (result != kNotNow || hit.m_without_reaction)) return result;
    m_attack_hurt = true;
    if (m_attack) m_attack->has_hurt(*entity, who, hit);
    if (CAIComponent* const ai = ai_of(*entity)) ai->has_hurt(who, hit);
    return result;
}

HitResult CAIAttackComponent::touched(CEntity& who, const Touch& touch, Collider* theirs, bool whatever) {
    if (target_of(*entity) == &who)
        if (CAIComponent* const ai = ai_of(*entity)) ai->m8C0 = true;
    m_touched = true;
    return CAttackComponent::touched(who, touch, theirs, whatever);
}

void CAIAttackComponent::met(const Touch& touch) {
    m_met = true;
    if (m_attack) m_attack->met(*entity, touch);
}

void CAIAttackComponent::met_wall(const Touch& touch) {
    if (touch.m_collider) m_met_wall = true;
}

void CAIAttackComponent::happened(int16_t kind) {
    if (!m_attack) return;
    if (kind == 142) m_attack->event_142();
    if (kind == 148) m_attack->event_148();
}

int32_t CAIAttackComponent::call(FunctionCall& given) {
    static const StringId kFail("SetAttackFailParams");
    if (given.function != kFail) return CAttackComponent::call(given);
    char text[MemoryStream::kText + 1];
    for (String* const each : {&m_fail_action, &m_fail_action_no_grab}) {
        text[0] = 0;
        if (given.arguments.has_more()) given.arguments.read_text(text);
        *each = String(text);
    }
    m_fail_seconds = 0;
    if (given.arguments.has_more()) given.arguments.read(&m_fail_seconds, sizeof m_fail_seconds);
    return 1;
}

// What stops it in an action with that tag has it play another. Left out: what it does to who it bumps into, and with its AI stopped (docs/attacks.md).
void CAIAttackComponent::look_for_bump() {
    static const uint32_t kOverride = name_hash("On Success (Wall Override)"), kAction = name_hash("On Success"), kFrame = name_hash("On Success Frame");
    if (!entity->way(Way::kAnimation) || !entity->way(Way::kFaction)) return;
    const ActionCall::Span* const now = action_tag(*entity, "Damage On Bump");
    if (now != m_bump) {
        if (now) m_bumped = String("NONE");
        m_bump = now;
    }
    if (!m_bump || !m_bump->arguments || !m_met_wall) return;
    NamedValues& says = *m_bump->arguments;
    int32_t frame = -1;
    says.get(kFrame, &frame);
    for (const uint32_t which : {kOverride, kAction}) {
        String action;
        if (!says.get(which, &action) || !action.length()) continue;
        start_action(*entity, action.c_str(), 1, frame);
        m_bumped = String("WALL");
        return;
    }
}

void CAIAttackComponent::step(float delta) {
    CAttackComponent::step(delta);
    for (float* const left : {&mD8, &mDC})
        if (*left > 0) *left = canonical(*left - delta);
    look_for_bump();
    if (m_attack && ((entity->way(Way::kAnimation) && !action_has(*entity, "Attack")) || is_held())) end_attack();
    if (m_attack) m_attack->step(delta);
    m_met = m_met_wall = m_touched = false;
}

}  // namespace msr::game
