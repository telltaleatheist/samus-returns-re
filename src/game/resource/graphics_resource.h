// What the renderer makes of a loaded file: a texture so far. docs/resources.md, "Graphics resources".
#pragma once
#include <memory>

#include "game/graphics/texture_pool.h"
#include "game/resource/resource_manager.h"

namespace msr::resource {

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

// Vtable 0x6E77C4. What it makes is made at its first use and goes with its last, before the file does.
class GraphicsResource : public Resource {
 public:
    GraphicsResource(file::FilePtr file, const StringId& name);   // 0x171F58

    bool prepare(const StringId& name) override;                  // 0x54D9F8
    bool release() override;                                      // 0x54D8FC

    GraphicsType type() const { return type_; }
    const TextureFile* texture_file() const { return texture_file_.get(); }

 private:
    std::unique_ptr<TextureFile> texture_file_;   // +0x30, for its type
    GraphicsType type_;                           // +0x34
};

// The renderer's maker (0x153918), for ResourceManager::set_maker. FIX (A): it answers null for a type that isn't ported,
// names the file on stderr and counts it. A shader gets the resource with its bytes, and nothing made of them.
Resource* make_graphics_resource(file::FilePtr file, const StringId& name, uint8_t kind);
int graphics_refused();

}  // namespace msr::resource
