// How a label's text is laid out: broken into lines and pages, with small pictures in the lines. docs/texts.md, "Labels".
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "game/math/vector2.h"
#include "game/text/font.h"

namespace msr::text {

// One of a scene's stages: how a length in its pixels becomes a part of its width or height, and back.
struct StageScale {
    float m_width = 1.0f;         // the stage's +0x1C
    float m_across = 1.0f;        // the stage's +0x20
    float m_height = 1.0f;        // the stage's +0x24
    float m_down = 1.0f;          // the stage's +0x28
    Vector2 m_unit{1, 1};   // the manager's +0xE90, for all stages

    Vector2 parts(const Vector2& pixels) const;   // @ 0x001E2F44
    Vector2 pixels(const Vector2& parts) const;   // @ 0x0044BCF4, whole ones
};

// What a layout asks about a label's font and pictures.
class LabelParts {
 public:
    virtual ~LabelParts() = default;
    virtual uint32_t width_of(char16_t character) const = 0;                          // Font::width_of
    virtual uint32_t bottom_of(char16_t character) const = 0;                         // Font::bottom_of
    virtual std::optional<Vector2> picture(const std::string& name) const = 0;  // its size in pixels. 0x001C9F5C, 0x001CD850
};

struct LabelSettings {
    std::string m_pictures_end;       // +0x134, or the "other" of the font's name: what a picture's name may end in
    float m_width = 0;                // the widest a line may be, in parts of the stage: +0x150, or the label's own width
    uint32_t m_lines_per_page = 0;    // +0x154
    int32_t m_line_height = -1;       // +0x158, in pixels; below 0: the font's
    int32_t m_align = 0;              // +0x15C, 1: in the middle, 2: to the right
    bool m_marks = false;             // +0x181: | and @ mean something
    int32_t m_lines_shown = -1;       // +0x188, below 0: as many as the label is high
    int32_t m_least_width = -1;       // +0x18C, of a character, in pixels
};

// A picture in a line. +0x2C and +0x30 aren't kept: the drawn picture itself.
struct LabelMark {
    enum Kind : int32_t { kNamed = 0, kNumbered = 1 };
    Kind m_kind;                  // +0x00
    std::string m_name;           // +0x04
    uint8_t m_number = 0;         // +0x18, of kNumbered
    uint16_t m_code = 0;          // +0x1A, of kNumbered: the hexadecimal number after the digit
    Vector2 m_position;     // +0x1C
    float m_shift = 0;            // +0x24, by the alignment, in parts of the label
    float m_scale = -1.0f;        // +0x28, the number after a colon; below 0: none given
};

struct LabelLine {
    // The text, with room for what isn't a character: a 9 and the pixels to leave free. A character of 1 to 8 stays before
    // the one it was given for.
    std::u16string m_text;        // +0x04
    float m_width = 0;            // +0x18
    Vector2 m_position;     // +0x1C
    float m_shift = 0;            // +0x24, by the alignment
    std::vector<LabelMark> m_marks;   // +0x2C
};

struct LabelPage {
    float m_width = 0;            // +0x00
    float m_height = 0;           // +0x04
    std::vector<LabelLine> m_lines;   // +0x0C
};

std::vector<LabelPage> lay_out(std::u16string_view text, const LabelSettings& label, const StageScale& stage, const LabelParts& parts);   // @ 0x0050098C
// `width`: the label's own, scaled by `scale`.
void align(LabelPage& page, int32_t how, float width, float scale);                                                  // @ 0x00503524
int32_t lines_shown(const LabelSettings& label, float height, const StageScale& stage, const LabelParts& parts);     // @ 0x0050343C

// Calls `seen` for each glyph that a text item makes of a text, with what comes before the character: 0, or a 1 to 9 that belongs to it.
template <class Seen>
void for_each_glyph(std::u16string_view text, Seen seen) {
    char16_t before = 0;
    for (const char16_t c : text) {
        const bool leads = before == 0 && c >= 1 && c <= 9;
        if (!leads) seen(before, c);
        before = leads ? c : 0;
    }
}
// How many glyphs a text item makes of a text.
int32_t glyphs_in(std::u16string_view text);                      // in 0x005855F4
// In pixels. After a 9 the next character is itself a width.
uint32_t width_in(std::u16string_view text, const Font& font);    // @ 0x005E0964

}  // namespace msr::text
