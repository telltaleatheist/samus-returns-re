#include "game/world/fire_component.h"

#include "game/combat/guns.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"

namespace msr::game {

constinit CClass CFireComponent::s_class = a_class<CFireComponent, CComponent>("CFireComponent");

// While that gun waits already it stays as it was asked for first, but for what is on now. The original puts the second flag in the place of the first.
void CFireComponent::ask(CGun* gun, bool second, const FireKind& how) {
    if (m_gun && m_gun == gun) {
        if (!m_how.m_charged) m_how.m_charged = how.m_charged;
        if (!m_how.m5) m_how.m_charged = how.m5;
        return;
    }
    m_gun = gun, m_second = second, m_how = how;
}

void CFireComponent::step(float delta) {
    CComponent::step(delta);
    if (!m_gun) return;
    if (m_gun->fire(m_how)) m_gun->fired(m_how);
    if (m_second) script::call("guicallbacks.OnPlayerSecondaryGunFire");
    m_gun = nullptr;
}

}  // namespace msr::game
