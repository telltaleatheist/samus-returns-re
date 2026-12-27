// Apart from the rest of screen_point.h, as tests have a find_on_screen of their own.
#include "game/graphics/scene.h"
#include "game/graphics/screen_point.h"

namespace msr::game {

bool is_on_screen(const Vector3& at) {
    ScreenPoint on;
    if (!find_on_screen(at, kPassWorld, on)) return false;   // FIX (A): the original takes what the memory held
    return on.x >= 0 && on.x <= 400 && on.y >= 0 && on.y <= 240;
}

}  // namespace msr::game
