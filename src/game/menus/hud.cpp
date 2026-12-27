#include "game/menus/hud.h"

#include "game/reflection/declare.h"

namespace msr::game {

constinit CClass CHUD::s_class = a_class<CHUD, CDisplayObjectContainer>("CHUD");

}  // namespace msr::game
