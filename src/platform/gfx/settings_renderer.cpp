#include "platform/gfx/settings_renderer.h"

#include "platform/gfx/texture_decoder.h"

namespace msr::gfx {

namespace {

// The game's rule for colors stays; the alpha becomes how much of what is below is hidden, in place of whatever the console kept there.
void keep_what_is_hidden(SDL_GPUColorTargetBlendState& blend) {
    const SDL_GPUBlendFactor below = blend.dst_color_blendfactor;
    if (below == SDL_GPU_BLENDFACTOR_ZERO) return;   // all of it: the drawn one's own
    const bool hides = below == SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    blend.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    blend.src_alpha_blendfactor = hides ? SDL_GPU_BLENDFACTOR_ONE : SDL_GPU_BLENDFACTOR_ZERO;   // light that is added hides nothing
    blend.dst_alpha_blendfactor = hides ? SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA : SDL_GPU_BLENDFACTOR_ONE;
}

}  // namespace

SettingsRenderer::~SettingsRenderer() {
    for (const auto& [key, texture] : textures_)
        card_->forget_texture(texture);
    for (const auto& [key, copy] : copies_)
        card_->forget_picture(copy.picture);
}

bool SettingsRenderer::copy_picture(const PictureCopy& what) {
    const auto from = copies_.find(what.from);
    if (what.from ? from == copies_.end() : top_ < 0) return false;
    const auto [at, fresh] = copies_.try_emplace(what.to, Copy{-1, what.width, what.height});
    if (fresh && (at->second.picture = card_->make_picture(what.width, what.height)) < 0) {
        copies_.erase(at);
        return false;
    }
    const Copy& to = at->second;
    if (what.from) return card_->copy(from->second.picture, {0, 0, from->second.width, from->second.height}, to.picture, {0, 0, to.width, to.height});
    const int length = card_->height(top_);
    return card_->copy(top_, {0, 0, kAcross, length}, to.picture, {0, 0, kAcross, length});
}

void SettingsRenderer::read_as_picture(const void* texels, GraphicsCard::Picture picture) {
    if (picture < 0)
        pictures_.erase(texels);
    else
        pictures_[texels] = picture;
}

void SettingsRenderer::read_as_texture(const void* texels, GraphicsCard::Texture texture) {
    if (texture < 0)
        lent_.erase(texels);
    else
        lent_[texels] = texture;
}

void SettingsRenderer::texture_changed(const void* texels) {
    for (auto at = textures_.lower_bound(Key{texels, 0, 0, 0, 0}); at != textures_.end() && std::get<0>(at->first) == texels; at = textures_.erase(at))
        card_->forget_texture(at->second);
}

bool SettingsRenderer::find_source(const TextureUnit& unit, GraphicsCard::Source* out) {
    if (const auto picture = pictures_.find(unit.texels); picture != pictures_.end()) {
        out->picture = picture->second;
        return true;
    }
    if (const auto copy = copies_.find(unit.texels); copy != copies_.end()) {
        out->picture = copy->second.picture;
        return true;
    }
    if (const auto lent = lent_.find(unit.texels); lent != lent_.end()) {
        out->texture = lent->second;
        return true;
    }
    const auto [at, fresh] = textures_.try_emplace(Key{unit.texels, unit.format, unit.width, unit.height, unit.last_size}, -1);
    if (fresh) {
        // The sizes lie one after the other, the largest first.
        std::vector<uint8_t> rgba;
        const uint8_t* from = static_cast<const uint8_t*>(unit.texels);
        for (int size = 0; size <= unit.last_size; ++size) {
            const uint32_t width = uint32_t(unit.width) >> size, height = uint32_t(unit.height) >> size;
            const auto one = decode_texture(unit.format, width, height, from);
            rgba.insert(rgba.end(), one.begin(), one.end());
            from += texture_bytes(unit.format, width, height);
        }
        at->second = card_->make_texture(unit.width, unit.height, rgba.data(), unit.last_size + 1);
    }
    out->texture = at->second;
    if (out->texture < 0)
        textures_.erase(at);
    return out->texture >= 0;
}

void SettingsRenderer::tell_refused(const DrawSettings& settings) {
    const uint32_t read = textures_read(settings);
    for (int i = 0; i < 3; ++i) {
        const int size = read >> i & 1 ? unreadable_size(settings, i) : -1;
        if (size < 0) continue;
        const TextureUnit& unit = settings.textures[i];
        const RefusedTexture texture{uint32_t(unit.width) >> size, uint32_t(unit.height) >> size, unit.format, can_decode(unit.format, 8, 8)};
        if (refused_textures_.insert(texture).second && on_refused_texture) on_refused_texture(texture);
    }
}

void SettingsRenderer::draw(const DrawSettings& settings, const Draw& draw) {
    if (settings.changed & kProgram)
        program_ = find_program(settings.program);
    if (program_ == Program::kNone)
        ++unknown_programs_[settings.program ? settings.program : ""];
    const uint32_t missing = find_missing(settings, draw, program_);
    for (size_t i = 0; i < left_out_.size(); ++i)
        left_out_[i] += missing >> i & 1;
    if (missing) {
        ++refused_;
        if (missing & (1u << unsigned(Missing::kTextureFormat) | 1u << unsigned(Missing::kSmallerSizes))) tell_refused(settings);
        return;
    }
    GraphicsCard::Source sources[3];
    const uint32_t read = textures_read(settings);
    const GraphicsCard::Picture target = settings.touch_screen ? touch_ : top_;
    bool found = target >= 0;
    for (int i = 0; i < 3 && found; ++i)
        found = !(read >> i & 1) || find_source(settings.textures[i], &sources[i]);
    if (!found) {
        ++failed_, ++refused_;
        return;
    }
    const bool over = sees_through_ && settings.touch_screen;
    ShaderDraw made = make_shader_draw(settings, draw, program_, uint32_t(over ? kBottomLength : card_->height(target)));
    if (over) {
        keep_what_is_hidden(made.rules.blend);
        const float larger = float(card_->height(target)) / kBottomLength;
        for (float* const each : {&made.viewport.x, &made.viewport.y, &made.viewport.w, &made.viewport.h}) *each *= larger;
    }
    card_->draw(target, made, sources) ? ++drawn_ : (++failed_, ++refused_);
}

void SettingsRenderer::clear(const ScreenClear& what) {
    const GraphicsCard::Picture target = what.touch_screen ? touch_ : top_;
    if (target < 0 || !card_->clear(target, {what.color, what.depth, {what.rgba[0], what.rgba[1], what.rgba[2], sees_through_ && what.touch_screen ? 0 : what.rgba[3]}, what.to_depth}))
        ++failed_;
}

}  // namespace msr::gfx
