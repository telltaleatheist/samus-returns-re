// A draw: what changed since the last one goes to the renderer, then the draw itself. docs/graphics.md, "Where our
// renderer plugs in".
#pragma once
#include <cstdint>

#include "game/graphics/vertex_format.h"
#include "platform/gfx/draw_settings.h"

namespace msr::game {

extern gfx::Draw g_last_draw;               // told again for the other eye; the original keeps its commands, at 0x007C2678
extern gfx::DrawSettings g_told;            // what the renderer was told, all of it
extern gfx::Renderer* g_renderer;

// @ 0x005497F8. False when there is nothing to draw.
bool tell_changes();

// The parts of the sprites' own path (0x0058BFA0): on the touch screen it tells only what a sprite changes.
void tell_state_and_viewport();               // @ 0x0054A180

void tell_pixels();                           // @ 0x0054CCF0, the stages and the lights

void restart_settings();                      // @ 0x0054A10C, everything is to be told again

// @ 0x0054B044. `again`: the last draw once more, for the other eye. Indices that changed in place while the format and
// the buffer stayed the same are drawn as they were counted the first time, as in the original.
void draw(bool again);

// @ 0x0054AF38. The draw as it stands, even of no indices: the sprites' own path.
void draw_as_set();

}  // namespace msr::game
