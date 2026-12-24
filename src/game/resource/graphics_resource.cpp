#include "game/resource/graphics_resource.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace msr::resource {

namespace {
int refused = 0;
}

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
    if (name != 0 && name < bytes.size()) {
        const auto* const text = reinterpret_cast<const char*>(bytes.data() + name);
        name_ = StringId(std::string(text, strnlen(text, bytes.size() - name)).c_str());
    }
}

TextureFile::~TextureFile() { game::g_texture_pool.destroy(texture_); }

GraphicsResource::GraphicsResource(file::FilePtr file, const StringId& name) : Resource(std::move(file), name), type_(graphics_type_of(bytes())) {}

bool GraphicsResource::prepare(const StringId& name) {
    Resource::prepare(name);
    if (uses() == 1 && type_ == GraphicsType::Texture)
        texture_file_ = std::make_unique<TextureFile>(bytes());
    return texture_file_ != nullptr;
}

bool GraphicsResource::release() {
    Resource::release();
    if (uses() == 0)
        texture_file_.reset();
    return true;
}

Resource* make_graphics_resource(file::FilePtr file, const StringId& name, uint8_t) {
    auto made = std::make_unique<GraphicsResource>(std::move(file), name);
    switch (made->type()) {
        case GraphicsType::Shader:
        case GraphicsType::Texture:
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
