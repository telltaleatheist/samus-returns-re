// The music's volume in menus, as the balance file would set it, for test_menu_modes.py. Linked last, so it runs when the
// tunable is made.
#include "game/tunables/world_tunables.h"

static const bool set = (msr::game::CTunableMusicVolume::s_tunable.in_menu = 0.3f, true);
