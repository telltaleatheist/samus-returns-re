// An Alpha's arena of several layers. docs/alpha.md, "Arenas of several layers".
#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "game/collision/polygon_tests.h"
#include "game/collision/shape.h"
#include "game/engine/game_steps.h"
#include "game/world/alpha_ai.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/scenario.h"

namespace msr::game {

using crt::canonical;

namespace {
// FIX (A): the original writes past its room, and before it.
bool has_room(float layer) { return crt::to_s32(layer) >= 0 && crt::to_s32(layer) < int32_t(ArenaLayers::kRoom); }
void add(List<List<String>>& to, float layer, const char* name) { if (has_room(layer)) to[uint32_t(crt::to_s32(layer))].append(String(name)); }
}  // namespace

int32_t ArenaLayers::at(const Vector3& place, int32_t before) const {
    const auto is_in = [&](int32_t layer) {
        const Polygon* const its = m_shapes.begin()[layer];
        return its && its->m_closed && polygon_holds(*its, {place.x, place.y});   // FIX (A): the original reads through null for one that no script told
    };
    const int32_t count = int32_t(m_shapes.size());
    if (before >= 0 && before < count && is_in(before)) return before;
    for (int32_t layer = 0; layer < count; ++layer)
        if (layer != before && is_in(layer)) return layer;
    return -1;
}

void ArenaLayers::step(float delta, const CEntity& own, bool fights) {
    if (!any()) return;
    const CEntity* const her = target_of(own);
    m_hers = her ? at(her->place.place(), m_hers) : -1;
    m_own = at(own.place.place(), m_own);
    if (m_next == -1) {
        if (m_hers != -1 && fights) m_now = m_hers;
    } else {
        m_now = m_next;
        if (m_hers == m_next && m_own == m_next) m_next = -1;
    }
    m_here_for = m_own == m_now ? canonical(m_here_for + delta) : 0.0f;
}

bool ArenaLayers::may_attack() const {
    if (!any()) return true;
    return m_now == m_own && (m_own == -1 || m_hers == -1 || m_own == m_hers) && m_here_for > 1.0f;
}

const List<String>* ArenaLayers::of_now(const List<List<String>>& paths) const {
    static const List<String> kNone;
    if (!any() || m_now == -1) return nullptr;
    return uint32_t(m_now) < paths.size() ? &paths.begin()[m_now] : &kNone;
}

void CAlphaAIComponent::set_layer_shape(float layer, const char* name) {
    const ScenarioEntities* const of = entity->group ? entity->group : game_entities().m_scenario;
    const LevelShape* const found = of && has_room(layer) ? find(static_cast<const Scenario*>(of)->m_shapes, StringId(name)) : nullptr;
    const auto* const shape = found ? dynamic_cast<const PolygonsShape*>(found->shape.get()) : nullptr;
    if (shape && shape->m_polygons.size() == 1) m_layers.m_shapes[uint32_t(crt::to_s32(layer))] = shape->m_polygons.begin();
}

void CAlphaAIComponent::add_layer_path(float layer, const char* name) { add(m_layers.m_paths, layer, name); }
void CAlphaAIComponent::add_layer_mine_path(float layer, const char* name) { add(m_layers.m_mine_paths, layer, name); }
void CAlphaAIComponent::add_layer_idle_path(float layer, const char* name) { add(m_layers.m_idle_paths, layer, name); }

const List<String>& CAlphaAIComponent::paths_of_preset() const {
    const List<String>* const its = m_layers.of_now(m_layers.m_paths);
    return its ? *its : CBaseAlphaAIComponent::paths_of_preset();
}
const List<String>& CAlphaAIComponent::idle_paths() const {
    const List<String>* const its = m_layers.of_now(m_layers.m_idle_paths);
    return its ? *its : CBaseAlphaAIComponent::idle_paths();
}
const List<String>& CAlphaAIComponent::mine_paths() const {
    const List<String>* const its = m_layers.of_now(m_layers.m_mine_paths);
    return its ? *its : CBaseAlphaAIComponent::mine_paths();
}

void CAlphaAIComponent::preset_changed() {
    CBaseAlphaAIComponent::preset_changed();
    if (m_layers.any() && m_preset == 1 && (m_layers.m_now == 0 || m_layers.m_now == 1)) m_layers.m_next = 1 - m_layers.m_now;
}

}  // namespace msr::game
