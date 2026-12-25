// A picture over the whole screen: how one is made, placed, colored and gets its vertices. flat_items.h has its members and
// draws it. docs/graphics.md, "Pictures and text".
#pragma once
#include "game/graphics/flat_items.h"

namespace msr::game {

ScreenPicture* make_picture(const Texture* texture);                 // @ 0x00172544, 0x00586C70; it covers the whole screen
void free_picture(ScreenPicture* picture);                           // what 0x00194634 leaves for later is done at once
void place_picture(ScreenPicture* picture, const Matrix& place);     // @ 0x001DD3F0
void color_picture(ScreenPicture* picture, const float (&color)[4]); // @ 0x00153AA4
void color_picture_within(ScreenPicture* picture, const float (&color)[4]);   // @ 0x00554638, each part kept between 0 and 1
void set_picture_corner(ScreenPicture* picture, int which, const float (&on_texture)[2]);   // @ 0x001724C8, to be filled again
void set_picture_blending(ScreenPicture* picture, int32_t equation, int32_t source, int32_t target);   // @ 0x001E66DC
void set_picture_smooth(ScreenPicture* picture, bool smooth);         // 0x005546A4
void set_second_color(ScreenPicture* picture, int32_t given);         // @ 0x00153A88, 1: it is 0 while the picture is drawn; to be filled again
void fill_picture(ScreenPicture* picture);                           // @ 0x001723A8, its vertices, once; until then it isn't drawn

}  // namespace msr::game
