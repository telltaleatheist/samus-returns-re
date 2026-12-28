// In a test program of the first Gamma's fight: the cutscene before it is passed over, so that the fight begins at once. docs/testing.md
#include "game/world/cutscene.h"

[[maybe_unused]] static const bool kIsSet = (msr::game::g_passed_over[1] = "cutscenes/introgamma/", true);
