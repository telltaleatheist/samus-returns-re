#include "game/combat/guns.h"

#include "game/reflection/declare.h"
#include "game/world/inventory_component.h"

namespace msr::game {

constinit CClass CGun::s_class = an_abstract_class<CGun, CTypedObject>("CGun");
constinit CClass CPrimaryGun::s_class = an_abstract_class<CPrimaryGun, CGun>("CPrimaryGun");
constinit CClass CBeamGun::s_class = an_abstract_class<CBeamGun, CPrimaryGun>("CBeamGun");
constinit CClass CPowerBeamGun::s_class = a_class<CPowerBeamGun, CBeamGun>("CPowerBeamGun");

bool CGun::is_owned() const {
    if (m_item.empty()) return true;
    const CInventoryComponent* const items = items_for(*m_entity);
    return items && items->amount(m_item) > 0;       // FIX (A): the original reads through null without one
}

}  // namespace msr::game
