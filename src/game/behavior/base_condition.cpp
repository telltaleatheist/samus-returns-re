#include "game/behavior/base_condition.h"

#include "game/behavior/status_names.h"
#include "game/reflection/declare.h"

namespace msr::game {

constinit CClass CBehavior::s_class = an_abstract_class<CBehavior, CTypedObject>("CBehavior");

// @ 0x0029D39C
void CBehavior::declare(Declare<CBehavior>&) {}

constinit CClass CBaseCondition::s_class = an_abstract_class<CBaseCondition, CBehavior>("CBaseCondition");

// @ 0x0027B93C
void CBaseCondition::declare(Declare<CBaseCondition>& d) {
    using C = CBaseCondition;
    d.field<&C::negate>("m_bNegate", false);
    d.choice<&C::on_true, kStatusChoices>("m_eReturnStatusSuccess", "Success");
    d.choice<&C::on_false, kStatusChoices>("m_eReturnStatusFailed", "Failed");
}

}  // namespace msr::game
