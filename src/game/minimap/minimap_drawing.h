// What the map of the lower screen looks like: its pictures in the order they lie on each other, with their places, sizes and colors. docs/minimap.md, "How it is drawn".
// Places and sizes are parts of the lower screen as the original counts them, from the map's upper left corner; whoever draws them may put them anywhere, in any size.
#pragma once
#include <utility>
#include <vector>

#include "game/base/string_id.h"
#include "game/math/vector2.h"
#include "game/menus/placement.h"
#include "game/menus/sprite_sheet.h"
#include "game/minimap/minimap.h"

namespace msr::game {

// One picture, out of the texture that all of them are on.
struct MapPicture {
    Vector2 m_place{0, 0};      // its upper left corner
    Vector2 m_size{0, 0};
    SpriteFrame m_part;         // of the texture
    Color m_color{1, 1, 1, 1};
    bool m_is_her = false;      // ours alone: the mark of where she is
    bool m_is_light = false;    // it is added to what is below
    bool m_is_plain = false;    // only its color, without the texture
    const MinimapSign* m_sign = nullptr;   // ours alone: whose picture it is, or the light over it
};

inline constexpr const char* kMapTexture = "gui/textures/texturehud.bctex";
inline constexpr Vector2 kMapSquare{0.03125f, 0x1.5553fp-5f};   // CMinimap +0x17C, 10 pixels each way

// `progress`: 1 once a square that lights up is done. `is_steady`: it isn't one of which nothing was known before the Scan Pulse. @ 0x001AF148
Color square_color(const MinimapCell& cell, float progress, bool is_steady);
// Where on the texture the square's picture is. @ 0x001AEFE0
Vector2 square_part(const Minimap& map, const MinimapCell& cell, bool is_steady);
// Of the ways in a square that a block hid. In 0x001AF310
Color ways_color(const Minimap& map, const MinimapCell& cell, const Color& of_square);
// Where a square is, and a picture of that size in its middle. In 0x001BD3D0, 0x0016A954
Vector2 square_place(const MinimapData& map, const MinimapSquare& square);
Vector2 in_the_middle(const Vector2& of_square, const Vector2& size);
// Where a sign is whose picture has that size: doors stand at the side, elevators reach out of their square. In 0x001CBC24
Vector2 sign_place(const MinimapData& map, const MinimapSquare& square, const MinimapSign& sign, const Vector2& size);
// The color of a sign: its square's, unless one before it in the square has no picture. The original goes no further there, and the rest stay as they were made. In 0x001AF310
Color sign_color(const MinimapSquare& square, const MinimapSign& sign, const Color& of_square);
// Her own mark's, which comes and goes. In 0x00511B24
Color her_mark_color(float seconds);
Vector2 her_mark_place(const MinimapData& map, int32_t column, int32_t row);   // in 0x00506F30
// How far the Scan Pulse reaches: nine squares each way, about her, or where the last wave went out from. In 0x00508C7C
Vector2 pulse_place(const Minimap& map);
inline constexpr Vector2 kPulseSize{0.28125f, 0.375f};
Vector2 size_of_sign(const StringId& picture);    // a square's without that picture
// The signs of abilities that lie there yet, each with a light over it: four at most, as the original has four. @ 0x001CEFCC, 0x001CF27C
std::vector<std::pair<const MinimapSquare*, const MinimapSign*>> glowing_signs(const MinimapScenario& map);
inline constexpr Vector2 kGlowFromSign{-0.034375f, -0x1.7776c4p-5f};   // 0x00756254
// What flashes about a seal, a husk or a marked Metroid: larger and fainter, and then from the start, by its seconds. In 0x0018F484, 0x0018F6FC
enum class Flash { kHusk, kSeal, kMetroid };
float flash_share(float seconds);                 // how far it is, from 0 to 1
Color flash_color(float seconds, Flash of);      // green about a husk, red about a Metroid
Vector2 flash_size(float seconds);
inline constexpr Vector2 kHuskSize{0.025f, 0.033333f};   // of its picture, which is there while that flashes; so is a Metroid's. @ 0x00755E98
Vector2 flash_place(const Vector2& of_sign, const Vector2& size);
// One of the player's pins, by its kind: half a square above its own, for its tip to be in the middle. @ 0x0018D000
Color pin_color(uint8_t kind);
Vector2 pin_place(const MinimapData& map, int32_t column, int32_t row);
inline constexpr Vector2 kPinSize{0.03125f, 0x1.5553fp-5f};
inline constexpr const char* kPinPicture = "Marker_A";       // 0x00707BE8

// All of the map that is shown. `seconds` moves her mark. Empty
// without a map. @ 0x0016A454, 0x0016A700, 0x0016A954
std::vector<MapPicture> map_pictures(const Minimap& map, float seconds);

}  // namespace msr::game
