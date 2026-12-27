#include "game/world/flying_drops.h"

#include <algorithm>

#include "crt/arm_float.h"
#include "game/tunables/world_tunables.h"
#include "game/world/spawn_group.h"

namespace msr::game {

using crt::canonical;

FlyingDrops& flying_drops() {
    static FlyingDrops drops;
    return drops;
}

void FlyingDrop::use(bool on) { m_used = m_shown = on; }

void FlyingDrop::leave_group() {
    CSpawnGroupComponent* const its = m_group.get();
    if (its) its->drop_is_gone();
}

void FlyingDrops::read_amounts() {
    const CTunableDroppableBillboard& numbers = CTunableDroppableBillboard::s_tunable;
    m_amounts = {0, numbers.life_amount, numbers.life_big_amount, numbers.missile_amount, numbers.super_missile_amount, numbers.power_bomb_amount, numbers.energy_amount, numbers.energy_big_amount, numbers.life_amount};
}

void FlyingDrops::start(const DropAsked& asked, const Vector3& from, CSpawnGroupComponent* group) {
    const auto free = std::ranges::find_if(m_drops, [](const FlyingDrop& each) { return !each.m_used; });
    if (free == m_drops.end()) return;
    FlyingDrop& its = *free;
    const auto ahead = [&asked](float of) { return canonical(canonical(of * asked.distance) * 0.1f); };
    const Vector3 at{canonical(from.x + ahead(asked.toward.x)), canonical(from.y + ahead(asked.toward.y)), canonical(canonical(from.z + ahead(asked.toward.z)) + 1.0f)};
    its = {};
    its.m_kind = asked.kind, its.m_amount = m_amounts[size_t(asked.kind)];
    its.m_flies_out = true, its.m_toward = asked.toward, its.m_to_go = canonical(asked.distance * 0.9f), its.m_seconds_out = asked.seconds;
    if (group) {
        ++group->m_others;
        its.m_group = group;
    }
    its.put_at(at);
    its.m_aims_at = asked.raw_offset;
    its.m_attracted = asked.attracted, its.m_fades = asked.fades, its.m_taken_at_once = asked.taken_at_once;
    its.use(true);
    its.set_size(0x1.555556p-2f);
}

void FlyingDrops::forget() {
    for (FlyingDrop& each : m_drops)
        if (each.m_used) each.use(false);
    m_effects_left = 3;
}

}  // namespace msr::game
