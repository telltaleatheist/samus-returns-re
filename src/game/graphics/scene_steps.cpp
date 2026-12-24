#include "game/graphics/scene_steps.h"

namespace msr::game {

void clear_pictures() {}
void show_pictures() {}
void free_put_off() {}
void free_let_go() {}
void find_seen_large_items(const CameraView*) {}
bool sphere_is_seen(const float (&)[3], float, const CameraView*) { return false; }
void owner_is_seen(void*) {}

}  // namespace msr::game
