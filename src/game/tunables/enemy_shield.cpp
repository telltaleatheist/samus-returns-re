#include "game/tunables/enemy_shield.h"

namespace msr::game {

constinit CClass CTunableEnemyShield::s_class = a_tunable<CTunableEnemyShield>("CTunableEnemyShield");
CTunableEnemyShield CTunableEnemyShield::s_tunable;

// @ 0x003963B8
void CTunableEnemyShield::declare(Declare<CTunableEnemyShield>& d) {
    using C = CTunableEnemyShield;
    d.field<&C::heat_curve>("m_sFunction", "S");
    d.field<&C::heat_recovered_per_second>("m_fHeatRecoveredPerSecond", 0.2f);
    d.field<&C::max_color>("m_fMaxRGBColor", 0.75f);
}

}  // namespace msr::game
