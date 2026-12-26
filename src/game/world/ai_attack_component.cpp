#include "game/world/ai_attack_component.h"

#include "crt/arm_float.h"
#include "game/base/named_values.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/enemy_movement_settings.h"
#include "game/world/entity.h"

namespace msr::game {

using crt::canonical;

constinit CClass CAttack::s_class = a_class<CAttack, CTypedObject>("CAttack");
constinit CClass CAIAttackComponent::s_class = a_class<CAIAttackComponent, CAttackComponent>("CAIAttackComponent");

namespace {

constexpr HitResult kNotNow = HitResult(5);          // it counts as a hit all the same, unless that was to be without a reaction

CAIComponent* ai_of(const CEntity& entity) { return dynamic_cast<CAIComponent*>(entity.way(Way::kAI)); }

}  // namespace

void CAIAttackComponent::declare(Declare<CAIAttackComponent>& d) {
    d.field<&CAIAttackComponent::m_fail_shield_energy>("m_fFailAttackShieldEnergyConsumed", 0.0f);
}

bool CAIAttackComponent::is_held() const {
    const auto* const moves = dynamic_cast<const CEnemyMovement*>(entity->way(Way::kEnemyMovement));
    return moves && moves->in_air && moves->its && moves->its->along_ground;   // FIX (A): the original reads settings through null
}

// Left out: that its AI has it wait for the next one's turn (0x00255EA8).
bool CAIAttackComponent::begin(float seconds, CAttack* attack, uint32_t flags, const StringId& action, int32_t frame) {
    if (!attack || !may_begin(*attack, flags)) return false;
    const StringId plays = action.empty() ? attack->action(*entity) : action;
    if (plays.empty()) return true;
    if (!start_attack(seconds, plays, flags, false, frame)) return false;
    m_attack = attack;
    m_attack_hurt = false;
    attack->begins();
    return true;
}

bool CAIAttackComponent::may_begin(CAttack& attack, uint32_t flags) const {
    return !is_held() && may_start(attack.action(*entity), flags);
}

// Left out: that its AI remembers the last ten (0x0025794C), which its choice looks at.
void CAIAttackComponent::end_attack() {
    CAIComponent* const ai = ai_of(*entity);
    if (ai && m_attack) ai->m1A4 = m_attack->pause_after(*entity, ai->m_preset);
    CAttackComponent::end_attack();
    if (!m_keeps && ai) ai->attack_ended();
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
    if (CAIComponent* const ai = ai_of(*entity)) ai->has_hurt();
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
