#include "game/world/gun_component.h"

#include <string>

#include "game/reflection/declare.h"

namespace msr::game {
namespace {

void left_out(const char* call) { log_once(std::string("A call that does nothing yet, as Samus's gun isn't ported: ") + call); }

}  // namespace

constinit CClass CGunComponent::s_class = a_class<CGunComponent, CComponent>("CGunComponent");
constinit CClass CSamusGunComponent::s_class = a_class<CSamusGunComponent, CGunComponent>("CSamusGunComponent");

CGunComponent::CGunComponent() { log_once("Samus's gun is left out: she aims and moves as with none in use"); }

// @ 0x002AA31C
void CGunComponent::declare(Declare<CGunComponent>& d) {
    using C = CGunComponent;
    d.told<&C::add_primary_gun>("AddPrimaryGun", "sssfssssssii");
    d.told<&C::add_secondary_gun>("AddSecondaryGun", "sssfsss");
    d.told<&C::select_gun>("SelectGun", "sb");
    d.told<&C::set_charge>("SetGunChargeParams", "sss");
    d.told<&C::set_boost>("SetWeaponBoostParams", "sbf");
    d.told<&C::set_billboards>("SetBillBoardGroupParams", "ssiii");
}

void CGunComponent::add_primary_gun(MemoryStream&) { left_out("AddPrimaryGun"); }
void CGunComponent::add_secondary_gun(MemoryStream&) { left_out("AddSecondaryGun"); }
void CGunComponent::select_gun(MemoryStream&) { left_out("SelectGun"); }
void CGunComponent::set_charge(MemoryStream&) { left_out("SetGunChargeParams"); }
void CGunComponent::set_boost(MemoryStream&) { left_out("SetWeaponBoostParams"); }
void CGunComponent::set_billboards(MemoryStream&) { left_out("SetBillBoardGroupParams"); }

// @ 0x0034C95C
void CSamusGunComponent::declare(Declare<CSamusGunComponent>& d) {
    d.field<&CSamusGunComponent::m_spin_effect>("m_sSpinAttackFX", "spinattack");
    d.field<&CSamusGunComponent::m_screw_effect>("m_sScrewAttackFX", "screwattack");
}

}  // namespace msr::game
