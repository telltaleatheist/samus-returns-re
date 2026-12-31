// What the menus tell the texts and pictures that are drawn for them, things of the scene: the texts in line_items.cpp.
// docs/menus.md, "Labels" and "Sprites".
#pragma once
#include <cstdint>
#include <string_view>

#include "game/math/vector2.h"
#include "game/menus/placement.h"

namespace msr::game {

struct LineItem;      // text_object.h
struct PictureObject; // picture_object.h
struct SpriteFrame;
struct Texture;
enum class Beside : uint8_t;

namespace items {

void set_text(LineItem& item, std::u16string_view text);                 // 0x005855F4
void set_shown(LineItem& item, bool shown);                              // 0x0057ED20
void set_order(LineItem& item, int32_t order);                           // 0x0057ED8C
void set_glyphs_shown(LineItem& item, int32_t count);                    // 0x00556004
void set_outline(LineItem& item, uint8_t outline);                             // inline at 0x005024E4: 0 for none, 1 or 2
void set_blending(LineItem& item, int32_t blending);                     // 0x005850E8, 0: over what is there, 1: added to it
void set_place(LineItem& item, const Vector2& at, float depth, const Vector2& scale);   // 0x0057EDD4, where the camera sees it
void set_color(LineItem& item, const Color& color);                      // 0x00555E54

void set_frame(PictureObject& item, const SpriteFrame& frame);           // but not its angle
void set_texture(PictureObject& item, const Texture& texture);   // ours alone: in place of its file's
void set_shown(PictureObject& item, bool shown);
void set_order(PictureObject& item, int32_t order);
void set_blending(PictureObject& item, int32_t blending);                // 0: over what is there, 1: added to it
void set_place(PictureObject& item, const Vector2& at, float depth);     // of its middle, where the camera sees it
void set_angle(PictureObject& item, float angle);
void set_size(PictureObject& item, const Vector2& size);                 // in parts of the stage's width
void set_color(PictureObject& item, const Color& color);
int32_t stage_of(const PictureObject& item);                             // the pass it was put on
Vector2 texture_size(const PictureObject& item);                         // in pixels
void set_turning(PictureObject& item, float turning);
void set_smooth(PictureObject& item, bool smooth);
void set_shown_to(PictureObject& item, int32_t shown_to);                // flat_items.h, ShownTo
void set_per_eye(PictureObject& item, bool per_eye);
void set_beside(PictureObject& item, Beside beside);                    // ours alone
void set_second_color(PictureObject& item, bool used);

}  // namespace items

}  // namespace msr::game
