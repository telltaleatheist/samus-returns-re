#include "game/graphics/item_pools.h"

#include <algorithm>

#include "game/graphics/scene_steps.h"

namespace msr::game {

LargeItemPool* g_large_items = nullptr;
SmallItemPool* g_small_items = nullptr;

ItemBounds::~ItemBounds() = default;
SmallItemPool::~SmallItemPool() = default;

LargeItemPool::LargeItemPool() : m_seen(new PoolItem*[kRoom]) {}
LargeItemPool::~LargeItemPool() { delete[] m_seen; }

void LargeItemPool::reset() {
    m_taken = m_seen_count = m_used_count = 0;
    for (uint32_t i = 0; i < kRoom; ++i)
        m_free[i] = &m_items[i];
}

void LargeItemPool::end_layer() {
    if (!m_held)
        m_seen_count = 0;
}

void SmallItemPool::reset() {
    m_taken = m_seen_count = m_used_count = 0;
    for (uint32_t i = 0; i < kRoom; ++i)
        m_free[i] = &m_items[i];
}

void SmallItemPool::end_layer() {
    if (m_held)
        return;
    m_seen_count = 0;
    std::fill_n(m_seen_owners, m_seen_owner_count, nullptr);
    m_seen_owner_count = 0;
}

void SmallItemPool::find_seen(const CameraView* view) {
    if (m_held)
        return;
    end_layer();
    if (!m_on)
        return;
    for (uint32_t i = 0; i < m_used_count; ++i) {
        PoolItem* const item = m_used[i];
        if (!sphere_is_seen(item->m_bounds.m_center, item->m_bounds.m_radius, view))
            continue;
        m_seen[m_seen_count++] = item;
        void** const end = m_seen_owners + m_seen_owner_count;
        if (item->m_owner && m_seen_owner_count < 99 && std::find(m_seen_owners, end, item->m_owner) == end)
            m_seen_owners[m_seen_owner_count++] = item->m_owner;
    }
    for (uint32_t i = 0; i < m_seen_owner_count; ++i)
        owner_is_seen(m_seen_owners[i]);
}

}  // namespace msr::game
