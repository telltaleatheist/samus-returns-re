#include "game/menus/sprite.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "crt/arm_float.h"
#include "game/base/small_letters.h"
#include "game/math/unit.h"
#include "game/menus/label.h"
#include "game/menus/label_items.h"
#include "game/menus/menu_calls.h"
#include "game/menus/stage.h"
#include "game/reflection/declare.h"

namespace msr::game {

using crt::canonical;

constinit CClass CSprite::s_class = a_class<CSprite, CDisplayObject>("CSprite");
void CSprite::declare(Declare<CSprite>&) {}

namespace {

template <size_t N> std::optional<int32_t> number_of(const String& name, const char* const (&names)[N]) {
    for (size_t i = 0; i < N; ++i)
        if (name == names[i]) return static_cast<int32_t>(i);
    return std::nullopt;
}

constexpr const char* kBlendings[] = {"AlphaBlend", "Additive"};        // 0x007621C0
constexpr const char* kFits[] = {"Scale", "Ini", "Center", "End"};      // 0x007621F8

}  // namespace

CSprite::~CSprite() { hold(nullptr); }

void CSprite::start() {
    CDisplayObject::start();
    m_frame = {0, 0, 1, 1, 0};
    m_texture.set("");
    m_scale_repeats = m_flipped_across = m_flipped_down = m_smooth = m_per_eye = false;
    m_shown_to = 0;
    m_blending = Blending::kAlphaBlend;
    m_turning = 0;
    m_second_color = true;
    set_autosize(true);
    m_picture_changes |= kPictureChanged;
}

void CSprite::on_take_apart() { stop_drawing(); }

void CSprite::stop_drawing() {
    if (m_drawn) take_off(m_drawn, items::stage_of(*m_drawn));
    m_drawn = nullptr;
    if (m_button) m_button->hide();
}

void CSprite::redraw() {
    CDisplayObject::redraw();
    show();
}

void CSprite::show() {
    const Placement& now = on_stage();
    if (now.m_enabled && now.m_in_tree) {
        if (!m_drawn || m_picture_changes & kTextureChanged) make_drawn();
        if (m_drawn) {
            items::set_shown(*m_drawn, now.m_enabled && now.m_visible && now.m_color.a > 0.0f && !(m_button && m_button->is_text()));
            if (m_autosize && (m_changes & kSizeChanged || m_picture_changes & kFrameChanged)) {
                fit_size();
                bring_up_to_date();   // which is what `now` stands for
            }
            place_drawn(now);
            if (m_changes & kColorChanged) {
                const Color& c = now.m_color;
                items::set_color(*m_drawn, m_second_color ? on_screen(c) : Color{unit(c.r), unit(c.g), unit(c.b), unit(c.a)});
            }
            if (m_changes & (kSizeChanged | kScaleChanged) || m_picture_changes & kFrameChanged) show_frame(now);
            if (m_button) m_button->show(now, m_order == 0x7FFFFFFF ? m_order_in_tree : m_order);
        }
        order_is_known();
    } else {
        stop_drawing();
    }
    redrawn();
}

void CSprite::make_drawn() {
    stop_drawing();
    if (!m_picture && *m_picture_name.c_str()) set_picture(sprite_sheets().item(m_picture_name));   // its sheet may have come since
    const int32_t stage = on_stage().m_stage;
    if (stage == Placement::kParentsStage || !(m_own_texture || *m_texture.c_str())) return;
    m_drawn = put_picture_on(stage, m_own_texture ? "" : in_small_letters(m_texture.c_str()).c_str());
    if (!m_drawn) return;
    if (m_own_texture) items::set_texture(*m_drawn, *m_own_texture);
    items::set_blending(*m_drawn, static_cast<int32_t>(m_blending));
    items::set_smooth(*m_drawn, m_smooth);
    items::set_turning(*m_drawn, m_turning);
    items::set_second_color(*m_drawn, m_second_color);
    items::set_per_eye(*m_drawn, m_per_eye);
    items::set_shown_to(*m_drawn, m_shown_to);
    items::set_beside(*m_drawn, m_beside);
    m_picture_changes |= kPictureChanged;
    m_changes = kAllChanged;
}

void CSprite::place_drawn(const Placement& now) {
    const float angle = canonical(m_frame.angle + now.m_angle);
    if (m_changes & (kPlaceChanged | kSizeChanged | kDepthChanged | kScaleChanged)) {
        const Vector2 size{canonical(now.m_size.x * now.m_scale.x), canonical(now.m_size.y * now.m_scale.y)};
        const Vector2 half{canonical(size.x * 0.5f), canonical(size.y * 0.5f)};
        Vector2 middle = now.origin_in({1, 1});
        if (angle == 0.0f) {
            middle = at_whole_pixels(now.m_stage, middle);
            middle = {canonical(middle.x + half.x), canonical(middle.y + half.y)};
        } else {
            const Vector2 from_origin = down_in_heights(now.m_stage, turned(down_in_widths(now.m_stage, half), angle));
            middle = {canonical(middle.x + from_origin.x), canonical(middle.y + from_origin.y)};
        }
        items::set_place(*m_drawn, in_camera(now.m_stage, at_half_pixels(now.m_stage, middle)), now.m_depth);
        if (m_changes & (kSizeChanged | kScaleChanged)) items::set_size(*m_drawn, down_in_widths(now.m_stage, at_whole_pixels(now.m_stage, size)));
    }
    if (m_changes & kAngleChanged) items::set_angle(*m_drawn, -angle);
}

namespace {

// Which part of the frame shows, one way, when the picture isn't stretched to its widget.
void cut(CSprite::Fit fit, float whole, float ratio, float& from, float& size) {
    if (fit == CSprite::Fit::kScale) return;
    size = canonical(size * ratio);
    if (fit == CSprite::Fit::kCenter) from = canonical(from + (whole - size) * 0.5f);
    if (fit == CSprite::Fit::kEnd) from = canonical((whole - size) + from);
}

}  // namespace

void CSprite::show_frame(const Placement& now) {
    const SpriteItem* const other = m_button ? m_button->other_picture() : nullptr;
    const SpriteFrame whole = other ? *other->m_frames.begin() : m_frame;
    SpriteFrame part = whole;
    if (m_fit_across != Fit::kScale || m_fit_down != Fit::kScale) {
        const Vector2 picture = picture_size(now.m_stage);
        cut(m_fit_across, whole.width, canonical(now.m_size.x * now.m_scale.x / picture.x), part.u, part.width);
        cut(m_fit_down, whole.height, canonical(now.m_size.y * now.m_scale.y / picture.y), part.v, part.height);
    }
    if (m_scale_repeats) {
        part.width = canonical(part.width * m_own.m_scale.x);
        part.height = canonical(part.height * m_own.m_scale.y);
    }
    // A flipped picture is always the whole frame, whatever was cut or repeated.
    if (m_flipped_across) {
        part.u = canonical(whole.u + whole.width);
        part.width = -whole.width;
    }
    if (m_flipped_down) {
        part.v = canonical(whole.v + whole.height);
        part.height = -whole.height;
    }
    items::set_frame(*m_drawn, part);
}

void CSprite::order_is_known() {
    CDisplayObject::order_is_known();
    if (m_drawn) items::set_order(*m_drawn, m_order == 0x7FFFFFFF ? m_order_in_tree : m_order);
}

void CSprite::v3C(const void* picture) {
    if (m_picture == picture) let_go();
}

void CSprite::let_go() { set_picture(nullptr); }

void CSprite::stage_changed() {
    CDisplayObject::stage_changed();
    m_picture_changes = kPictureChanged;
}

void CSprite::redrawn() {
    CDisplayObject::redrawn();
    m_picture_changes = 0;
}

void CSprite::buttons_changed() {
    if (!m_button) return;
    m_button->read();
    picture_changed(kFrameChanged);
}

void CSprite::fit_size() { set_size(picture_size(on_stage().m_stage)); }

// FIX (A): a picture that was taken off its sheet stays until no sprite has it. The original keeps the pointer to it.
void CSprite::hold(SpriteItem* picture) {
    if (picture) picture->hold();
    if (m_picture) m_picture->let_go();
    m_picture = picture;
}

void CSprite::set_picture(SpriteItem* picture) {
    hold(picture);
    m_button = picture ? button_sign(picture->m_name) : nullptr;   // FIX (A): the player has other buttons
    if (!picture) {
        m_picture_name.clear();
        stop_drawing();
        set_texture(m_picture_name);
        return;
    }
    m_picture_name = picture->m_name;
    set_texture(picture->m_sheet->m_name);
    set_frame(*picture->m_frames.begin());
}

void CSprite::set_picture(const String& name) {
    if (m_picture && m_picture_name == name.c_str()) return;
    set_picture(*name.c_str() ? sprite_sheets().item(name) : nullptr);
}

void CSprite::set_texture(const String& name) {
    if (m_texture == name.c_str()) return;
    m_texture = name;
    picture_changed(kTextureChanged);
}

void CSprite::show_own(const Texture* texture) {
    m_own_texture = texture;
    picture_changed(kTextureChanged);
}

void CSprite::set_frame(const SpriteFrame& frame) {
    m_frame = frame;
    picture_changed(kFrameChanged);
}

void CSprite::picture_changed(uint32_t changes) {
    m_picture_changes |= changes;
    needs_redraw();
}

Vector2 CSprite::picture_size(int32_t stage) const {
    if (stage == 0x7FFFFFFF) return {0, 0};
    Vector2 pixels{0, 0};
    if (m_picture) {   // of its first frame, whichever is shown
        pixels = m_picture->size();
    } else if (m_drawn) {
        const Vector2 texture = items::texture_size(*m_drawn);
        if (texture.x > 0 && texture.y > 0) pixels = {canonical(texture.x * m_frame.width), canonical(texture.y * m_frame.height)};
    }
    return scale_of(stage).parts(pixels);
}

bool CSprite::set_property(uint32_t name, bool value) {
    const auto put = [&](bool& place) {
        place = value;
        picture_changed(kFrameChanged);
        return true;
    };
    switch (name) {
        case "FlipX"_name: return put(m_flipped_across);
        case "FlipY"_name: return put(m_flipped_down);
        case "SpriteScaleTilesTexture"_name: return put(m_scale_repeats);
        default: return CDisplayObject::set_property(name, value);
    }
}

// These don't say that the frame changed, so the new number is drawn only once something else says so.
bool CSprite::set_property(uint32_t name, float value) {
    const auto put = [&](float& place) {
        place = value;
        needs_redraw();
        return true;
    };
    switch (name) {
        case "UOffset"_name: return put(m_frame.u);
        case "VOffset"_name: return put(m_frame.v);
        case "UScale"_name: return put(m_frame.width);
        case "VScale"_name: return put(m_frame.height);
        case "UVAngleOffset"_name: return put(m_frame.angle);
        default: return CDisplayObject::set_property(name, value);
    }
}

bool CSprite::set_property(uint32_t name, const String& value) {
    const auto put = [&](Fit& place) {   // as with the numbers above, this doesn't say that the frame changed
        if (const std::optional<int32_t> fit = number_of(value, kFits)) {
            place = static_cast<Fit>(*fit);
            needs_redraw();
        }
        return true;
    };
    switch (name) {
        case "SpriteSheetItem"_name:   // an empty name leaves the picture there is, one that no sheet has takes it away
            if (*value.c_str()) set_picture(value);
            return true;
        case "Image"_name: set_texture(value); return true;
        case "BlendMode"_name: {
            const std::optional<int32_t> blending = number_of(value, kBlendings);
            if (blending) set_blending(static_cast<Blending>(*blending));
            return true;
        }
        case "USelMode"_name: return put(m_fit_across);
        case "VSelMode"_name: return put(m_fit_down);
        default: return CDisplayObject::set_property(name, value);
    }
}

CallAnswer CSprite::call(uint32_t name, const CallArguments* arguments) {
    const char* letters;
    switch (name) {
        case "GetSpriteImageLocalScale"_name:
        case "ReleaseSprite2D"_name: letters = ""; break;
        case "PlayUVAnimation"_name: letters = "ffb"; break;
        case "SetAutoRotateVelocity"_name: letters = "f"; break;
        default: return CDisplayObject::call(name, arguments);
    }
    if (!arguments) return WhatIsOnTop{};
    if (!arguments->are(letters)) return NoAnswer{};
    switch (name) {
        case "GetSpriteImageLocalScale"_name: return picture_size(on_stage().m_stage);
        case "ReleaseSprite2D"_name:   // the picture stays known: only what is drawn goes
            set_texture(String(""));
            stop_drawing();
            break;
        case "PlayUVAnimation"_name: frames().start(arguments->number(0), arguments->number(1), arguments->yes(2)); break;
        case "SetAutoRotateVelocity"_name:
            m_turning = arguments->number(0);
            if (m_drawn) items::set_turning(*m_drawn, m_turning);
            break;
    }
    return NoAnswer{};
}

void CSprite::set_smooth(bool smooth) {
    if (m_smooth == smooth) return;
    m_smooth = smooth;
    if (m_drawn) items::set_smooth(*m_drawn, smooth);
}

void CSprite::set_shown_to(int32_t shown_to) {
    if (m_shown_to == shown_to) return;
    m_shown_to = shown_to;
    if (m_drawn) items::set_shown_to(*m_drawn, shown_to);
}

void CSprite::set_per_eye(bool per_eye) {
    if (m_per_eye == per_eye) return;
    m_per_eye = per_eye;
    if (m_drawn) items::set_per_eye(*m_drawn, per_eye);
}

void CSprite::set_blending(Blending blending) {
    if (m_blending == blending) return;
    m_blending = blending;
    if (m_drawn) items::set_blending(*m_drawn, static_cast<int32_t>(blending));
}

void CSprite::set_second_color(bool used) {
    if (m_second_color == used) return;
    m_second_color = used;
    if (m_drawn) items::set_second_color(*m_drawn, used);
}

FramesEffect& CSprite::frames() {
    if (Effect* const there = effect(FramesEffect::kName)) return static_cast<FramesEffect&>(*there);
    auto* const made = new FramesEffect(*this);
    keep(*made);
    return *made;
}

const StringId FramesEffect::kName{"UVAnimFX"};
FramesEffect::~FramesEffect() = default;
const StringId& FramesEffect::name() const { return kName; }
bool FramesEffect::is_over() const { return !m_is_running; }

void FramesEffect::start(float from, float frames_per_second, bool over_and_over) {
    m_over_and_over = over_and_over;
    m_is_running = true;
    m_shown = -1;
    m_frames_per_second = frames_per_second;
    m_time = from;
    const SpriteItem* const picture = m_sprite->m_picture;
    if (from > 0.0f && picture)
        m_time = canonical(std::fmod(from, canonical(static_cast<float>(picture->m_frames.size()) / frames_per_second)));
}

void FramesEffect::step(float seconds) {
    const SpriteItem* const picture = m_sprite->m_picture;
    if (!m_is_running || !picture) return;
    const uint32_t count = picture->m_frames.size();
    m_time = canonical(m_time + canonical(m_speed * seconds));
    const float length = canonical(static_cast<float>(count) / m_frames_per_second);
    const uint32_t now = std::min(crt::to_u32(canonical(m_time * m_frames_per_second)), count - 1);
    if (m_shown < 0 || static_cast<uint32_t>(m_shown) != now) {
        m_shown = static_cast<int32_t>(now);
        m_sprite->set_frame(picture->m_frames.begin()[now]);
    }
    if (!(length <= m_time)) return;
    if (m_over_and_over)
        m_time = canonical(m_time - length);
    else
        m_is_running = false;
}

}  // namespace msr::game
