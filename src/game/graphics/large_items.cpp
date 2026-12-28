// A level's scenery that stands in many places: the large pool's part. docs/scene.md, "The pools".
#include <cmath>
#include <utility>

#include "crt/arm_float.h"
#include "game/engine/game_clock.h"
#include "game/graphics/beside_view.h"
#include "game/graphics/drawer.h"
#include "game/graphics/item_pools.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/scene_steps.h"

namespace msr::game {

using crt::canonical;

namespace {

// The original compares where the models are in memory, which goes by when they were made: the last one comes first.
uint32_t key_of(const PoolItem* item) { return static_cast<const DrawnModel*>(item->m_owner)->m_made_as; }

// Those of one model together. Which of them comes first is as in the original, and shows in what is see-through. @ 0x001D60A0
void put_together(int32_t first, int32_t last, PoolItem** items) {
    while (first < last) {
        const int32_t apart = last - first;
        if (apart < 5) {   // @ 0x00764328
            for (int32_t round = 0; round < apart; ++round)
                for (int32_t i = first; i < last - round; ++i)
                    if (key_of(items[i]) < key_of(items[i + 1])) std::swap(items[i], items[i + 1]);
            return;
        }
        const uint32_t middle = key_of(items[(first + last) / 2]);
        int32_t up = first, down = last;
        do {
            while (key_of(items[up]) > middle) ++up;
            while (key_of(items[down]) < middle) --down;
            if (up <= down) std::swap(items[up++], items[down--]);
        } while (up <= down);
        put_together(first, down, items);
        first = up;
    }
}

float largest_scale(const Matrix& place) {
    const Vector3 scale = scale_of(place);
    float largest = scale.x;
    if (largest < scale.y) largest = scale.y;
    if (largest < scale.z) largest = scale.z;
    return largest;
}

}  // namespace

PoolItem* LargeItemPool::take(DrawnModel& owner, const Matrix& place, bool on) {
    if (m_held || m_taken >= kRoom || !owner.model()) return nullptr;   // FIX (A): for a model that isn't there, the original reads through null
    PoolItem* const item = m_free[m_taken];
    item->m_index = int32_t(m_taken++);
    item->m_used_index = -1;
    item->m_owner = &owner;
    item->m_place = place;
    PointBox box;
    for (const ObjectNode& node : owner.model()->m_nodes) {
        if (!node.m_mesh) continue;   // FIX (A): the original reads through null
        for (const Vector3& corner : node.m_mesh->m_corners) box.take(corner);
    }
    const float wide = box.x.size(), high = box.y.size(), deep = box.z.size();
    const float largest = largest_scale(place);
    Bounds& bounds = item->m_bounds;
    bounds.set_radius(canonical(std::sqrt(wide * wide + high * high + deep * deep) * 0.5f));
    bounds.set_center(placed(place, box.middle()));
    bounds.set_radius(canonical(bounds.m_radius * largest));
    turn(*item, on);
    return item;
}

// The middle is then the place itself, and the size goes by what it had before.
void LargeItemPool::move(PoolItem& item, const Matrix& place) {
    item.m_place = place;
    item.m_bounds.set_center({place.rows[0][3], place.rows[1][3], place.rows[2][3]});
    item.m_bounds.scale(largest_scale(place));
}

void LargeItemPool::turn(PoolItem& item, bool on) {
    int32_t& index = item.m_used_index;
    if (on == (index >= 0)) return;
    if (on) {
        index = int32_t(m_used_count);
        m_used[m_used_count++] = &item;
        return;
    }
    PoolItem* const last = m_used[--m_used_count];
    m_used[index] = last;
    last->m_used_index = index;
    m_used[m_used_count] = &item;
    index = -1;
}

void LargeItemPool::give_back(PoolItem& item) {
    if (m_held || m_taken == 0) return;
    turn(item, false);
    PoolItem* const last = m_free[--m_taken];
    m_free[item.m_index] = last;
    last->m_index = item.m_index;
    m_free[m_taken] = &item;
}

// FIX (A): the original passes over the one that takes the place of each it gives back, and leaves that one's m_index as it was.
void LargeItemPool::give_back_all(const DrawnModel& owner) {
    for (uint32_t i = m_taken; i > 0; --i)
        if (m_free[i - 1]->m_owner == &owner) give_back(*m_free[i - 1]);
}

void LargeItemPool::find_seen(const CameraView& view) {
    if (m_held) return;
    m_seen_count = m_seen_owner_count = m_beside_count = 0;
    if (!m_on) return;
    for (uint32_t i = 0; i < m_used_count; ++i) {
        PoolItem* const item = m_used[i];
        if (!item->m_bounds.m_has_none && !is_seen(item->m_bounds, view, false)) continue;
        DrawnModel& owner = *static_cast<DrawnModel*>(item->m_owner);
        if (owner.moves() && std::exchange(owner.m_seen_in_step, g_step_count) != g_step_count && m_seen_owner_count < 20) m_seen_owners[m_seen_owner_count++] = &owner;
        m_seen[m_seen_count++] = item;
    }
    const float seconds = canonical(g_clock->m_delta * g_drawer->m_speed);
    for (uint32_t i = 0; i < m_seen_owner_count; ++i) static_cast<DrawnModel*>(m_seen_owners[i])->step_at_once(seconds, true);
    put_together(0, int32_t(m_seen_count) - 1, m_seen);
    if (g_points_beside == 0) return;
    PoolItem** const beside = m_seen + m_seen_count;
    for (uint32_t i = 0; i < m_used_count; ++i) {
        const PoolItem& item = *m_used[i];
        if (!item.m_bounds.m_has_none && !would_be_seen(item.m_bounds, view) && is_seen_beside(item.m_bounds, view)) beside[m_beside_count++] = m_used[i];
    }
    put_together(0, int32_t(m_beside_count) - 1, beside);
}

void find_seen_large_items(const CameraView* view) { g_large_items->find_seen(*view); }

PoolItem* add_large_item(SceneLayer& layer, DrawnModel& owner, const Matrix& place, bool on) {
    PoolItem* const item = owner.m_in_pool ? g_large_items->take(owner, place, on) : nullptr;
    if (item) ++layer.m_second_items;
    return item;
}

void drop_large_item(SceneLayer& layer, PoolItem& item) {
    g_large_items->give_back(item);
    --layer.m_second_items;
}

}  // namespace msr::game
