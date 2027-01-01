#include "game/text/font.h"

#include "crt/arm_float.h"

namespace msr::text {

Font::Font(const resource::FontFile* file, const SheetWithShapes* shapes) : file_(file) {
    if (!file)
        return;
    const float width = static_cast<float>(file->texture_width()), height = static_cast<float>(file->texture_height());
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
    if (!shapes || !shapes->texture())
        return;
    shapes_ = shapes, first_shape_ = static_cast<uint32_t>(glyphs_.size());
    for (const resource::FontFile::Glyph& from : shapes->glyphs())
        glyphs_.push_back({static_cast<float>(from.width), static_cast<float>(from.height), static_cast<float>(from.u) / width,
                           static_cast<float>(from.v) / height, static_cast<float>(from.x), static_cast<float>(from.y), static_cast<float>(from.advance)});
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
