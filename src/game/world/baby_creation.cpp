#include "game/world/baby_creation.h"

#include "game/engine/game_steps.h"
#include "game/graphics/held_model.h"
#include "game/reflection/declare.h"
#include "game/world/actor_classes.h"
#include "game/world/baby_ai.h"
#include "game/world/entity_lists.h"
#include "game/world/inventory_component.h"
#include "game/world/model_component.h"
#include "game/world/scenario_entities.h"

namespace msr::game {

constinit CClass CBabyHatchlingCreationComponent::s_class = a_class<CBabyHatchlingCreationComponent, CComponent>("CBabyHatchlingCreationComponent");

namespace {

const StringId& the_item() {
    static const StringId kItem("ITEM_BABY_HATCHLING");
    return kItem;
}

CInventoryComponent* her_items() {
    const CEntity* const her = game_entities().m_player.get();
    return her ? dynamic_cast<CInventoryComponent*>(her->way(Way::kInventory)) : nullptr;
}

}  // namespace

void CBabyHatchlingCreationComponent::declare(Declare<CBabyHatchlingCreationComponent>& d) { d.function<&CBabyHatchlingCreationComponent::spawn>("SpawnBaby"); }

CBabyHatchlingCreationComponent::~CBabyHatchlingCreationComponent() {
    if (CEntity* const baby = m_baby.get(); baby && !baby->is_going) game_entities().delete_later(*baby);
}

void CBabyHatchlingCreationComponent::pre_begin_play() {
    static const StringId kActor("babyhatchling");
    constexpr uint8_t kFlags = kListed | kBeginsPlay | kFromStore | kWaitsForGroup;   // 0x00706AF4, set by 0x0062D000
    CEntity* const baby = make_entity(game_entities(), "Baby Hatchling", g_actor_classes ? g_actor_classes->find(kActor) : nullptr, kFlags);   // 0x001C8540
    if (!baby) return;
    baby->make_kept_calls();
    m_baby = EntityHandle(baby);
    baby->turn(false);
}

void CBabyHatchlingCreationComponent::left(ScenarioEntities& scenario) {
    if (CEntity* const baby = m_baby.get()) scenario.remove(baby);
}

bool CBabyHatchlingCreationComponent::show_if_hers() {
    const CInventoryComponent* const items = her_items();
    CEntity* const baby = m_baby.get();
    if (!items || !baby) return false;
    if (baby->on && baby->in_play()) return true;
    if (!(items->amount(the_item()) > 0)) {
        baby->turn(false);
        return false;
    }
    if (const auto* const model = static_cast<const CModelUpdaterComponent*>(baby->way(Way::kModelUpdater)); model && model->m_held) model->m_held->m_object.m_left_out = false;
    baby->turn(true);
    if (entity->group) entity->group->add(baby);      // the original also asks whose list she is of, and she is of none
    return true;
}

bool CBabyHatchlingCreationComponent::spawn() {
    if (CInventoryComponent* const items = her_items()) items->set(the_item(), 1.0f);
    show_if_hers();
    const CEntity* const baby = m_baby.get();
    if (CBabyHatchlingAIComponent* const ai = baby && baby->on && baby->in_play() ? baby_ai_of(baby) : nullptr) ai->m_to_goal = false;
    return true;
}

}  // namespace msr::game
