#include "game/resource/graphics_resource.h"

#include <cstring>
#include <string>

#include "game/resource/model.h"
#include "game/resource/model_file.h"
#include "game/resource/particle_file.h"

namespace msr::resource {

StringId name_at(file::Bytes bytes, uint32_t at) {
    if (at == 0 || at >= bytes.size())
        return StringId();
    const auto* const text = reinterpret_cast<const char*>(bytes.data() + at);
    return StringId(std::string(text, strnlen(text, bytes.size() - at)).c_str());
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
    name_ = name_at(bytes, name);
}

TextureFile::~TextureFile() { game::g_texture_pool.destroy(texture_); }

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
        else if (type_ == GraphicsType::Particles)
            particles_ = std::make_unique<Particles>(this);
    }
    return texture_file_ || font_file_ || glyph_table_ || model_ || animation_ || camera_animation_ || lights_ || particles_;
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
        particles_.reset();
    }
    return true;
}

Resource* make_graphics_resource(file::FilePtr file, const StringId& name, uint8_t) { return new GraphicsResource(std::move(file), name); }

}  // namespace msr::resource
