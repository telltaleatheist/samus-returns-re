// The steps of a flat pass (FlatItemDrawer, item_drawer.h). docs/graphics.md, "The flat pass".
#pragma once
#include "game/graphics/drawer.h"
#include "game/graphics/scene_objects.h"

namespace msr::game {

void begin_view(Drawer& drawer, const PassView& view);             // @ 0x0058D224
void clear_screen(Drawer& drawer);                                 // @ 0x001536BC, what the pass said it clears
// The shader for pictures and text and the settings all of them have, or those that everything starts with.
void set_flat(Drawer& drawer, bool on, bool always);               // @ 0x00155A08
void draw_items(Drawer& drawer, DrawnItem* const* items, uint32_t count);   // 0x0058A2D0, 0x005893F8, 0x0058CE2C, for a flat pass
void end_view(Drawer& drawer);                                     // @ 0x0058CFD0
void reset_drawing(Drawer& drawer);                                // @ 0x0058CDB0

}  // namespace msr::game
