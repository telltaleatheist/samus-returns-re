#include "game/collision/space.h"

#include <algorithm>

#include "game/collision/collider.h"

namespace msr::game {
namespace {

void take_out(List<Collider*>& colliders, const Collider& collider) {
    for (Collider*& at : colliders) {
        if (at != &collider) continue;
        at = colliders[colliders.size() - 1];
        colliders.resize(colliders.size() - 1);
        return;
    }
}

}  // namespace

void Space::add_group(const StringId& name, uint32_t layers) {
    ColliderGroup group;
    group.m_name = name;
    group.m_layers = layers;
    m_groups.append(group);
}

void Space::add(Collider& collider) {
    m_colliders.push_back(&collider);
    collider.m_space = this;
    if (!collider.m_in_tree) {
        collider.m_number = 0;
        for (ColliderGroup& group : m_groups)
            if (group.m_layers & collider.m_layers) group.m_colliders.append(&collider);
        return;
    }
    collider.m_number = m_in_tree.size();
    m_in_tree.append(&collider);
    m_tree_is_old = true;
    if (m_sorts_at_once) sort();
}

void Space::remove(Collider& collider) {
    const auto at = std::find(m_colliders.begin(), m_colliders.end(), &collider);
    if (at == m_colliders.end()) return;                       // FIX (A): the original reads through null
    m_colliders.erase(at);
    if (!collider.m_in_tree) {
        for (ColliderGroup& group : m_groups)
            if (group.m_layers & collider.m_layers) take_out(group.m_colliders, collider);
    } else {
        if (collider.m_number < m_in_tree.size()) m_in_tree[collider.m_number] = nullptr;   // FIX (A): one that was added twice is nowhere by now
        m_tree_is_old = true;
        if (m_sorts_at_once) sort();
    }
    collider.m_space = nullptr;
    collider.m_number = Collider::kNowhere;
}

bool Space::has(const Collider& collider) const { return std::find(m_colliders.begin(), m_colliders.end(), &collider) != m_colliders.end(); }

void Space::change_layers(Collider& collider, uint32_t from, uint32_t to) {
    for (ColliderGroup& group : m_groups) {
        const bool was = group.m_layers & from, is = group.m_layers & to;
        if (is && !was) group.m_colliders.append(&collider);
        if (was && !is) take_out(group.m_colliders, collider);
    }
}

void Space::sort() {
    if (!m_tree_is_old) return;
    m_tree_layers = 0;
    m_in_tree.clear();
    const uint32_t count = static_cast<uint32_t>(m_colliders.size());
    m_in_tree.reserve(count);
    List<const Bounds2*> boxes(count);
    for (Collider* collider : m_colliders) {
        if (!collider->m_in_tree) continue;
        collider->m_number = m_in_tree.size();
        collider->m_space = this;
        m_in_tree.append(collider);
        if (collider->m_bounds_are_old) collider->find_bounds();
        boxes.append(&collider->m_bounds);
        m_tree_layers |= collider->m_layers;
    }
    build_tree(boxes, m_tree);
    m_tree_is_old = false;
}

}  // namespace msr::game
