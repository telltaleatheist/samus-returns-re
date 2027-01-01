// What we draw beside the fonts' own letters: the cross, the circle, the square and the triangle of a PlayStation gamepad, and letters that the game never had. docs/texts.md, "The four shapes".
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "game/graphics/texture_units.h"
#include "game/resource/graphics_resource.h"

namespace msr::text {

// One character each, in this order. The game's texts have none of them, and those of a text of ours end before (kOwnSigns).
inline constexpr char16_t kShapes = 0xE040;
enum Shape : int { kCross, kCircle, kSquare, kTriangle, kShapeCount };

// The menus' font for signs has them (Fonts). Without them the buttons' names are words.
inline bool g_has_shapes = false;

// A copy of a font's texture with the four in a corner that the original leaves empty, and below it room for more letters if any are asked for (more_letters.h).
class SheetWithShapes {
 public:
    explicit SheetWithShapes(const resource::FontFile& font);
    ~SheetWithShapes();
    SheetWithShapes(const SheetWithShapes&) = delete;
    SheetWithShapes& operator=(const SheetWithShapes&) = delete;

    // Null when that corner isn't empty, or the texture is of another kind.
    const game::Texture* texture() const { return texels_.empty() ? nullptr : &texture_; }
    const std::array<resource::FontFile::Glyph, kShapeCount>& glyphs() const { return glyphs_; }

    // Draws what that font lacks of them, as its own letters are. The fonts that share the texture each have their own.
    void add_letters(const resource::FontFile& font);
    using Letters = std::vector<std::pair<char16_t, resource::FontFile::Glyph>>;   // by character
    const Letters& letters_of(const resource::FontFile& font) const;
    const std::u16string& lacking() const { return lacking_; }                     // those that couldn't be drawn

 private:
    std::vector<uint8_t> texels_;
    game::Texture texture_{};
    std::array<resource::FontFile::Glyph, kShapeCount> glyphs_{};
    std::unordered_map<const resource::FontFile*, Letters> letters_;
    std::u16string lacking_;
    uint32_t across_ = 0, down_ = 0, row_ = 0;   // where the next letter goes, and how high its row is
};

}  // namespace msr::text
