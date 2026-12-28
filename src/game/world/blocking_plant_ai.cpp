#include "game/world/blocking_plant_ai.h"

#include <memory>
#include <string>

#include "game/engine/game_object.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/audio_component.h"
#include "game/world/entity.h"
#include "game/world/level_loading.h"
#include "game/world/life_component.h"

namespace msr::game {

constinit CClass CCharClassBlockingPlantAIComponent::s_class =
    a_class<CCharClassBlockingPlantAIComponent, CCharClassBehaviorTreeAIComponent>("CCharClassBlockingPlantAIComponent");
constinit CClass CBlockingPlantAIComponent::s_class = a_class<CBlockingPlantAIComponent, CAIComponent>("CBlockingPlantAIComponent");

void CCharClassBlockingPlantAIComponent::declare(Declare<CCharClassBlockingPlantAIComponent>& d) {
    d.field<&CCharClassBlockingPlantAIComponent::m_deactivated_for>("m_fDeactivateTime", 3.0f);
}

void CCharClassBlockingPlantAIComponent::set_defaults() {
    CCharClassBehaviorTreeAIComponent::set_defaults();
    m_leaves_path = false;
    m_same_from_both_sides = true;
}

void CCharClassBlockingPlantAIComponent::add_states(AIStateMachine& to, CEntity& creature) const {
    auto first = std::make_unique<CAIInitialState>();
    first->belong_to(creature);
    to.add(std::move(first));
}

const StringId& CCharClassBlockingPlantAIComponent::shield_sound(uint32_t kinds) const {
    static const StringId kOne("weapons/wboost_impact_01.wav"), kTwo("weapons/wboost_impact_02.wav"), kThree("weapons/wboost_impact_03.wav"), kFour("weapons/wboost_impact_04.wav"),
        kFive("weapons/wboost_impact_05.wav");
    return kinds & kWeaponBoost ? any_of({&kOne, &kTwo, &kThree, &kFour, &kFive}) : any_shield_sound();
}

HitResult CBlockingPlantAIComponent::met_hit(Hit& hit) {
    static const StringId kTwitches("impact");
    if (entity->sleeps) entity->sleeps = m_may_sleep = false;
    if (hit.m_kinds & kWeaponBoost) hit.m_action = kTwitches;
    return HitResult::kNothing;
}

StringId CBlockingPlantAIComponent::kept_as() const { return StringId((std::string(entity->made_by.c_str()) + "_Active").c_str()); }

void CBlockingPlantAIComponent::keep_dead() const { g_game->m_board.set(section_of_level(), kept_as(), false); }

void CBlockingPlantAIComponent::was_hurt(const Hit& hit) {
    CAIComponent::was_hurt(hit);
    if (is_dead(entity)) keep_dead();
}

void CBlockingPlantAIComponent::came_from_point() {
    CAIComponent::came_from_point();
    bool is_active = true;
    g_game->m_board.get(section_of_level(), kept_as(), &is_active);
    if (is_active) return;
    keep_dead();
    start_action(*entity, "relaxdeath");
}

}  // namespace msr::game
