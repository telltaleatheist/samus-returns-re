// A picture over the whole screen: how one is made, placed, colored and gets its vertices. flat_items.h has its members and
// draws it. docs/graphics.md, "Pictures and text".
#pragma once
#include "game/graphics/flat_items.h"

namespace msr::game {

ScreenPicture* make_picture(const Texture* texture);                 // @ 0x00172544, 0x00586C70; it covers the whole screen
void free_picture(ScreenPicture* picture);                           // what 0x00194634 leaves for later is done at once
void place_picture(ScreenPicture* picture, const Matrix& place);     // @ 0x001DD3F0
void color_picture(ScreenPicture* picture, const float (&color)[4]); // @ 0x00153AA4
void set_picture_corner(ScreenPicture* picture, int which, const float (&on_texture)[2]);   // @ 0x001724C8, to be filled again
void fill_picture(ScreenPicture* picture);                           // @ 0x001723A8, its vertices, once; until then it isn't drawn

}  // namespace msr::game
