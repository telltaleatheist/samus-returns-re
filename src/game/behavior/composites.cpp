#include "game/behavior/composites.h"

#include <algorithm>

#include "game/behavior/behavior_tree.h"
#include "game/behavior/status_names.h"
#include "game/reflection/declare.h"

namespace msr::game {

using enum BehaviorStatus;

constinit CClass CComposite::s_class = an_abstract_class<CComposite, CBehavior>("CComposite");
constinit CClass CParallel::s_class = a_class<CParallel, CComposite>("CParallel");
constinit CClass CSelector::s_class = a_class<CSelector, CComposite>("CSelector");
constinit CClass CSequence::s_class = a_class<CSequence, CComposite>("CSequence");
constinit CClass CDecorator::s_class = an_abstract_class<CDecorator, CBehavior>("CDecorator");
constinit CClass CRepeat::s_class = a_class<CRepeat, CDecorator>("CRepeat");
constinit CClass CRepeatIfFailed::s_class = a_class<CRepeatIfFailed, CDecorator>("CRepeatIfFailed");
constinit CClass CRepeatIfSuccess::s_class = a_class<CRepeatIfSuccess, CDecorator>("CRepeatIfSuccess");
constinit CClass CSuppressDecorator::s_class = a_class<CSuppressDecorator, CDecorator>("CSuppressDecorator");

void CComposite::declare(Declare<CComposite>&) {}
void CParallel::declare(Declare<CParallel>&) {}
void CSelector::declare(Declare<CSelector>&) {}
void CSequence::declare(Declare<CSequence>&) {}
void CDecorator::declare(Declare<CDecorator>&) {}
void CRepeat::declare(Declare<CRepeat>& d) { d.field<&CRepeat::m_waits>("m_bWait", false); }
void CRepeatIfFailed::declare(Declare<CRepeatIfFailed>& d) { d.field<&CRepeatIfFailed::m_waits>("m_bWait", false); }
void CRepeatIfSuccess::declare(Declare<CRepeatIfSuccess>& d) { d.field<&CRepeatIfSuccess::m_waits>("m_bWait", false); }
void CSuppressDecorator::declare(Declare<CSuppressDecorator>& d) { d.choice<&CSuppressDecorator::m_status, kStatusChoices>("m_eReturnStatus", "Success"); }

CComposite::~CComposite() {
    for (CBehavior* const child : m_children) delete child;
}

void CComposite::add(std::unique_ptr<CBehavior> child) {
    child->m_parent = ObjectRef(this);
    m_children.append(child.release());
}

void CComposite::belong_to(CEntity* creature) {
    m_entity = creature;
    for (CBehavior* const child : m_children) child->belong_to(creature);
}

void CComposite::copy_to(CBehavior& copy, CBehaviorTree& tree) const {
    copy.m_tree = &tree;
    for (const CBehavior* const child : m_children) copy.add(copy_of(*child, tree));
}

bool CParallel::drop(CBehavior& child) {
    const auto its = std::ranges::find(m_active, &child);
    if (its == m_active.end()) return false;
    m_active.erase(its);
    return true;
}

bool CParallel::abort_active() {
    for (auto each = m_active.begin(); each != m_active.end();) {
        if (m_tree->abort(*each)) each = m_active.erase(each);
        else ++m_waits_for, ++each;
    }
    return m_active.empty();
}

void CParallel::child_ended(CBehavior& child, BehaviorStatus how) {
    if (!drop(child) || (how != kSuccess && how != kFailed)) return;
    const int32_t count = ++(how == kSuccess ? m_succeeded : m_failed);
    if (how == kSuccess ? m_all_must_succeed : m_all_must_fail) {
        if (count < static_cast<int32_t>(m_children.size())) return;
    } else if (!abort_active()) {
        m_then = how;
        return;
    }
    m_tree->go_on(*this, how);
}

void CParallel::child_aborted(CBehavior& child) {
    if (!drop(child)) return;
    if (m_waits_for) {
        if (--m_waits_for == 0) m_tree->go_on(*this, m_then);
    } else if (m_active.empty()) {
        m_tree->go_on(*this, kAborting);
    } else if (abort_active()) {
        m_tree->go_on(*this, kAborted);
    } else {
        m_then = kAborted;
    }
}

void CParallel::begin() {
    m_then = kInvalid;
    m_succeeded = m_failed = m_waits_for = 0;
    m_active.clear();
}

BehaviorStatus CParallel::run(float) {
    if (m_succeeded || m_failed || m_waits_for || !m_active.empty()) return kSuccess;
    for (uint32_t i = m_children.size(); i-- > 0;)   // from the last on, so that the first is the next to step
        if (m_tree->begin(m_children[i])) m_active.push_back(m_children[i]);
    return m_active.empty() ? kFailed : kSuspended;
}

BehaviorStatus CParallel::abort() {
    if (m_active.empty()) return kAborted;
    if (m_waits_for) {
        m_then = kAborting;
        return kSuspended;
    }
    if (abort_active()) return kAborted;
    m_then = kAborted;
    return kSuspended;
}

void CSelector::child_ended(CBehavior&, BehaviorStatus how) {
    m_last = how;
    m_tree->go_on(*this, kRunning);
}

void CSelector::child_aborted(CBehavior&) {
    m_last = kAborted;
    m_tree->go_on(*this, kAborting);
}

void CSelector::begin() {
    m_at = -1;
    m_last = kFailed;
}

BehaviorStatus CSelector::run(float) {
    if (m_last == kSuccess) return kSuccess;
    if (m_last != kFailed || ++m_at < 0 || m_at >= static_cast<int32_t>(m_children.size())) return kFailed;
    m_tree->begin(m_children[m_at]);
    m_last = kRunning;
    return kSuspended;
}

BehaviorStatus CSelector::abort() {
    if (m_last == kAborted || m_at < 0 || m_at >= static_cast<int32_t>(m_children.size()) || m_tree->abort(m_children[m_at])) return kAborted;
    m_last = kAborting;
    return kSuspended;
}

void CSequence::child_ended(CBehavior&, BehaviorStatus how) {
    m_last = how;
    m_tree->go_on(*this, kRunning);
}

void CSequence::child_aborted(CBehavior&) {
    m_last = kAborted;
    m_tree->go_on(*this, kAborting);
}

void CSequence::begin() {
    m_at = -1;
    m_last = kSuccess;
}

BehaviorStatus CSequence::run(float) {
    if (m_last != kSuccess) return kFailed;
    if (++m_at < 0 || m_at >= static_cast<int32_t>(m_children.size())) return kSuccess;
    m_tree->begin(m_children[m_at]);
    m_last = kRunning;
    return kSuspended;
}

BehaviorStatus CSequence::abort() {
    if (m_last == kAborted || m_at < 0 || m_at >= static_cast<int32_t>(m_children.size()) || m_tree->abort(m_children[m_at])) return kAborted;
    return kSuspended;
}

void CDecorator::add(std::unique_ptr<CBehavior> child) {
    if (!child) return;
    child->m_parent = ObjectRef(this);
    delete m_child;
    m_child = child.release();
}

// FIX (A), here and in the next: one without a child, where the original reads through null.
void CDecorator::belong_to(CEntity* creature) {
    m_entity = creature;
    if (m_child) m_child->belong_to(creature);
}

void CDecorator::copy_to(CBehavior& copy, CBehaviorTree& tree) const {
    copy.m_tree = &tree;
    if (m_child) copy.add(copy_of(*m_child, tree));
}

void CRepeat::child_ended(CBehavior&, BehaviorStatus) {
    m_begun = true;
    m_child_runs = false;
    m_tree->go_on(*this, kRunning);
}

void CRepeat::child_aborted(CBehavior&) {
    m_child_runs = false;
    m_tree->go_on(*this, kAborting);
}

BehaviorStatus CRepeat::run(float) {
    if (m_begun && m_waits) {
        m_begun = false;
        return kRunning;
    }
    if (!m_child) return kFailed;
    m_tree->begin(m_child);
    m_begun = m_child_runs = true;
    return kSuspended;
}

BehaviorStatus CRepeat::abort() { return !m_child_runs || m_tree->abort(m_child) ? kAborted : kSuspended; }

// As it ends with its child, m_child_runs stays set: a quirk without an effect, as it begins anew before it runs again.
void CRepeatIfFailed::child_ended(CBehavior&, BehaviorStatus how) {
    if (how == kFailed) {
        m_begun = true;
        m_child_runs = false;
        how = kRunning;
    }
    m_tree->go_on(*this, how);
}

void CRepeatIfFailed::child_aborted(CBehavior&) {
    m_child_runs = false;
    m_tree->go_on(*this, kAborting);
}

BehaviorStatus CRepeatIfFailed::run(float) {
    if (m_begun && m_waits) {
        m_begun = false;
        return kRunning;
    }
    if (!m_child) return kFailed;
    m_tree->begin(m_child);
    m_begun = m_child_runs = true;
    return kSuspended;
}

BehaviorStatus CRepeatIfFailed::abort() { return !m_child_runs || m_tree->abort(m_child) ? kAborted : kSuspended; }

void CRepeatIfSuccess::child_ended(CBehavior&, BehaviorStatus how) {
    if (how == kSuccess) {
        m_begun = true;
        m_child_runs = false;
        how = kRunning;
    }
    m_tree->go_on(*this, how);
}

void CRepeatIfSuccess::child_aborted(CBehavior&) {
    m_child_runs = false;
    m_tree->go_on(*this, kAborting);
}

BehaviorStatus CRepeatIfSuccess::run(float) {
    if (m_begun && m_waits) {
        m_begun = false;
        return kRunning;
    }
    if (!m_child) return kFailed;
    m_tree->begin(m_child);
    m_begun = m_child_runs = true;
    return kSuspended;
}

BehaviorStatus CRepeatIfSuccess::abort() { return !m_child_runs || m_tree->abort(m_child) ? kAborted : kSuspended; }

void CSuppressDecorator::child_ended(CBehavior&, BehaviorStatus) { m_tree->go_on(*this, m_status); }

void CSuppressDecorator::child_aborted(CBehavior&) {
    m_child_runs = false;
    m_tree->go_on(*this, kAborting);
}

BehaviorStatus CSuppressDecorator::run(float) {
    if (!m_child) return kFailed;
    m_tree->begin(m_child);
    m_child_runs = true;
    return kSuspended;
}

BehaviorStatus CSuppressDecorator::abort() { return !m_child_runs || m_tree->abort(m_child) ? kAborted : kSuspended; }

}  // namespace msr::game
