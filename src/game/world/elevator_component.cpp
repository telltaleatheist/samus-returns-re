#include "game/world/elevator_component.h"

#include <cstring>
#include <string>

#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/minimap/minimap.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/sound/game_music.h"
#include "game/world/action_tags.h"
#include "game/world/blocks.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/level_loading.h"
#include "game/world/smart_object.h"
#include "game/world/sound_there.h"

namespace msr::game {

constinit CClass CCharClassElevatorUsableComponent::s_class = a_class<CCharClassElevatorUsableComponent, CCharClassUsableComponent>("CCharClassElevatorUsableComponent");
constinit CClass CElevatorUsableComponent::s_class = a_class<CElevatorUsableComponent, CUsableComponent>("CElevatorUsableComponent");

void CCharClassElevatorUsableComponent::declare(Declare<CCharClassElevatorUsableComponent>& d) {
    using C = CCharClassElevatorUsableComponent;
    d.field<&C::m_usable_up>("m_sUsableUpAction", "");
    d.field<&C::m_usable_down>("m_sUsableDownAction", "");
    d.field<&C::m_usable_arrives_up>("m_sUsableLevelChangeUpAction", "");
    d.field<&C::m_usable_arrives_down>("m_sUsableLevelChangeDownAction", "");
}

// FIX (A): without such settings the original reads past their end.
const CCharClassElevatorUsableComponent* CElevatorUsableComponent::own() const {
    return settings && is_a(*settings, &CCharClassElevatorUsableComponent::s_class) ? static_cast<const CCharClassElevatorUsableComponent*>(settings) : nullptr;
}

bool CElevatorUsableComponent::goes_up() const { return std::strstr(entity->name.c_str(), "_up"); }

StringId CElevatorUsableComponent::usable_action(uint32_t state) const {
    if (state != kIsUsed && state != kLeaves) return CUsableComponent::usable_action(state);
    const CCharClassElevatorUsableComponent* const its = own();
    if (!its) return {};
    if (state == kIsUsed) return goes_up() ? its->m_usable_up : its->m_usable_down;
    return goes_up() ? its->m_usable_arrives_down : its->m_usable_arrives_up;   // one that goes up brings her from above
}

// FIX (A): without a platform the original reads through null.
void CElevatorUsableComponent::player_comes() {
    if (const CEntity* const platform = m_belongs_to.get()) script::call((std::string("CurrentScenario.Pre") + platform->name.c_str()).c_str());
}

void CElevatorUsableComponent::ride_begins() {
    static const StringId kSmartObject("SMARTOBJECT");
    const CEntity* const platform = m_belongs_to.get();
    if (CComponent* const part = platform ? platform->part(kSmartObject) : nullptr; part && is_a(*part, &CSmartObjectComponent::s_class)) static_cast<CSmartObjectComponent*>(part)->tell_script_of_all();
}

void CElevatorUsableComponent::stop_use() {
    CUsableComponent::stop_use();
    script::call("guicallbacks.OnElevatorUseMessageDeclined");
}

namespace {

void ignore_input(bool on) {
    const CEntity* const player = game_entities().m_player.get();
    if (auto* const input = player ? dynamic_cast<CInputComponent*>(player->way(Way::kInput)) : nullptr) input->ignore_all(on, false);
}

}  // namespace

void CElevatorUsableComponent::go_on_using() {
    CUsableComponent::go_on_using();
    if (plays_action(*entity, "initopenelevator")) {
        if (g_minimap) g_minimap->lock(true);
        stop_music(sound::kAllMusic & ~(1u << sound::kLoading), sound::kStopClears | sound::kNorWaiting, 1.5f);
        if (g_game) keep_level_blocks(g_game->m_board, section_of_level());   // 0x00270EA8
    }
    ignore_input(true);
}

void CElevatorUsableComponent::end_use(bool says_so) {
    const bool has_arrived = plays_action(*entity, "useelevatorendup") || plays_action(*entity, "useelevatorenddown");
    if (g_minimap && has_arrived) g_minimap->lock(false);
    if (has_arrived) end_music_stream();
    ignore_input(!has_arrived);
    CUsableComponent::end_use(says_so);
}

void CElevatorUsableComponent::leave_ends() {
    if (g_game) g_game->keep(String(g_game->m_scenario.c_str()), String("[MANTAIN]"), {});
}

}  // namespace msr::game
