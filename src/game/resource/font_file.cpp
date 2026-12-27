// A font's file and its table of characters: apart from the other graphics files, so that a test can put a font of its own in their place.
#include <algorithm>
#include <cstring>

#include "game/resource/graphics_resource.h"

namespace msr::resource {

namespace {
// How many of `count` entries lie in the file. FIX (A): the original takes the file's word.
size_t entries_there(file::Bytes bytes, uint32_t at, uint32_t count, size_t size) {
    return at < bytes.size() ? std::min<size_t>(count, (bytes.size() - at) / size) : 0;
}
}  // namespace

GlyphTable::GlyphTable(file::Bytes bytes) {
    uint32_t header[4];
    if (bytes.size() < sizeof header)   // FIX (A)
        return;
    std::memcpy(header, bytes.data(), sizeof header);
    const uint32_t at = header[3];
    const size_t count = entries_there(bytes, at, header[2], 8);
    for (size_t i = 0; i < count; ++i) {
        uint16_t character;
        uint32_t glyph;
        std::memcpy(&character, bytes.data() + at + 8 * i, sizeof character);
        std::memcpy(&glyph, bytes.data() + at + 8 * i + 4, sizeof glyph);
        glyphs_.emplace(character, glyph);   // of two for one character the first stays
    }
}

uint32_t GlyphTable::glyph(char16_t character) const {
    const auto found = glyphs_.find(character);
    return found == glyphs_.end() ? 0 : found->second;
}

FontFile::FontFile(GraphicsResource* resource) {
    const file::Bytes bytes = resource->bytes();
    uint32_t header[10];
    if (bytes.size() < sizeof header)   // FIX (A)
        return;
    std::memcpy(header, bytes.data(), sizeof header);
    // FIX (bug): the original destroys this texture itself, right after its resource did (0x54DE84). docs/texts.md, "Fonts".
    const auto* const texture = dynamic_cast<GraphicsResource*>(resource->hold(name_at(bytes, header[2]), Group::Graphics, kAsAsked));
    const auto* const table = dynamic_cast<GraphicsResource*>(resource->hold(name_at(bytes, header[9]), Group::Graphics, kAsAsked));
    texture_ = texture && texture->texture_file() ? texture->texture_file()->texture() : nullptr;
    table_ = table ? table->glyph_table() : nullptr;   // FIX (A): the original reads through null, or takes any other type for a table
    texture_width_ = header[3];
    texture_height_ = header[4];
    size_ = static_cast<uint16_t>(header[5]);
    line_height_ = static_cast<int>(header[6]);
    glyphs_.resize(entries_there(bytes, header[8], header[7], sizeof(Glyph)));
    if (!glyphs_.empty())
        std::memcpy(glyphs_.data(), bytes.data() + header[8], glyphs_.size() * sizeof(Glyph));
}

}  // namespace msr::resource
