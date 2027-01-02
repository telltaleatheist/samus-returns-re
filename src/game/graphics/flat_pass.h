// The steps of a flat pass (FlatItemDrawer, item_drawer.h). docs/graphics.md, "The flat pass".
#pragma once
#include "game/graphics/drawer.h"
#include "game/graphics/scene_objects.h"

namespace msr::game {

void begin_view(Drawer& drawer, const PassView& view);             // @ 0x0058D224
void set_clear_color(Drawer& drawer, const float (&color)[3]);     // @ 0x00589AF4, with an alpha of 1
void clear_screen(Drawer& drawer);                                 // @ 0x001536BC, what the pass said it clears
// The shader for pictures and text and the settings all of them have, or those that everything starts with.
void set_flat(Drawer& drawer, bool on, bool always);               // @ 0x00155A08
void draw_items(Drawer& drawer, DrawnItem* const* items, uint32_t count);   // 0x0058A2D0, 0x005893F8, 0x0058CE2C, for a flat pass
// From here to its end only depth is drawn, whatever a material says: two of the eight ways of drawing, 6 and 0.
void draw_depth_alone(Drawer& drawer, bool on);                    // @ 0x00589BA8
// The sign that HOME isn't allowed, over everything on the touch screen: faded in, held, faded out.
void show_home_sign(Drawer& drawer);               // @ 0x0013E628, which takes the object that has the drawer
void draw_home_sign(Drawer& drawer);               // @ 0x0058C820
void end_view(Drawer& drawer);                                     // @ 0x0058CFD0
void reset_drawing(Drawer& drawer);                                // @ 0x0058CDB0

}  // namespace msr::game
