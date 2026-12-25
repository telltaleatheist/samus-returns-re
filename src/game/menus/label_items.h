// What a label draws with: a text for each line and a sprite for each picture, objects of the scene. They aren't ported: each is a
// function with the original's address that does nothing. docs/menus.md, "Labels".
#pragma once
#include <cstdint>
#include <string_view>

#include "game/math/vector2.h"
#include "game/menus/placement.h"
#include "game/text/font.h"

namespace msr::game {

struct LineItem;      // 0xF8 bytes, drawn as a FlatText
struct PictureItem;   // 0x13C bytes, drawn as a FlatSprite
struct SpriteFrame;

namespace items {

// Null when it can't be made.
LineItem* make_line(int32_t stage, const text::Font& font);         // 0x00449774
void delete_line(LineItem* item, int32_t stage);                    // 0x00449AD0
void set_text(LineItem& item, std::u16string_view text);                 // 0x005855F4
void set_shown(LineItem& item, bool shown);                              // 0x0057ED20
void set_order(LineItem& item, int32_t order);                           // 0x0057ED8C
void set_glyphs_shown(LineItem& item, int32_t count);                    // 0x00556004
void set_look(LineItem& item, uint8_t look);                             // inline at 0x005024E4, the font's; 0 to 2, what for: not checked
void set_blending(LineItem& item, int32_t blending);                     // 0x005850E8, 0: over what is there, 1: added to it
void set_place(LineItem& item, const Vector2& at, float depth, const Vector2& scale);   // 0x0057EDD4, where the camera sees it
void set_color(LineItem& item, const Color& color);                      // 0x00555E54

PictureItem* make_picture(int32_t stage, const char* texture);      // 0x00449964
void delete_picture(PictureItem* item, int32_t stage);              // 0x001F451C
void set_frame(PictureItem& item, const SpriteFrame& frame);             // 0x00586E40
void set_shown(PictureItem& item, bool shown);                           // 0x0057F244
void set_order(PictureItem& item, int32_t order);                        // 0x0057F2B0
void set_blending(PictureItem& item, int32_t blending);                  // 0x001D56A8
void set_place(PictureItem& item, const Vector2& at, float depth);       // 0x0057F458
void set_angle(PictureItem& item, float angle);                          // 0x0057F2F4
void set_size(PictureItem& item, const Vector2& size);                   // 0x0057F608, in parts of the stage's width
void set_color(PictureItem& item, const Color& color);                   // 0x00554638

}  // namespace items

}  // namespace msr::game
