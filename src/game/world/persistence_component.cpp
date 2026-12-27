#include "game/world/persistence_component.h"

#include "game/engine/game_object.h"
#include "game/reflection/declare.h"
#include "game/world/entity.h"
#include "game/world/level_loading.h"

namespace msr::game {

constinit CClass CCharClassPersistenceComponent::s_class = a_class<CCharClassPersistenceComponent, CCharClassComponent>("CCharClassPersistenceComponent");
constinit CClass CPersistenceComponent::s_class = a_class<CPersistenceComponent, CComponent>("CPersistenceComponent");

void CCharClassPersistenceComponent::declare(Declare<CCharClassPersistenceComponent>& d) {
    using C = CCharClassPersistenceComponent;
    d.field<&C::m_truth>("m_sBoolProperty", "");
    d.field<&C::m_count>("m_sIntProperty", "");
    d.field<&C::m_number>("m_sFloatProperty", "");
    d.field<&C::m_section>("m_sSection", "");
}

void CPersistenceComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CComponent::take_settings(its, its_own);
    m_its_persistence = dynamic_cast<const CCharClassPersistenceComponent*>(its);   // FIX (A): the original takes any for one of that class
}

uint32_t CPersistenceComponent::section() const { return *m_its_persistence->m_section.c_str() ? m_its_persistence->m_section.hash() : section_of_level(); }

void CPersistenceComponent::begin_play() {
    if (g_game) player_is_reset(g_game->m_board);
}

void CPersistenceComponent::player_is_reset(Blackboard& kept) {
    if (!m_its_persistence) return;
    const CCharClassPersistenceComponent& its = *m_its_persistence;
    const uint32_t in = section();
    bool truth = false;
    int32_t count = 0;
    float number = 0;
    if ((*its.m_truth.c_str() && kept.get(in, its.m_truth, &truth) && truth) || (*its.m_count.c_str() && kept.get(in, its.m_count, &count) && count > 0) ||
        (*its.m_number.c_str() && kept.get(in, its.m_number, &number) && number > 0))
        entity->turn(false);
}

void CPersistenceComponent::happened(int16_t kind) {
    if (kind == 156) keep();
}

// The truth value says that it isn't there, the other two that it is. So with either of these a thing that is there is off the next time.
void CPersistenceComponent::keep() {
    if (!g_game || !m_its_persistence) return;
    const CCharClassPersistenceComponent& its = *m_its_persistence;
    const bool is_there = entity->on && entity->in_play();
    Blackboard& board = g_game->m_board;
    if (*its.m_truth.c_str()) board.set(section(), its.m_truth, !is_there);
    else if (*its.m_count.c_str()) board.set(section(), its.m_count, int32_t(is_there));
    else if (*its.m_number.c_str()) board.set(section(), its.m_number, is_there ? 1.0f : 0.0f);
}

}  // namespace msr::game
