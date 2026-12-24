#include "game/graphics/texture_pool.h"

#include <algorithm>
#include <cstring>

#include "game/graphics/draw.h"

namespace msr::game {

TexturePool g_texture_pool;

namespace {

// All of a CTPK's first record but its name and time.
struct Picture {
    uint32_t offset, format;
    uint16_t width, height;
    uint8_t sizes;
    uint64_t bytes;   // what its sizes take, by its format
};

template <typename T>
T read(std::span<const uint8_t> from, size_t at) {
    T value;
    std::memcpy(&value, from.data() + at, sizeof value);
    return value;
}

// 0x0010599C, 0x001059E6: the texels start where the header's and the record's offsets say together.
bool find_picture(std::span<const uint8_t> pictures, Picture* out) {
    constexpr size_t kHeader = 0x20, kRecord = 0x20;
    constexpr uint8_t kBits[14] = {32, 24, 16, 16, 16, 16, 16, 8, 8, 8, 4, 4, 4, 8};
    if (pictures.size() < kHeader + kRecord || read<uint16_t>(pictures, 6) == 0)
        return false;
    const auto record = pictures.subspan(kHeader, kRecord);
    const uint64_t offset = uint64_t(read<uint32_t>(pictures, 8)) + read<uint32_t>(record, 8);
    *out = {static_cast<uint32_t>(offset), read<uint32_t>(record, 0xC), read<uint16_t>(record, 0x10), read<uint16_t>(record, 0x12), record[0x14], 0};
    const uint8_t bits = kBits[chip_texture_format(static_cast<int>(out->format))];
    for (int i = 0; i < std::clamp<int>(out->sizes, 1, 16); ++i)
        out->bytes += (uint64_t(out->width >> i) * uint64_t(out->height >> i) * bits + 7) / 8;
    // FIX (A): the original takes the file's word for all of it.
    return offset + out->bytes <= pictures.size();
}

}  // namespace

void TexturePool::restart() {
    for (uint32_t i = 0; i < kMost; ++i) {
        records_[i] = {};
        records_[i].m_place = -1;
        order_[i] = &records_[i];
    }
    used_ = 0;
}

const Texture* TexturePool::make(std::span<const uint8_t> pictures) {
    Picture picture;
    if (used_ >= kMost || !find_picture(pictures, &picture))
        return nullptr;
    Texture* const texture = order_[used_];
    texture->m_format = static_cast<int32_t>(picture.format);
    texture->m_width = picture.width;
    texture->m_height = picture.height;
    texture->m_sizes = picture.sizes;
    texture->m_texels = pictures.data() + picture.offset;
    texture->m_place = static_cast<int32_t>(used_++);
    return texture;
}

void TexturePool::destroy(const Texture* texture) {
    if (!texture || used_ == 0 || static_cast<uint32_t>(texture->m_place) >= kMost)
        return;
    const auto place = static_cast<uint32_t>(texture->m_place);
    Texture* const gone = order_[place];
    if (const uint8_t* const texels = gone->m_texels) {
        // FIX (A): the original leaves the address with the units, and a draw would read what the memory holds by then.
        forget_texels(texels);
        for (gfx::TextureUnit& told : g_told.textures)
            if (told.texels == texels)
                told.texels = nullptr;
        if (g_renderer)
            g_renderer->texture_changed(texels);
    }
    gone->m_texels = nullptr;
    Texture* const last = order_[--used_];
    order_[place] = last;
    last->m_place = static_cast<int32_t>(place);
    order_[used_] = gone;
}

}  // namespace msr::game
