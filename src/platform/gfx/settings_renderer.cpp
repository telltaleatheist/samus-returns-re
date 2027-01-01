#include "platform/gfx/settings_renderer.h"

#include "platform/gfx/texture_decoder.h"

namespace msr::gfx {

SettingsRenderer::~SettingsRenderer() {
    for (const auto& [key, texture] : textures_)
        card_->forget_texture(texture);
    for (const auto& [key, copy] : copies_)
        card_->forget_picture(copy.picture);
    for (const Copy& copy : between_)
        if (copy.picture >= 0) card_->forget_picture(copy.picture);
}

namespace {

// A picture of so many points that is only copied to and read, as fine as is asked for. What it had is kept if it was another size.
template <typename Copy>
bool fit_copy(GraphicsCard& card, Copy* copy, int width, int height, int times) {
    if (copy->picture < 0) {
        copy->picture = card.make_copy(width * times, height * times);
        if (copy->picture < 0) return false;
    } else if (copy->times != times || copy->width != width || copy->height != height) {
        if (!card.resize_picture(copy->picture, width * times, height * times)) return false;
    }
    copy->width = width, copy->height = height, copy->times = times;
    return true;
}

template <typename Copy>
Rect all_of(const Copy& copy) { return {0, 0, copy.width * copy.times, copy.height * copy.times}; }

}  // namespace

// Down to one pixel for each point, never to less than half at once, as a pixel is made of four at most. So each has its share, and what is made of it is as wide on the screen as on the console.
bool SettingsRenderer::copy_smaller(const Copy& from, const Copy& to) {
    const Copy* last = &from;
    size_t step = 0;
    between_.reserve(8);   // `last` stays where it is
    while (last->times > 1) {
        const int times = (last->times + 1) / 2;
        if (step == between_.size()) between_.push_back({-1, 0, 0, 0});
        Copy& next = between_[step++];
        if (!fit_copy(*card_, &next, from.width, from.height, times) || !card_->copy(last->picture, all_of(*last), next.picture, all_of(next))) return false;
        last = &next;
    }
    return card_->copy(last->picture, all_of(*last), to.picture, all_of(to));
}

bool SettingsRenderer::copy_picture(const PictureCopy& what) {
    const auto from = copies_.find(what.from);
    if (what.from ? from == copies_.end() : top_ < 0) return false;
    const auto at = copies_.try_emplace(what.to, Copy{-1, 0, 0, 0}).first;
    Copy& to = at->second;
    if (!fit_copy(*card_, &to, what.width, what.height, what.from ? 1 : times_)) {
        if (to.picture < 0) copies_.erase(at);
        return false;
    }
    if (what.from) return copy_smaller(from->second, to);
    const Rect drawn = {0, 0, kAcross * times_, card_->height(top_)};
    return card_->copy(top_, drawn, to.picture, drawn);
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
        lent_[texels] = {texture};
}

void SettingsRenderer::read_as_finer(const void* texels, GraphicsCard::Texture texture, int sizes) {
    if (texture < 0)
        lent_.erase(texels);
    else
        lent_[texels] = {texture, sizes};
}

void SettingsRenderer::texture_changed(const void* texels) {
    Key first = {};
    std::get<0>(first) = texels;
    for (auto at = textures_.lower_bound(first); at != textures_.end() && std::get<0>(at->first) == texels; at = textures_.erase(at))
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
        out->texture = lent->second.texture;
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
    const int length = over ? kBottomLength : card_->height(target) / times_;
    ShaderDraw made = make_shader_draw(settings, draw, program_, uint32_t(length));
    if (over) keep_what_is_hidden(made.rules.blend);
    for (int i = 0; i < 3; ++i)
        if (const auto lent = read >> i & 1 ? lent_.find(settings.textures[i].texels) : lent_.end(); lent != lent_.end() && lent->second.finer_sizes) {
            Look& look = made.looks[i];
            look.up = look.down = SDL_GPU_FILTER_LINEAR;
            look.between_sizes = false, look.first_size = 0, look.last_size = uint8_t(lent->second.finer_sizes - 1);
        }
    const float larger = over ? float(card_->height(target)) / kBottomLength : float(times_);
    for (float* const each : {&made.viewport.x, &made.viewport.y, &made.viewport.w, &made.viewport.h}) *each *= larger;
    card_->draw(target, made, sources) ? ++drawn_ : (++failed_, ++refused_);
}

void SettingsRenderer::clear(const ScreenClear& what) {
    const GraphicsCard::Picture target = what.touch_screen ? touch_ : top_;
    if (target < 0 || !card_->clear(target, {what.color, what.depth, {what.rgba[0], what.rgba[1], what.rgba[2], sees_through_ && what.touch_screen ? 0 : what.rgba[3]}, what.to_depth}))
        ++failed_;
}

}  // namespace msr::gfx
