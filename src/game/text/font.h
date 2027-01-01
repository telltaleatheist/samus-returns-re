// A font's measures: how large each glyph is, where it goes and how far the next one is. docs/texts.md, "Fonts".
#pragma once
#include <cstdint>
#include <vector>

#include "game/resource/graphics_resource.h"
#include "game/text/button_shapes.h"

namespace msr::text {

class Font {
 public:
    struct Glyph {
        float width, height;   // +0x60
        float u, v;            // +0x78, as parts of the texture
        float x, y;            // +0x90, from the pen to the glyph
        float advance;         // +0xA8
    };

    // `file` must outlive it. Null: a font with nothing in it.
    explicit Font(const resource::FontFile* file, const SheetWithShapes* shapes = nullptr);   // 0x57D10C, 0x584598

    uint32_t glyph_of(char16_t character) const {                  // 0x5E08AC
        if (shapes_ && character >= kShapes && character < kShapes + kShapeCount) return first_shape_ + (character - kShapes);   // FIX (A)
        const uint32_t its = file_ ? file_->glyph(character) : 0;
        return its || letters_.empty() ? its : letter_of(character);
    }
    // Null for a glyph the font hasn't got: a table may name any.
    const Glyph* glyph(uint32_t number) const { return number < glyphs_.size() ? &glyphs_[number] : nullptr; }
    size_t count() const { return glyphs_.size(); }                // +0x54
    const game::Texture* texture() const { return shapes_ ? shapes_->texture() : file_ ? file_->texture() : nullptr; }   // +0x48
    uint32_t texture_width() const { return shapes_ ? shapes_->texture()->m_width : file_ ? file_->texture_width() : 0; }         // +0x4C
    uint32_t texture_height() const { return shapes_ ? shapes_->texture()->m_height : file_ ? file_->texture_height() : 0; }       // +0x50
    float line_height() const { return line_height_; }             // +0x58, 0x5E0954
    float base() const { return base_; }                           // +0x5A, 0x5E08F4: from a line's top to where glyphs are placed from
    bool has_shapes() const { return shapes_; }
    const resource::FontFile* file() const { return file_; }
    int size() const { return file_ ? static_cast<int16_t>(file_->size()) : 0; }          // +0x5C and +0x5E

    uint32_t width_of(char16_t character) const;                   // 0x5E0358: its advance
    uint32_t bottom_of(char16_t character) const;                  // 0x5E0394: from the line's top

 private:
    uint32_t letter_of(char16_t character) const;                  // ours alone: 0 for one that wasn't asked for

    const resource::FontFile* file_;   // +0x44
    const SheetWithShapes* shapes_ = nullptr;
    uint32_t first_shape_ = 0;         // the number of their glyphs, which come after the file's
    std::vector<char16_t> letters_;    // ours alone: in order, whose glyphs come after those
    std::vector<Glyph> glyphs_;
    uint16_t line_height_ = 0;
    int16_t base_ = 0;
};

}  // namespace msr::text
