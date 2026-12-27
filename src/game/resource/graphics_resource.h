// What the renderer makes of a loaded file: a texture, a font, a glyph table, a model, its animation, a camera's or lights so far. docs/resources.md, "Graphics resources".
#pragma once
#include <memory>
#include <unordered_map>
#include <vector>

#include "game/graphics/texture_pool.h"
#include "game/resource/resource_manager.h"

namespace msr::resource {

class AnimationFile;
class CameraAnimationFile;
class LightFile;
class Model;
class Particles;

// By the file's first four letters, in the original's numbers.
enum class GraphicsType : uint8_t {
    Model = 0,            // MMDL
    Shader = 1,           // MSHD
    ModelAnimation = 2,   // MANM
    Texture = 3,          // MTXT
    CameraAnimation = 4,  // MCAN
    Font = 5,             // MFNT
    Particles = 6,        // MPSY
    Lights = 7,           // MLTG
    GlyphTable = 8,       // MUCT
    None = 9,
};
GraphicsType graphics_type_of(file::Bytes bytes);   // in 0x171F58

// A texture's file (MTXT): a header with a CTPK in it.
class TextureFile {
 public:
    explicit TextureFile(file::Bytes bytes);            // 0x550764, 0x55067C
    ~TextureFile();                                     // 0x55079C
    TextureFile(const TextureFile&) = delete;
    TextureFile& operator=(const TextureFile&) = delete;

    const game::Texture* texture() const { return texture_; }   // null: the file has none, or 512 are loaded
    uint32_t version() const { return version_; }
    uint32_t format() const { return format_; }                 // the file's own number, not the chip's
    uint32_t width() const { return width_; }
    uint32_t height() const { return height_; }
    uint32_t sizes() const { return sizes_; }
    const StringId& name() const { return name_; }

 private:
    // +0x00 not kept, 1 byte: whether it is made
    const game::Texture* texture_ = nullptr;   // +0x04
    uint32_t version_ = 0;                     // +0x08
    uint32_t format_ = 0;                      // +0x0C
    uint32_t width_ = 0;                       // +0x10
    uint32_t height_ = 0;                      // +0x14
    uint32_t sizes_ = 0;                       // +0x18
    StringId name_;                            // +0x1C
    // +0x20 not kept, 8 bytes: the file's bytes and the resource
};

// The text at an offset of the file's; none at 0 or past the end.
StringId name_at(file::Bytes bytes, uint32_t at);

// Which glyph of a font a character has (MUCT).
class GlyphTable {
 public:
    explicit GlyphTable(file::Bytes bytes);                     // 0x550DC8, 0x550BA0
    uint32_t glyph(char16_t character) const;                   // 0x5DEF44: 0 for one that isn't there
    size_t count() const { return glyphs_.size(); }

 private:
    // +0x00 not kept, 12 bytes: whether it is made, the file's bytes and the resource
    std::unordered_map<char16_t, uint32_t> glyphs_;             // +0x0C
};

class GraphicsResource;

// A font's file (MFNT): where each glyph is in a texture. The texture and the glyph table are resources that the font's holds.
class FontFile {
 public:
    struct Glyph {
        uint16_t u, v, width, height;   // in the texture's pixels
        int16_t x, y;                   // from the pen to the glyph
        uint16_t advance;
    };

    explicit FontFile(GraphicsResource* resource);              // 0x54DE4C, 0x54DD5C

    const game::Texture* texture() const { return texture_; }
    uint32_t glyph(char16_t character) const { return table_ ? table_->glyph(character) : 0; }   // 0x5DEF3C
    uint32_t texture_width() const { return texture_width_; }
    uint32_t texture_height() const { return texture_height_; }
    uint16_t size() const { return size_; }                     // 0x5DEE2C
    int line_height() const { return line_height_; }            // 0x5DEDF4: 0 or less when the glyphs decide
    const std::vector<Glyph>& glyphs() const { return glyphs_; }

 private:
    // +0x00 not kept, 1 byte: whether it is made
    const game::Texture* texture_ = nullptr;   // +0x04
    // +0x08 not kept, 4 bytes: the file's bytes, whose parts follow
    uint32_t texture_width_ = 0;               // the file's +0x0C
    uint32_t texture_height_ = 0;              // the file's +0x10
    uint16_t size_ = 0;                        // the file's +0x14
    int line_height_ = 0;                      // the file's +0x18
    std::vector<Glyph> glyphs_;                // the file's +0x20, their number at +0x1C
    const GlyphTable* table_ = nullptr;        // +0x0C
    // +0x10 not kept, 4 bytes: the resource
};

// Vtable 0x6E77C4. What it makes is made at its first use and goes with its last, before the file does.
class GraphicsResource : public Resource {
 public:
    GraphicsResource(file::FilePtr file, const StringId& name);   // 0x171F58

    ~GraphicsResource() override;

    bool prepare(const StringId& name) override;                  // 0x54D9F8
    bool release() override;                                      // 0x54D8FC

    GraphicsType type() const { return type_; }
    const TextureFile* texture_file() const { return texture_file_.get(); }
    const FontFile* font_file() const { return font_file_.get(); }
    const GlyphTable* glyph_table() const { return glyph_table_.get(); }
    const Model* model() const { return model_.get(); }
    const AnimationFile* animation() const { return animation_.get(); }   // a model's
    const CameraAnimationFile* camera_animation() const { return camera_animation_.get(); }
    const LightFile* lights() const { return lights_.get(); }
    const Particles* particles() const { return particles_.get(); }

 private:
    std::unique_ptr<TextureFile> texture_file_;   // +0x30, the one for its type
    std::unique_ptr<FontFile> font_file_;
    std::unique_ptr<GlyphTable> glyph_table_;
    std::unique_ptr<Model> model_;
    std::unique_ptr<AnimationFile> animation_;
    std::unique_ptr<CameraAnimationFile> camera_animation_;
    std::unique_ptr<LightFile> lights_;
    std::unique_ptr<Particles> particles_;
    GraphicsType type_;                           // +0x34
};

// The renderer's maker (0x153918), for ResourceManager::set_maker. A shader gets the resource with its bytes, and nothing made of them.
Resource* make_graphics_resource(file::FilePtr file, const StringId& name, uint8_t kind);

}  // namespace msr::resource
