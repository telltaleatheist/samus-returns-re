// In a test program: a new game's first cutscene is passed over, as when the player skips it, so that play begins at once. docs/testing.md
#include "game/world/cutscene.h"

[[maybe_unused]] static const bool kIsSet = (msr::game::g_passed_over[0] = "cutscenes/planetarrival/", true);
