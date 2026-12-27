#include "game/world/power_up_life.h"

#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/shared_effects.h"
#include "game/reflection/declare.h"
#include "game/world/actor_classes.h"
#include "game/world/entity_lists.h"
#include "game/world/pickable_component.h"
#include "game/world/scenario_entities.h"
#include "game/world/script_component.h"

namespace msr::game {

constinit CClass CPowerUpLifeComponent::s_class = a_class<CPowerUpLifeComponent, CItemLifeComponent>("CPowerUpLifeComponent");

void CPowerUpLifeComponent::declare(Declare<CPowerUpLifeComponent>& d) { d.told<&CPowerUpLifeComponent::take_actor>("SetCustomParams", "s"); }

CPowerUpLifeComponent::~CPowerUpLifeComponent() {
    if (CEntity* const item = m_item.get(); item && g_game && g_game->m_entities) game_entities().delete_later(*item);   // FIX (A): without the lists the item goes by itself
}

void CPowerUpLifeComponent::take_actor(MemoryStream& given) {
    char name[MemoryStream::kText + 1];
    given.read_text(name);
    m_actor = StringId(name);
}

void CPowerUpLifeComponent::make_item() {
    constexpr uint8_t kFlags = kListed | kBeginsPlay | kFromStore | kWaitsForGroup | kInScenario;   // 0x00706AF0, set by 0x0062D000
    if (m_item || m_actor.empty() || !g_game) return;                // FIX (A): without a game the original reads through null
    CEntity* const item = make_entity(game_entities(), m_actor.c_str(), g_actor_classes ? g_actor_classes->find(m_actor) : nullptr, kFlags);   // 0x001C8540
    if (!item) return;
    item->turn(false);
    m_item = EntityHandle(item);
}

void CPowerUpLifeComponent::pre_begin_play() {
    make_item();
    CItemLifeComponent::pre_begin_play();
}

void CPowerUpLifeComponent::begin_play() {
    CItemLifeComponent::begin_play();
    if (g_game) player_is_reset(g_game->m_board);
}

// Once she has what is in it, it isn't there.
void CPowerUpLifeComponent::player_is_reset(Blackboard&) {
    static const StringId kPickable("PICKABLE");
    const CEntity* const item = m_item.get();
    const auto* const its = item ? dynamic_cast<const CPickableItemComponent*>(item->part(kPickable)) : nullptr;
    if (its && its->player_has_it()) entity->turn(false);
}

// It is never the one that a life part would end: it goes by itself, a moment later.
bool CPowerUpLifeComponent::breaks(Hit&) {
    static const StringId kEffect("actors/items/itemsphere/fx/itemsphereexplode.bcptl");   // 0x0074C9AC
    CEntity* const item = m_item.get();
    if (!item) return false;
    if (CScriptComponent* const script = script_of(*entity)) script->call_own("OnOpen");
    item->turn(true);
    const Vector3 at = entity->place.place();
    item->put_at(at);
    if (ScenarioEntities* const scenario = game_entities().m_scenario) scenario->add(item);
    m_item = EntityHandle();
    shared_effects().fire(kEffect, {at.x, crt::canonical(at.y + 25.0f), at.z}, {0x1.91eb86p+0f, 0, 0x1.91eb86p+0f}, entity->drift_factor, {1, 1, 1});   // 1.57 twice
    if (entity->seconds_left < 0) entity->seconds_left = 0x1.eb851ep-5f;   // 0.06; 0x00593180
    return false;
}

}  // namespace msr::game
