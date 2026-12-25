#include "game/menus/binding.h"

#include <cmath>

#include "crt/arm_float.h"

namespace msr::game {

using crt::canonical;

Binding::~Binding() {
    delete m_source;
    delete m_target;
}

bool Binding::step(float seconds) {
    if (!m_on || !(m_period >= 0)) return false;
    m_waited = canonical(m_waited + seconds);
    if (!(m_waited > m_period)) return false;
    const bool handed_on = hand_on();
    m_waited = canonical(std::fmod(m_waited, m_period));   // 0x001ED788
    return handed_on;
}

bool Binding::hand_on() {
    const bool there_is_one = m_source->read();
    if (there_is_one) m_target->write(m_source->m_value);
    return there_is_one;
}

void BindingList::step(float seconds) {
    for (const BindingNode* node = m_first; node; node = node->m_next) node->m_binding->step(seconds);
}

void BindingList::hand_on(const String& name) {
    for (const BindingNode* node = m_first; node; node = node->m_next)
        if (node->m_binding->m_name == name.c_str()) {
            node->m_binding->hand_on();
            return;
        }
}

void BindingList::remove(const String& name) {
    BindingNode* before = nullptr;
    for (BindingNode* node = m_first; node; before = node, node = node->m_next) {
        if (!(node->m_binding->m_name == name.c_str())) continue;
        Binding* const binding = node->m_binding;
        (before ? before->m_next : m_first) = node->m_next;
        if (node == m_last) m_last = before;
        --m_count;
        delete node;
        delete binding;
        return;
    }
}

void BindingList::clear() {
    for (const BindingNode* node = m_first; node; node = node->m_next) delete node->m_binding;
    while (BindingNode* const node = m_first) {
        m_first = node->m_next;
        delete node;
    }
    m_count = 0;
    m_last = nullptr;
}

}  // namespace msr::game
