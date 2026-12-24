// The list of every ported class. A class that isn't here doesn't exist for the game: tests/reflection/registrations.py
// fails when one is missing or out of order.
#include "game/behavior/base_condition.h"
#include "game/behavior/target_distance_condition.h"
#include "game/reflection/class.h"
#include "game/tunables/enemy_shield.h"
#include "game/tunables/tunable.h"

namespace msr {

std::span<CClass* const> all_classes() {
    static constexpr CClass* kClasses[] = {
        &game::CBaseCondition::s_class,
        &game::CBehavior::s_class,
        &game::CTargetDistanceCondition::s_class,
        &game::CTunableEnemyShield::s_class,
        &game::CTunable::s_class,
        &CTypedObject::s_class,
    };
    return kClasses;
}

// @ 0x0011E3E0. Each class went to the front of the original's list (0x005497AC), so the last comes first.
void build_classes() {
    const std::span<CClass* const> classes = all_classes();
    for (size_t i = classes.size(); i-- > 0;) classes[i]->build();
}

}  // namespace msr
