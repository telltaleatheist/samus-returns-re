#include "game/world/smart_object.h"

#include <string>

#include "game/engine/game_steps.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/world/entity_lists.h"
#include "game/world/scenario_entities.h"

namespace msr::game {

constinit CClass CSmartObjectComponent::s_class = a_class<CSmartObjectComponent, CComponent>("CSmartObjectComponent");
constinit CClass CWeightActivatedPlatformSmartObjectComponent::s_class =
    a_class<CWeightActivatedPlatformSmartObjectComponent, CSmartObjectComponent>("CWeightActivatedPlatformSmartObjectComponent");

void CSmartObjectComponent::declare(Declare<CSmartObjectComponent>& d) {
    using C = CSmartObjectComponent;
    d.field<&C::m_interpolation_time>("m_fInterpolationTime", 1.0f);
    d.told<&C::set_use_state>("SetUseState", "s");
    d.told<&C::start_use>("OnStartUse", "s");
    d.told<&C::accepted>("OnUseAccepted", "");
    d.told<&C::declined>("OnUseDeclined", "");
    d.told<&C::continued>("OnUseContinued", "");
    d.told<&C::refresh_usable>("RefreshUsableEntity", "");
}

void CWeightActivatedPlatformSmartObjectComponent::declare(Declare<CWeightActivatedPlatformSmartObjectComponent>& d) {
    d.field<&CWeightActivatedPlatformSmartObjectComponent::m_dust_effect>("m_sDustFX", "dust");
}

// An empty name leaves what was there.
void CSmartObjectComponent::set_scenario_params(MemoryStream& given) {
    CComponent::set_scenario_params(given);
    char text[MemoryStream::kText + 1];
    uint8_t on = 0;
    given.read(&on, 1);
    for (String* const each : {&m_script, &m5C, &m48}) {
        given.read_text(text);
        if (*text) each->set(text);
    }
    for (StringId* const each : {&m_usable_name, &m_begin_action, &m_abort_action}) {
        given.read_text(text);
        if (*text) *each = StringId(text);
    }
    const auto name_sides = [](const StringId& action, StringId& left, StringId& right) {
        if (!*action.c_str()) return;
        left = StringId((std::string("left") + action.c_str()).c_str());
        right = StringId((std::string("right") + action.c_str()).c_str());
    };
    name_sides(m_begin_action, m_begin_left, m_begin_right);
    name_sides(m_abort_action, m_abort_left, m_abort_right);
    // A truth value and a number may follow; the original reads them and lets them be.
    enable(on != 0);
}

// Left out: the usable part is told whose it is (its +0xB4).
bool CSmartObjectComponent::find_usable() {
    if (!m_usable && *m_usable_name.c_str()) {
        const ScenarioEntities* const scenario = entity->group ? entity->group : entity->listed_by;
        if (scenario) m_usable = scenario->find(m_usable_name);   // FIX (A): the original reads through null without a level
    }
    return bool(m_usable);
}

void CSmartObjectComponent::tell_script(CEntity& player, bool usable_too) {
    if (!*m_script.c_str() || !script::find_function(lua::g_state, m_script.c_str())) return;
    script::push_object(lua::g_state, *entity);
    script::push_object(lua::g_state, player);
    if (usable_too) {
        if (CEntity* const usable = m_usable.get()) script::push_object(lua::g_state, *usable);
        else lua_pushnil(lua::g_state);              // FIX (A): the original reads through null
    }
    script::call_pushed(lua::g_state, usable_too ? 3 : 2, m_script.c_str());
}

void CSmartObjectComponent::tell_script_of_all() {
    if (CEntity* const player = game_entities().m_player.get()) tell_script(*player, true);
}

// Left out: the player is moved to the usable entity with that action, by the interpolation part (0x002BDBEC).
void CSmartObjectComponent::use(const StringId& action) {
    if (action.hash() == 0) return;                  // no text's, not even the empty one's
    if (CEntity* const player = game_entities().m_player.get()) tell_script(*player, false);
    find_usable();
}

// Left out: the player's movement keeps whose smart object it is (its +0x23C, 0x002DCE28).
void CSmartObjectComponent::set_use_state(MemoryStream& given) {
    char text[MemoryStream::kText + 1];
    given.move_to(0);
    given.read_text(text);
    use(StringId(text));
}

void CSmartObjectComponent::start_use(MemoryStream&) { find_usable(); }

// Once the usable entity is there, all is up to its usable part, which is asked whether it can be used (its vtable +0x8C). Left out.
void CWeightActivatedPlatformSmartObjectComponent::use(const StringId& action) {
    if (!m_usable) CSmartObjectComponent::use(action);
}

// Left out from where the usable part begins: it is told that the player starts to use it, with the text given (its vtable +0x88), and the platform goes into its state 3 (0x006A8750).
void CWeightActivatedPlatformSmartObjectComponent::start_use(MemoryStream& given) {
    static const StringId kUsable("USABLE");
    CSmartObjectComponent::start_use(given);
    if (game_entities().m_player && m_usable && m_usable->part(kUsable)) log_once("The use of a platform ends here, as the part that can be used isn't ported: " + std::string(entity->name.c_str()));
}

}  // namespace msr::game
