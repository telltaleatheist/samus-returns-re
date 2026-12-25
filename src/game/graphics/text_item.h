// A run of text as a flat pass draws it: four corners for each of its glyphs, cut from the font's texture. flat_items.h has
// what the drawing reads of it. docs/graphics.md, "Pictures and text".
#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "game/graphics/flat_items.h"
#include "game/graphics/scene_objects.h"
#include "game/math/vector2.h"
#include "game/menus/placement.h"
#include "game/text/font.h"

namespace msr::game {

class TextItem {
 public:
    TextItem();                                      // @ 0x00585670, 0x00585360, 0x00556804
    ~TextItem();
    TextItem(const TextItem&) = delete;
    TextItem& operator=(const TextItem&) = delete;

    void set_font(const text::Font& font);           // inline at 0x004FFD78
    void set_text(std::u16string_view text);         // @ 0x005855F4
    void set_glyphs_shown(int32_t count);            // @ 0x00556004, the first so many; below 0: all
    void set_blending(int32_t blending);             // @ 0x005850E8, 0: over what is there, 1: added to it
    void set_place(const Vector2& at, float depth);  // @ 0x0057EDD4, where the first line begins; the screen goes from -1 to 1
    void set_scale(const Vector2& scale);            // inline at 0x00500014
    void set_color(const Color& color);              // @ 0x00555E54
    void set_width_of_screen(uint32_t pixels);       // in 0x0057EEF4

    void fill();                                     // @ 0x0058544C, its corners and its place, if anything changed

    DrawnItem m_item;                // +0x00, +0x02, +0x04
    FlatText m_drawn;                // +0x44
    uint8_t m_outline = 0;           // +0xE8 of m_drawn; its drawing (0x0058B7D0) doesn't look at it

 private:
    void make_room();                // @ 0x005561EC
    void lay();                      // @ 0x00585138, 0x0055561C

    struct Glyph {
        Vector2 m_size;              // +0x80 of m_drawn
        Vector2 m_from_pen;          // +0x98
        float m_advance;             // +0xB0
    };

    ItemHolder m_holder;
    const text::Font* m_font = nullptr;    // +0x48
    Vector3 m_place{0, 0, 0};              // +0x4C
    Vector3 m_scale{0, 0, 1};              // +0x58
    std::u16string m_text;                 // +0x70
    float m_pixel = 1.0f;                  // +0x84, +0x88: across and down alike, so a glyph keeps its shape
    bool m_new_font = true;                // +0x95
    bool m_new_text = false;               // +0x96
    bool m_changed = true;                 // +0xD3 of what the scene has it by
    // Of m_drawn:
    uint32_t m_count = 0;                  // +0x14
    uint32_t m_room = 0;                   // +0x1C
    bool m_has_room = false;               // +0x70
    int32_t m_glyphs_shown = -1;           // +0xFC
    std::vector<float> m_corners;          // +0x74, two for each corner
    std::vector<float> m_on_texture;       // +0x78
    std::vector<float> m_colors;           // +0x7C, four for each
};

}  // namespace msr::game
