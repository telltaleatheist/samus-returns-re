#include "game/engine/frame_steps.h"

#include "game/engine/game_clock.h"
#include "game/engine/game_steps.h"
#include "game/graphics/surroundings.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/sub_areas.h"

namespace msr::game {

void step_sub_areas(float seconds) { if (g_sub_areas) g_sub_areas->step(seconds); }
void step_lighting(float delta) {
    if (!g_surroundings) return;
    Vector3 her;
    const bool there = player_position(&her);
    g_surroundings->step(delta, there ? &her : nullptr, g_clock->seconds_since_start());
}
void drop_unused_resources(bool) {}
bool player_position(Vector3* position) {
    const CEntity* const player = game_entities().m_player.get();
    if (player) *position = player->place.place();
    return player != nullptr;
}
void set_layer_player_position(unsigned, const Vector3&) {}
bool loading_screen_is_active() { return false; }
void gate_menu_input(float) {}

void nothing_was_pressed() {}

}  // namespace msr::game
