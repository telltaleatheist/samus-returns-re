#include "game/world/trail_attack.h"

#include "game/reflection/declare.h"

namespace msr::game {

constinit CClass CCharClassTrailAttack::s_class = a_class<CCharClassTrailAttack, CCharClassAttack>("CCharClassTrailAttack");
constinit CClass CCharClassTsumuriAcidDroolAttack::s_class = a_class<CCharClassTsumuriAcidDroolAttack, CCharClassTrailAttack>("CCharClassTsumuriAcidDroolAttack");

void CCharClassTrailAttack::declare(Declare<CCharClassTrailAttack>& d) {
    d.property<&CCharClassTrailAttack::m_length>("m_fLength", 2000.0f);
    d.property<&CCharClassTrailAttack::m_reached_for>("m_fMinTimeReachable", -1.0f);
}

}  // namespace msr::game
