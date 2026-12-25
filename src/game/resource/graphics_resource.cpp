#include "game/resource/graphics_resource.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

#include "game/resource/model.h"
#include "game/resource/model_file.h"

namespace msr::resource {

namespace {
int refused = 0;

// The text at an offset of the file's; none at 0 or past the end.
StringId name_at(file::Bytes bytes, uint32_t at) {
    if (at == 0 || at >= bytes.size())
        return StringId();
    const auto* const text = reinterpret_cast<const char*>(bytes.data() + at);
    return StringId(std::string(text, strnlen(text, bytes.size() - at)).c_str());
}

// How many of `count` entries lie in the file. FIX (A): the original takes the file's word.
size_t entries_there(file::Bytes bytes, uint32_t at, uint32_t count, size_t size) {
    return at < bytes.size() ? std::min<size_t>(count, (bytes.size() - at) / size) : 0;
}
}  // namespace

GraphicsType graphics_type_of(file::Bytes bytes) {
    static constexpr char kLetters[9][5] = {"MMDL", "MSHD", "MANM", "MTXT", "MCAN", "MFNT", "MPSY", "MLTG", "MUCT"};
    for (int i = 0; i < 9; ++i)
        if (bytes.size() >= 4 && std::memcmp(bytes.data(), kLetters[i], 4) == 0)
            return static_cast<GraphicsType>(i);
    return GraphicsType::None;
}

TextureFile::TextureFile(file::Bytes bytes) {
    uint32_t header[8];
    if (bytes.size() < sizeof header)   // FIX (A): the original reads on
        return;
    std::memcpy(header, bytes.data(), sizeof header);
    const uint32_t name = header[6], pictures = header[7];
    if (pictures == 0 || pictures > bytes.size())
        return;
    // FIX (A): the original writes both offsets back as addresses, and undoes that at the end. Ours leaves the file alone.
    texture_ = game::g_texture_pool.make(bytes.subspan(pictures));
    version_ = header[1];
    format_ = header[2];
    width_ = header[3];
    height_ = header[4];
    sizes_ = header[5];
    name_ = name_at(bytes, name);
}

TextureFile::~TextureFile() { game::g_texture_pool.destroy(texture_); }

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

GraphicsResource::GraphicsResource(file::FilePtr file, const StringId& name) : Resource(std::move(file), name), type_(graphics_type_of(bytes())) {}

GraphicsResource::~GraphicsResource() = default;

bool GraphicsResource::prepare(const StringId& name) {
    Resource::prepare(name);
    if (uses() == 1) {
        if (type_ == GraphicsType::Texture)
            texture_file_ = std::make_unique<TextureFile>(bytes());
        else if (type_ == GraphicsType::Font)
            font_file_ = std::make_unique<FontFile>(this);
        else if (type_ == GraphicsType::GlyphTable)
            glyph_table_ = std::make_unique<GlyphTable>(bytes());
        else if (type_ == GraphicsType::Model)
            model_ = std::make_unique<Model>(this, name);
        else if (type_ == GraphicsType::ModelAnimation)
            animation_ = std::make_unique<AnimationFile>(bytes());
        else if (type_ == GraphicsType::CameraAnimation)
            camera_animation_ = std::make_unique<CameraAnimationFile>(bytes());
        else if (type_ == GraphicsType::Lights)
            lights_ = std::make_unique<LightFile>(bytes());
    }
    return texture_file_ || font_file_ || glyph_table_ || model_ || animation_ || camera_animation_ || lights_;
}

bool GraphicsResource::release() {
    Resource::release();
    if (uses() == 0) {
        texture_file_.reset();
        font_file_.reset();
        glyph_table_.reset();
        model_.reset();
        animation_.reset();
        camera_animation_.reset();
        lights_.reset();
    }
    return true;
}

Resource* make_graphics_resource(file::FilePtr file, const StringId& name, uint8_t) {
    auto made = std::make_unique<GraphicsResource>(std::move(file), name);
    switch (made->type()) {
        case GraphicsType::Shader:
        case GraphicsType::Texture:
        case GraphicsType::Font:
        case GraphicsType::GlyphTable:
        case GraphicsType::Model:
        case GraphicsType::ModelAnimation:
        case GraphicsType::CameraAnimation:
        case GraphicsType::Lights:
        case GraphicsType::None:
            return made.release();
        default:
            ++refused;
            std::fprintf(stderr, "Not loaded, as what it is made into isn't ported (type %d): %s\n", static_cast<int>(made->type()), name.c_str());
            return nullptr;
    }
}

int graphics_refused() { return refused; }

}  // namespace msr::resource
