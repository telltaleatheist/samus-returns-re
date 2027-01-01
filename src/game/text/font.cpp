#include "game/text/font.h"

#include <algorithm>

#include "crt/arm_float.h"

namespace msr::text {

Font::Font(const resource::FontFile* file, const SheetWithShapes* shapes) : file_(file) {
    if (!file)
        return;
    if (shapes && !shapes->texture())
        shapes = nullptr;
    const float width = static_cast<float>(shapes ? shapes->texture()->m_width : file->texture_width());
    const float height = static_cast<float>(shapes ? shapes->texture()->m_height : file->texture_height());
    glyphs_.reserve(file->glyphs().size());
    for (const resource::FontFile::Glyph& from : file->glyphs()) {
        const bool first = glyphs_.empty();
        if (first || base_ < from.y)
            base_ = from.y;
        // Against the base as it is by now, so the order of the glyphs counts. A height below 0 is kept as a large one.
        const auto bottom = static_cast<int16_t>(base_ - from.y + static_cast<int16_t>(from.height));
        if (first || line_height_ < bottom)
            line_height_ = static_cast<uint16_t>(bottom);
        glyphs_.push_back({static_cast<float>(from.width), static_cast<float>(from.height), static_cast<float>(from.u) / width,
                           static_cast<float>(from.v) / height, static_cast<float>(from.x), static_cast<float>(from.y), static_cast<float>(from.advance)});
    }
    if (file->line_height() > 0)
        line_height_ = static_cast<uint16_t>(file->line_height());
    if (!shapes)
        return;
    shapes_ = shapes, first_shape_ = static_cast<uint32_t>(glyphs_.size());
    const auto add = [&](const resource::FontFile::Glyph& from) {
        glyphs_.push_back({static_cast<float>(from.width), static_cast<float>(from.height), static_cast<float>(from.u) / width,
                           static_cast<float>(from.v) / height, static_cast<float>(from.x), static_cast<float>(from.y), static_cast<float>(from.advance)});
    };
    for (const resource::FontFile::Glyph& from : shapes->glyphs())
        add(from);
    for (const auto& [character, from] : shapes->letters_of(*file))
        letters_.push_back(character), add(from);
}

uint32_t Font::letter_of(char16_t character) const {
    const auto found = std::ranges::lower_bound(letters_, character);
    return found == letters_.end() || *found != character ? 0 : first_shape_ + kShapeCount + static_cast<uint32_t>(found - letters_.begin());
}

uint32_t Font::width_of(char16_t character) const {
    const Glyph* const one = glyph(glyph_of(character));
    return one ? static_cast<uint32_t>(one->advance) : 0;
}

uint32_t Font::bottom_of(char16_t character) const {
    const Glyph* const one = glyph(glyph_of(character));
    return crt::to_u32(base() - (one ? one->y : 0) + (one ? one->height : line_height()));
}

}  // namespace msr::text
