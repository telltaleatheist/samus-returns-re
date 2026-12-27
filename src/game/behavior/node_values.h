// What the nodes of behavior trees ask with: their creature's parts, and the values that a node may name in place of a number of its own. For their .cpp files only. docs/ai.md.
#pragma once
#include <variant>

#include "game/reflection/class.h"
#include "game/world/ai_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"

namespace msr::game {

inline CAIComponent* ai_of(const CEntity* entity) { return entity ? dynamic_cast<CAIComponent*>(entity->way(Way::kAI)) : nullptr; }

// What has that name: a value of its AI, or else a setting. `out` stays without either. @ 0x005A6094, 0x005A6194, 0x005A5F88, 0x005A5E88, with 0x005A4CDC, 0x005A4BCC, 0x005A4B44
template <class Setting, class V>
bool find_value(const CEntity* entity, const StringId& name, V* out) {
    CAIComponent* const ai = ai_of(entity);
    if (!ai) return false;
    if (ai->m_values.get(CAIComponent::section(), name, out)) return true;
    const Field* const field = ai->settings ? ai->settings->get_class()->field(name) : nullptr;
    if (!field) return false;
    const Value value = field->get(*ai->settings);
    const Setting* const its = std::get_if<Setting>(&value);
    if (its) *out = V(*its);
    return its != nullptr;
}

inline bool find_flag(const CEntity* entity, const StringId& name, bool* yes) { return find_value<bool>(entity, name, yes); }
inline bool find_number(const CEntity* entity, const StringId& name, float* number) { return find_value<float>(entity, name, number); }
inline bool find_text(const CEntity* entity, const StringId& name, String* text) { return find_value<const char*>(entity, name, text); }
inline bool find_place(const CEntity* entity, const StringId& name, Vector3* place) { return find_value<Vector3>(entity, name, place); }

inline CEnemyMovement* enemy_movement_of(const CEntity* entity) { return entity ? static_cast<CEnemyMovement*>(entity->way(Way::kEnemyMovement)) : nullptr; }

}  // namespace msr::game
