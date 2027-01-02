#include "game/world/inventory_component.h"

#include <initializer_list>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/reflection/declare.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"

namespace msr::game {

using crt::canonical;

constinit CClass CInventoryComponent::s_class = a_class<CInventoryComponent, CComponent>("CInventoryComponent");

// @ 0x00368D40
void CInventoryComponent::declare(Declare<CInventoryComponent>& d) {
    d.function<&CInventoryComponent::follow>("BindToGameBlackboard");
    d.function<&CInventoryComponent::set_named>("SetItemAmount");
}

float CInventoryComponent::amount(const StringId& item) const {   // the look into the table: 0x001AAC10
    const auto* const its = amounts_.find(item.hash());
    return its ? its->value : 0;
}

int32_t CInventoryComponent::whole_amount(const StringId& item) {
    if (!knows(item)) put(item.hash(), 0, false, true);
    return crt::to_s32(canonical(amount(item) + 0.5f));
}

bool CInventoryComponent::knows(const StringId& item) const { return amounts_.find(item.hash()) != nullptr; }

bool CInventoryComponent::has(const StringId& item) const { return amount(item) > 0; }

void CInventoryComponent::add(const StringId& item, float amount) { set(item, canonical(this->amount(item) + amount)); }

void CInventoryComponent::put(uint32_t item, float amount, bool tells, bool keeps) {
    if (auto* const its = amounts_.find(item)) its->value = amount;
    else amounts_.add(item, amount);
    // @ 0x00187008. FIX (A): without a game there is no blackboard.
    if (keeps && section_ != name_hash("") && item != Section::s_id_name.hash() && g_game) g_game->m_board.set(section_, item, amount);
    if (tells && g_game && entity && entity == game_entities().m_player.get()) g_game->m_item_listeners.tell({item, amount});
}

// FIX (A): called without a name, the original leaves the section as it was; ours has none then.
void CInventoryComponent::follow(const char* section) {
    section_ = name_hash(section);
    read_section();
}

void CInventoryComponent::renew() {
    CComponent::renew();
    read_section();
}

void CInventoryComponent::read_section() {
    if (section_ == name_hash("") || !g_game) return;   // FIX (A): as in put()
    amounts_.clear();
    NamedValues& values = g_game->m_board.section(section_).values;
    for (const NamedValues::Entry& each : values.entries()) {
        float amount = 0;
        int32_t whole = 0;
        if (each.id == Section::s_id_name.hash()) continue;
        if (each.kind == 'i' && values.get(each.id, &whole)) amount = static_cast<float>(whole);
        else if (!values.get(each.id, &amount)) continue;
        put(each.id, amount, false, false);
    }
}

void CInventoryComponent::set_named(const char* item, float amount, bool tells) { put(name_hash(item), amount, tells, true); }

int32_t CInventoryComponent::call(FunctionCall& given) {
    static const StringId kHas("HasItem"), kAmount("GetItemAmount");
    if (given.m30 || (given.function != kHas && given.function != kAmount)) return CComponent::call(given);
    char item[MemoryStream::kText + 1];              // FIX (A): the original has room for 127 letters
    given.arguments.move_to(0);
    given.arguments.read_text(item);
    given.arguments.move_to(0);
    if (given.function == kHas) {
        const uint8_t it_has = has(StringId(item));
        given.arguments.write(&it_has, sizeof it_has);
    } else {
        const float its = crt::to_f32(crt::to_f64(amount(StringId(item))));   // as it goes through a double: a denormal is 0
        given.arguments.write(&its, sizeof its);
    }
    return 1;
}

const CInventoryComponent* items_of_player() {
    const EntityLists& lists = game_entities();
    for (const CEntity* const one : std::initializer_list<const CEntity*>{lists.m_player.get(), lists.m_first_player.get(), lists.m_second_player.get()})
        if (const auto* const its = one ? dynamic_cast<const CInventoryComponent*>(one->way(Way::kInventory)) : nullptr) return its;
    return nullptr;
}

const CInventoryComponent* items_for(const CEntity& entity) {
    const auto* const its = dynamic_cast<const CInventoryComponent*>(entity.way(Way::kInventory));
    return its ? its : items_of_player();
}

}  // namespace msr::game
