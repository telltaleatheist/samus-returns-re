// The cross, the circle, the square and the triangle of a PlayStation gamepad, drawn by us beside the font's own buttons. docs/texts.md, "The four shapes".
#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "game/graphics/texture_units.h"
#include "game/resource/graphics_resource.h"

namespace msr::text {

// One character each, in this order. The game's texts have none of them, and those of a text of ours end before (kOwnSigns).
inline constexpr char16_t kShapes = 0xE040;
enum Shape : int { kCross, kCircle, kSquare, kTriangle, kShapeCount };

// The menus' font for signs has them (Fonts). Without them the buttons' names are words.
inline bool g_has_shapes = false;

// A copy of a font's texture with the four in a corner that the original leaves empty.
class SheetWithShapes {
 public:
    explicit SheetWithShapes(const resource::FontFile& font);
    ~SheetWithShapes();
    SheetWithShapes(const SheetWithShapes&) = delete;
    SheetWithShapes& operator=(const SheetWithShapes&) = delete;

    // Null when that corner isn't empty, or the texture is of another kind.
    const game::Texture* texture() const { return texels_.empty() ? nullptr : &texture_; }
    const std::array<resource::FontFile::Glyph, kShapeCount>& glyphs() const { return glyphs_; }

 private:
    std::vector<uint8_t> texels_;
    game::Texture texture_{};
    std::array<resource::FontFile::Glyph, kShapeCount> glyphs_{};
};

}  // namespace msr::text
