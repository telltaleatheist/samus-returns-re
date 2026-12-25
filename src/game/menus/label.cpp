#include "game/menus/label.h"

#include "crt/arm_float.h"
#include "game/math/unit.h"
#include "game/menus/menu_manager.h"
#include "game/menus/sprite_sheet.h"
#include "game/reflection/declare.h"
#include "game/text/fonts.h"
#include "game/text/texts.h"

namespace msr::game {

using crt::canonical;

constinit CClass CLabel::s_class = a_class<CLabel, CDisplayObject>("CLabel");

void CLabel::declare(Declare<CLabel>&) {}

namespace {

constexpr float kFullColor = 0.25f;         // at 0x006C841C: the screens show a quarter as full
constexpr float kPictureShade = 0.925f;     // at 0x005026F0
constexpr float kPictureDown = 0.008333f;   // at 0x005026EC: a pixel, half of the screen being 1

// FIX (A): one without a size for a number that no stage has, where the original reads through null.
text::StageScale scale_of(int32_t number) {
    const MenuStage* const stage = g_menus->stage(number);
    if (!stage) return {0, 0, 0, 0, g_menus->m_screen_scale};
    return {stage->m_width, stage->m_pixel_width, stage->m_height, stage->m_pixel_height, g_menus->m_screen_scale};
}

// Its size in the sheet's pixels, by its first frame. in 0x001CD850: nothing for a sheet without a size
Vector2 size_of(SpriteItem& item) {
    const SpriteSheet& sheet = *item.m_sheet;
    if (!sheet.m_width || !sheet.m_height) return {0, 0};
    const SpriteFrame& frame = item.m_frames[0];
    return {canonical(frame.width * float(sheet.m_width)), canonical(frame.height * float(sheet.m_height))};
}

SpriteItem* item_of(const std::string& name) { return sprite_sheets().item(String(name.c_str())); }

struct FontAndSheets : text::LabelParts {
    const text::Font& m_font;
    explicit FontAndSheets(const text::Font& font) : m_font(font) {}
    uint32_t width_of(char16_t c) const override { return m_font.width_of(c); }
    uint32_t bottom_of(char16_t c) const override { return m_font.bottom_of(c); }
    std::optional<Vector2> picture(const std::string& name) const override {
        SpriteItem* const item = item_of(name);
        return item ? std::optional(size_of(*item)) : std::nullopt;
    }
};

// in 0x005855F4. A character of 1 to 9 belongs to the next one.
int32_t glyphs_in(std::u16string_view text) {
    int32_t count = 0;
    char16_t before = 0;
    for (const char16_t c : text) {
        const bool counts = before != 0 || c == 0 || c > 9;
        count += counts;
        before = counts ? 0 : c;
    }
    return count;
}

Color on_screen(const Color& c, float shade = 1.0f) {
    return {unit(canonical(c.r * shade * kFullColor)), unit(canonical(c.g * shade * kFullColor)), unit(canonical(c.b * shade * kFullColor)),
            unit(canonical(c.a * kFullColor))};
}

}  // namespace

CLabel::~CLabel() = default;   // its items go with take_apart()

void CLabel::start() {
    CDisplayObject::start();
    m_autosize = true;
    m_text.clear();
    m_given.clear();
    m_needs_layout = true;
    m_layout.m_align = 1;
    m_layout.m_width = 0.95f;
    m_keeps_width = false;
    m_layout.m_lines_per_page = 1000;
    m_page = -1;
    m_has_look = false;
    m_layout.m_marks = true;
    m_layout.m_pictures_end.clear();
    m_font_name.set("digital_hefty");
    m_layout.m_least_width = -1;
    m_glyphs = 0;
    m_glyphs_shown = -1;
    m_centered = false;
}

void CLabel::on_take_apart() { free_pages(); }

void CLabel::redraw() {
    CDisplayObject::redraw();
    if (!m_needs_layout)
        place_items();
    else
        show_now(true);
}

void CLabel::show_now(bool only_if_on) {
    if (!font()) return;
    lay_out(only_if_on);
    place_items();
}

void CLabel::order_is_known() {
    CDisplayObject::order_is_known();
    const int32_t order = m_order == INT32_MAX ? m_order_in_tree : m_order;
    for (const auto& page : m_lines)
        for (const Line& line : page) {
            if (line.m_item) items::set_order(*line.m_item, order);
            for (PictureItem* const picture : line.m_pictures)
                if (picture) items::set_order(*picture, order);
        }
}

void CLabel::v3C(const void*) { look_up_again(); }

void CLabel::look_up_again() {
    free_pages();
    if (!m_given.empty() && !m_text.empty()) {
        const std::u16string given = std::move(m_given);
        m_given.clear();
        m_text.clear();
        set_text(given);
    }
    stage_changed();
}

void CLabel::stage_changed() {
    CDisplayObject::stage_changed();
    m_needs_layout = true;
}

// FIX (A): only for a page that is there. The original takes any above -1, and reads through null past the last.
void CLabel::fit_size() {
    if (m_page < 0 || uint32_t(m_page) >= m_pages.size()) return;
    const text::LabelPage& page = m_pages[uint32_t(m_page)];
    set_size({m_keeps_width ? m_own.m_size.x : page.m_width, page.m_height});
}

void CLabel::on_entered(const WidgetEvent& event) {
    CDisplayObject::on_entered(event);
    stage_changed();
}

void CLabel::on_left(const WidgetEvent& event) {
    free_pages();
    stage_changed();
    CDisplayObject::on_left(event);
}

void CLabel::set_text(const String& text) { set_text(text::widen({text.c_str(), size_t(text.length())})); }

// A text that comes out as the one that is there changes nothing, not even what was given.
void CLabel::set_text(const std::u16string& given) {
    if (given == m_given) return;
    std::u16string text = m_layout.m_marks && text::g_texts ? text::g_texts->with_keys(given) : given;
    if (text == m_text) return;
    m_text = std::move(text);
    m_given = given;
    stage_changed();
}

void CLabel::set_font(const String& name) {
    if (m_font_name == name.c_str()) return;
    if (name == "digital_medium")
        m_layout.m_line_height = 15;
    else if (name == "digital_hefty")
        m_layout.m_line_height = 16;
    else if (name == "digital_big")
        m_layout.m_line_height = 18;
    m_font_name = name;
    m_font = nullptr;
    stage_changed();
}

void CLabel::set_page(int32_t page) {
    if (page == m_page || page < 0 || uint32_t(page) >= m_pages.size()) return;
    m_page = page;
    m_glyphs = 0;
    m_glyphs_shown = -1;
    needs_redraw();
}

void CLabel::set_glyphs_shown(int32_t count) {
    if (count == m_glyphs_shown || count < 0 || count > m_glyphs) return;
    m_glyphs_shown = count;
    needs_redraw();
}

void CLabel::set_has_look(bool has) {
    m_has_look = has;
    needs_redraw();
}

void CLabel::set_align(int32_t align) {
    m_layout.m_align = align;
    needs_redraw();
}

void CLabel::set_centered(bool centered) {
    if (m_centered == centered) return;
    m_centered = centered;
    needs_redraw();
}

void CLabel::set_marks(bool marks) {
    m_layout.m_marks = marks;
    stage_changed();
}

const text::Font* CLabel::font() {
    if (!m_font) {
        const int32_t stage = on_stage().m_stage;
        if (stage != Placement::kParentsStage && m_font_name.length() && text::g_fonts) m_font = text::g_fonts->get(stage, m_font_name.c_str());
    }
    return m_font;
}

Vector2 CLabel::first_page_size() const { return m_pages.empty() ? Vector2{0, 0} : Vector2{m_pages[0].m_width, m_pages[0].m_height}; }

uint32_t CLabel::first_page_lines() const { return m_pages.empty() ? 0 : uint32_t(m_pages[0].m_lines.size()); }

void CLabel::free_pages() {
    for (const auto& page : m_lines)
        for (const Line& line : page) {
            items::delete_line(line.m_item, m_items_stage);
            for (PictureItem* const picture : line.m_pictures)
                if (picture) items::delete_picture(picture, m_items_stage);
        }
    m_lines.clear();
    m_pages.clear();
    m_page = -1;
}

void CLabel::lay_out(bool only_if_on) {
    free_pages();
    const Placement& now = on_stage();
    if ((only_if_on && !(now.m_enabled && now.m_in_tree)) || !font() || m_text.empty()) {
        m_needs_layout = false;
        return;
    }
    m_glyphs_shown = -1;
    m_glyphs = 0;
    if (now.m_stage == Placement::kParentsStage) return;
    text::LabelSettings settings = m_layout;
    if (!m_autosize && now.m_size.x > 0.0f && now.m_size.x < settings.m_width) settings.m_width = now.m_size.x;
    if (settings.m_pictures_end.empty())
        if (const text::Fonts::Named* const named = text::g_fonts->named(m_font_name.c_str())) settings.m_pictures_end = named->other;
    m_page = 0;
    m_pages = text::lay_out(m_text, settings, scale_of(now.m_stage), FontAndSheets(*m_font));
    make_items();
    m_first_line = 0;
    needs_redraw();
    if (m_autosize) fit_size();
    m_needs_layout = false;
}

void CLabel::make_items() {
    const int32_t stage = m_items_stage = on_stage().m_stage;
    const int32_t order = m_order == INT32_MAX ? m_order_in_tree : m_order;
    for (const text::LabelPage& page : m_pages)
        for (auto& lines = m_lines.emplace_back(); [[maybe_unused]] const text::LabelLine& line : page.m_lines)
            lines.push_back({.m_item = items::make_line(stage, *m_font), .m_glyphs = 0});
    for (size_t i = 0; i < m_pages.size(); ++i)
        for (size_t j = 0; j < m_lines[i].size(); ++j) {
            const text::LabelLine& from = m_pages[i].m_lines[j];
            Line& line = m_lines[i][j];
            if (!from.m_text.empty()) {
                line.m_glyphs = glyphs_in(from.m_text);
                if (line.m_item) items::set_text(*line.m_item, from.m_text);
            }
            for (const text::LabelMark& mark : from.m_marks) {
                // One by number never gets an item: 0x0044B534 asks 0x00449E60, which has none.
                SpriteItem* const item = mark.m_kind == text::LabelMark::kNamed ? item_of(mark.m_name) : nullptr;
                PictureItem* const picture = item ? items::make_picture(stage, item->m_sheet->m_name.c_str()) : nullptr;
                line.m_pictures.push_back(picture);
                if (!picture) continue;
                items::set_frame(*picture, item->m_frames[0]);
                items::set_angle(*picture, -item->m_frames[0].angle);
                items::set_size(*picture, down_in_widths(stage, at_whole_pixels(stage, scale_of(stage).parts(size_of(*item)))));
                items::set_blending(*picture, 1);
                items::set_shown(*picture, false);
                items::set_order(*picture, order - 1);
            }
        }
}

float CLabel::line_height() {
    const int32_t given = m_layout.m_line_height;
    return size_inside(scale_of(on_stage().m_stage).parts({0, given >= 0 ? float(given) : float(m_font->bottom_of(u' '))})).y;
}

void CLabel::place_items() {
    const Placement& now = on_stage();
    const bool all = m_glyphs_shown < 0;
    bool any = false;
    if (now.m_stage != Placement::kParentsStage && !m_pages.empty()) {
        if (uint32_t(m_page) < m_pages.size()) text::align(m_pages[uint32_t(m_page)], m_layout.m_align, now.m_size.x, now.m_scale.x);
        const auto lines_shown = uint32_t(text::lines_shown(m_layout, now.m_size.y, scale_of(now.m_stage), FontAndSheets(*m_font)));
        const text::Fonts::Named* const named = text::g_fonts->named(m_font_name.c_str());
        const float height = line_height();
        int32_t left = m_glyphs_shown;
        m_glyphs = 0;
        for (size_t i = 0; i < m_pages.size(); ++i) {
            const bool page_shows = now.m_enabled && now.m_visible && now.m_color.a > 0.0f && size_t(m_page) == i;
            float up = 0;
            for (uint32_t j = 0; j < m_lines[i].size(); ++j) {
                const text::LabelLine& from = m_pages[i].m_lines[j];
                Line& line = m_lines[i][j];
                if (j == m_first_line) up = -from.m_position.y;
                const bool shows = page_shows && j >= m_first_line && j < lines_shown + m_first_line;
                if (line.m_item) items::set_shown(*line.m_item, shows);
                if (!shows) {
                    for (PictureItem* const picture : line.m_pictures)
                        if (picture) items::set_shown(*picture, false);
                    continue;
                }
                any = true;
                m_glyphs += line.m_glyphs;
                const int32_t count = all ? line.m_glyphs : std::min(left, line.m_glyphs);
                if (!all) left -= count;
                if (m_centered)
                    if (const float room = canonical(m_own.m_size.y - m_pages[0].m_height); room > 0.0f) line.m_down = room * 0.5f;
                if (line.m_item) {
                    LineItem& item = *line.m_item;
                    items::set_glyphs_shown(item, count);
                    // FIX (A): 0 for a font without a name, where the original reads through null.
                    const uint32_t look = m_has_look && named ? named->value : 0;
                    items::set_look(item, look == 1 || look == 2 ? uint8_t(look) : 0);
                    items::set_blending(item, m_blending);
                    const Vector2 at = at_whole_pixels(now.m_stage, {canonical(now.m_position.x + from.m_position.x + from.m_shift),
                                                                     canonical(now.m_position.y + from.m_position.y + up)});
                    items::set_place(item, in_camera(now.m_stage, {at.x + 0.0f, canonical(at.y + line.m_down)}), now.m_depth, g_menus->m_screen_scale);
                    items::set_color(item, on_screen(now.m_color));
                }
                for (size_t k = 0; k < line.m_pictures.size(); ++k)
                    if (line.m_pictures[k]) place_picture(from.m_marks[k], *line.m_pictures[k], line, height);
            }
        }
        order_is_known();
    }
    if (any && all) m_glyphs_shown = m_glyphs;
    redrawn();
}

void CLabel::place_picture(const text::LabelMark& mark, PictureItem& picture, const Line& line, float line_height) {
    items::set_shown(picture, true);
    const Placement& now = on_stage();
    SpriteItem* const item = item_of(mark.m_name);
    if (!item) return;   // FIX (A): it was there when the text was laid out. The original goes on with what the picture had
    Placement place;
    const Vector2 whole = scale_of(now.m_stage).parts(size_of(*item));
    if (mark.m_scale >= 0.0f) place.m_scale = {canonical(place.m_scale.x * mark.m_scale), canonical(place.m_scale.y * mark.m_scale)};
    place.m_angle = item->m_frames[0].angle;
    const Vector2 size{canonical(whole.x * place.m_scale.x), canonical(whole.y * place.m_scale.y)};
    place.m_position = {canonical(mark.m_position.x / now.m_scale.x + mark.m_shift),
                        canonical(mark.m_position.y / now.m_scale.y + (line_height - size.y) * 0.5f + line.m_down)};
    combine(now, place, place, kAllChanged, kAllChanged);
    const Vector2 corner = at_whole_pixels(place.m_stage, place.m_position);
    const Vector2 at = in_camera(place.m_stage, {canonical(corner.x + size.x * 0.5f), canonical(corner.y + size.y * 0.5f)});
    items::set_place(picture, {at.x, canonical(at.y + kPictureDown)}, place.m_depth);
    items::set_angle(picture, -place.m_angle);
    if (mark.m_scale >= 0.0f) items::set_size(picture, down_in_widths(place.m_stage, at_whole_pixels(place.m_stage, size)));
    items::set_color(picture, on_screen(place.m_color, kPictureShade));
    items::set_shown(picture, place.m_visible);
}

}  // namespace msr::game
