#include "game/behavior/value_behaviors.h"

#include "crt/arm_float.h"
#include "game/behavior/node_values.h"
#include "game/reflection/declare.h"

namespace msr::game {

using crt::canonical;

constinit CClass CStringEqualsCondition::s_class = a_class<CStringEqualsCondition, CBaseCondition>("CStringEqualsCondition");
constinit CClass CFloatCondition::s_class = a_class<CFloatCondition, CBaseCondition>("CFloatCondition");
constinit CClass CBoolCondition::s_class = a_class<CBoolCondition, CBaseCondition>("CBoolCondition");
constinit CClass CMultiplyBlackboardValueAction::s_class = a_class<CMultiplyBlackboardValueAction, CBaseAction>("CMultiplyBlackboardValueAction");
constinit CClass CTimeBetweenImpactsGreaterThan::s_class = a_class<CTimeBetweenImpactsGreaterThan, CBaseCondition>("CTimeBetweenImpactsGreaterThan");

namespace {
using Compare = CFloatCondition::Compare;
constexpr Choices<Compare>::Choice kCompareNames[] = {
    {"<", Compare::kLess}, {"<=", Compare::kLessOrEqual}, {"==", Compare::kEqual}, {">=", Compare::kGreaterOrEqual}, {">", Compare::kGreater},
};
constexpr Choices<Compare> kCompare{kCompareNames, Compare::kNone};
}  // namespace

void CStringEqualsCondition::declare(Declare<CStringEqualsCondition>& d) {
    d.field<&CStringEqualsCondition::m_text>("m_sRawValue", "");
    d.field<&CStringEqualsCondition::m_value>("m_sBlackboardValue", "");
}
void CFloatCondition::declare(Declare<CFloatCondition>& d) {
    d.field<&CFloatCondition::m_a>("m_fValueA", 0.0f);
    d.field<&CFloatCondition::m_a_name>("m_sValueA", "");
    d.field<&CFloatCondition::m_b>("m_fValueB", 0.0f);
    d.field<&CFloatCondition::m_b_name>("m_sValueB", "");
    d.choice<&CFloatCondition::m_compare, kCompare>("m_eCompareOperator", "<=");
}
void CBoolCondition::declare(Declare<CBoolCondition>& d) {
    d.field<&CBoolCondition::m_usual>("m_bValue", false);
    d.field<&CBoolCondition::m_value>("m_sValue", "");
}
void CMultiplyBlackboardValueAction::declare(Declare<CMultiplyBlackboardValueAction>& d) {
    d.field<&CMultiplyBlackboardValueAction::m_value>("m_sPropName", "");
    d.field<&CMultiplyBlackboardValueAction::m_by>("m_fMultiplier", -1.0f);
}
void CTimeBetweenImpactsGreaterThan::declare(Declare<CTimeBetweenImpactsGreaterThan>& d) {
    d.field<&CTimeBetweenImpactsGreaterThan::m_seconds>("m_fTime", 1.0f);
    d.field<&CTimeBetweenImpactsGreaterThan::m_seconds_name>("m_sTime", "");
}

bool CStringEqualsCondition::holds() const {
    if (m_value.empty()) return false;
    String its{""};
    find_text(m_entity, m_value, &its);
    return its == m_text.c_str();
}

bool CFloatCondition::holds() const {
    float a = m_a, b = m_b;
    find_number(m_entity, m_a_name, &a);
    find_number(m_entity, m_b_name, &b);
    const bool alike = canonical(a - 0.001f) <= b && canonical(a + 0.001f) >= b;
    switch (m_compare) {
        case Compare::kLess: return a < b;
        case Compare::kLessOrEqual: return a < b || alike;
        case Compare::kEqual: return alike;
        case Compare::kGreaterOrEqual: return a > b || alike;
        case Compare::kGreater: return a > b;
        default: return false;
    }
}

bool CBoolCondition::holds() const {
    bool its = m_usual;
    if (!m_value.empty()) find_flag(m_entity, m_value, &its);
    return its;
}

BehaviorStatus CMultiplyBlackboardValueAction::run(float) {
    float its = 0;
    if (!find_number(m_entity, m_value, &its)) return BehaviorStatus::kFailed;
    ai_of(m_entity)->m_values.set(CAIComponent::section(), m_value, canonical(m_by * its));
    return BehaviorStatus::kSuccess;
}

bool CTimeBetweenImpactsGreaterThan::holds() const {
    float seconds = m_seconds;
    if (!m_seconds_name.empty()) find_number(m_entity, m_seconds_name, &seconds);
    const CAIComponent* const ai = ai_of(m_entity);
    return ai && (ai->m_before_impact == -1.0f || seconds < ai->m_before_impact);
}

}  // namespace msr::game
