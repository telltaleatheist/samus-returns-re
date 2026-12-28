#include "game/graphics/beside_view.h"

#include <algorithm>

#include "game/graphics/item_pools.h"
#include "game/graphics/material.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"

namespace msr::game {

namespace {

template <typename F>
void each_material(const DrawnModel& model, F f) {
    if (!model.model()) return;
    for (const ObjectNode& node : model.model()->m_nodes)
        if (node.m_material) f(*node.m_material);
}

}  // namespace

KeptBeside::KeptBeside(DrawnItem* const* items, uint32_t count, PoolItem* const* seen, uint32_t seen_count, uint32_t beside_count) {
    if (g_points_beside == 0) return;
    const auto note = [&](Material& its) {
        if (!its.m_kept_state && !its.m_kept_textures) m_early.push_back(&its);
    };
    const auto each_model = [&](bool beside, auto f) {
        for (uint32_t i = 0; i < count; ++i)
            if (items[i]->m_kind == kModelItem && items[i]->m_part && items[i]->m_beside == beside) each_material(*reinterpret_cast<const DrawnModel*>(items[i]->m_holder), f);
    };
    each_model(true, note);
    for (uint32_t i = 0; i < beside_count; ++i) each_material(*static_cast<const DrawnModel*>(seen[seen_count + i]->m_owner), note);
    if (m_early.empty()) return;
    std::ranges::sort(m_early);
    m_early.erase(std::unique(m_early.begin(), m_early.end()), m_early.end());
    const auto drop = [&](Material& its) {
        if (const auto at = std::ranges::lower_bound(m_early, &its); at != m_early.end() && *at == &its) m_early.erase(at);
    };
    each_model(false, drop);
    for (uint32_t i = 0; i < seen_count; ++i) each_material(*static_cast<const DrawnModel*>(seen[i]->m_owner), drop);
}

KeptBeside::~KeptBeside() {
    for (Material* const each : m_early) each->forget_kept();
}

}  // namespace msr::game
