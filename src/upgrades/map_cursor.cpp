#include "upgrades/map_cursor.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string_view>
#include <utility>

#include "game/engine/game_object.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/minimap/minimap_drawing.h"
#include "game/text/fonts.h"
#include "game/text/texts.h"

namespace msr {

using namespace game;

std::function<std::u16string(const std::string&)> g_map_words;

namespace {

using Does = MapCursor::Row::Does;

constexpr int kPushed = 77;                          // half of the way that a stick goes
constexpr float kStepsASecond = 30, kFirstWait = 8;  // steps until a direction that is held goes on by itself
constexpr const char* kPickSound = "gui/hud_pin_pick.wav";           // of 0x007555B4
constexpr const char* kMarkSound = "gui/hud_pin_mark.wav";           // of 0x007555B8
constexpr const char* kEraseSound = "gui/hud_pin_erase.wav";         // of 0x007555BC
constexpr const char* kEraseAllSound = "gui/hud_pin_eraseall.wav";   // of 0x007555C0
constexpr const char* kBackSound = "gui/hud_back.wav";               // of 0x00755564
constexpr Color kGold{1, 0.85f, 0.2f, 1}, kGrey{0.7f, 0.75f, 0.8f, 1}, kPale{0.7f, 0.85f, 0.95f, 1};

MinimapScenario* map() { return g_minimap ? g_minimap->m_shown : nullptr; }
int way_of(uint32_t held, uint32_t up, uint32_t down, int stick) { return held & up || stick >= kPushed ? 1 : held & down || stick <= -kPushed ? -1 : 0; }

std::u16string of_game(std::u16string_view key) {
    std::u16string text = text::g_texts ? text::g_texts->with_keys(key) : std::u16string();
    std::ranges::replace(text, u'|', u' ');
    return text;
}
std::u16string of_ours(const std::string& key) { return g_map_words ? g_map_words(key) : std::u16string(); }

}  // namespace

bool is_her_map(const Minimap& map) { return g_game && map.m_shown && map.m_shown == const_cast<Minimap&>(map).find(GameObject::blackboard_section_of(g_game->m_scenario)); }

void MapCursor::open(const MapSquares& known, const PadSample& pad) {
    list_.clear();
    asks_ = false;
    go_to_her(known);
    held_before_ = pad.held;
    across_before_ = up_before_ = 0;
    waits_ = true;
}

void MapCursor::go_to_her(const MapSquares& known) {
    const bool is_hers = g_minimap && is_her_map(*g_minimap);
    column_ = is_hers ? g_minimap->her_column() : -1, row_ = is_hers ? g_minimap->her_row() : -1;
    if (column_ < known.left || column_ > known.right || row_ < known.bottom || row_ > known.top) column_ = (known.left + known.right) / 2, row_ = (known.bottom + known.top) / 2;
}

bool MapCursor::step(const MapSquares& known, const PadSample& pad, bool cancelled) {
    const uint32_t pressed = pad.held & ~std::exchange(held_before_, pad.held);
    int across = way_of(pad.held, kButtonRight, kButtonLeft, pad.x), up = way_of(pad.held, kButtonUp, kButtonDown, pad.y);
    const int fast_across = way_of(0, 0, 0, pad.second_x), fast_up = way_of(0, 0, 0, pad.second_y);
    const bool is_fast = list_.empty() && (fast_across || fast_up);
    if (is_fast) across = fast_across, up = fast_up;
    waits_ = waits_ && (across || up);
    if (waits_) across = up = 0;
    const bool is_new = across != across_before_ || up != up_before_;
    across_before_ = across, up_before_ = up;
    int moves = 0;
    if (is_new) {
        moves = 1, to_next_ = kFirstWait;
    } else if ((across || up) && --to_next_ <= 0) {
        moves = 1, to_next_ += kStepsASecond / float(is_fast ? fast_ : squares_a_second_);
    }
    if (cancelled) {
        if (list_.empty()) return false;
        play_menu_sound(kBackSound);
        list_ = asks_ ? rows() : std::vector<Row>();
        if (std::exchange(asks_, false)) chosen_ = list_.size() - 1;     // where that was asked for
    } else if (pressed & kButtonA) {
        if (!list_.empty()) {
            choose(list_[chosen_]);
        } else if (has_choice()) {
            play_menu_sound(kPickSound);
            list_ = rows();
            const uint8_t kind = map()->pin_at(column_, row_) & 0x80 ? map()->pin_at(column_, row_) : last_kind_;
            chosen_ = size_t(std::ranges::find(list_, kind, &Row::kind) - list_.begin());
            if (!list_[chosen_].can_be) move_in_list(1);
        }
    } else if (moves && !list_.empty()) {
        if (up) move_in_list(-up);
    } else if (moves) {
        column_ += across, row_ += up;
    }
    column_ = std::clamp(column_, known.left, known.right), row_ = std::clamp(row_, known.bottom, known.top);
    return true;
}

void MapCursor::move_in_list(int way) {
    for (size_t i = 0; i < list_.size(); ++i) {
        chosen_ = (chosen_ + list_.size() + size_t(way)) % list_.size();
        if (list_[chosen_].can_be) return;
    }
}

std::vector<MapCursor::Row> MapCursor::rows() const {
    MinimapScenario* const its = map();
    if (!its) return {};
    const bool there = its->pin_at(column_, row_) & 0x80;
    const int32_t free = its->count_free_pins();
    std::vector<Row> all;
    for (const uint8_t kind : MinimapScenario::kPinKinds) all.push_back({Does::kPin, kind, there || (free > 0 && its->can_hold_pin(column_, row_))});
    if (there) all.push_back({Does::kRemove});
    if (free < int32_t(MinimapScenario::kPins)) all.push_back({Does::kRemoveAll});
    return all;
}

bool MapCursor::has_choice() const { return std::ranges::any_of(rows(), &Row::can_be); }

std::u16string MapCursor::signs() const {
    MinimapScenario* const its = map();
    std::vector<std::string> keys;
    if (its && is_her_map(*g_minimap) && g_minimap->her_column() == column_ && g_minimap->her_row() == row_) keys.emplace_back("#GUI_LEGEND_SAMUS");
    const MinimapCell* const cell = its ? its->cell(column_, row_) : nullptr;
    if (cell && cell->m_square && cell->m_state & (MinimapCell::kBeenThere | MinimapCell::kScanned))
        for (const MinimapSign& sign : cell->m_square->m_signs)
            if (const char* const key = sign.m_has_picture && sign.m_is_shown ? legend_text_of(sign.m_shows) : nullptr; key && std::ranges::find(keys, key) == keys.end()) keys.emplace_back(key);
    std::u16string all;
    for (const std::string& each : keys) all += (all.empty() ? u"" : u", ") + of_game(std::u16string(each.begin(), each.end()));
    return all;
}

void MapCursor::choose(const Row& row) {
    MinimapScenario& its = *map();
    const Row chosen = row;                          // it goes with the list
    switch (chosen.does) {
        case Does::kPin:
            last_kind_ = chosen.kind;
            if (its.pin_at(column_, row_) != chosen.kind) {
                if (its.pin_at(column_, row_) & 0x80) its.remove_pin(column_, row_);
                its.add_pin(column_, row_, chosen.kind);
            }
            play_menu_sound(kMarkSound);
            break;
        case Does::kRemove:
            its.remove_pin(column_, row_);
            play_menu_sound(kEraseSound);
            break;
        case Does::kRemoveAll:
            play_menu_sound(kPickSound);
            asks_ = true;
            list_ = {{Does::kYes}, {Does::kNo}};
            chosen_ = 1;
            return;
        case Does::kYes:
            its.remove_pins();
            play_menu_sound(kEraseAllSound);
            break;
        case Does::kNo: play_menu_sound(kBackSound); break;
    }
    asks_ = false;
    list_.clear();
}

void MapCursor::draw(gfx::Renderer& renderer, const ViewRect& at, float x, float y, float square, float bottom, float row_height, float light, const Texture& map_texture, int height) const {
    const float line = std::max(2.0f, std::round(square / 8)), side = square + 4 * line;
    Color color = has_choice() ? kGold : kGrey;
    color.a = light;
    Panel frame(at);
    const auto add_frame = [&](float left, float top, float wide, float high, float thick, const Color& its) {
        frame.add(left, top, wide, thick, {}, its), frame.add(left, top + high - thick, wide, thick, {}, its);
        frame.add(left, top + thick, thick, high - 2 * thick, {}, its), frame.add(left + wide - thick, top + thick, thick, high - 2 * thick, {}, its);
    };
    add_frame(x - 2 * line, y - 2 * line, side, side, line, color);
    const text::Font* const font = !list_.empty() && text::g_fonts && text::g_texts ? text::g_fonts->get(0, "digital_medium") : nullptr;
    if (!font || !map()) return frame.draw(renderer, nullptr, height);

    const float size = row_height * 0.6f, room = row_height * 0.4f, icon = row_height * 0.8f;
    std::u16string head = of_game(asks_ ? u"#GUI_MARKERS_EDITOR_REMOVE_ALL" : u"#GUI_MARKERS_EDITOR_TITLE");
    if (!asks_) {
        const std::string left = std::to_string(map()->count_free_pins());
        head += u"  x" + std::u16string(left.begin(), left.end());
    }
    std::vector<std::u16string> texts;
    float wide = Panel::width_of(*font, head, size);
    for (const Row& each : list_) {
        const auto number = std::ranges::find(MinimapScenario::kPinKinds, each.kind) - MinimapScenario::kPinKinds.begin() + 1;
        texts.push_back(each.does == Does::kPin         ? of_ours("pin." + std::to_string(number))
                        : each.does == Does::kRemove    ? of_ours("remove")
                        : each.does == Does::kRemoveAll ? of_game(u"#GUI_MARKERS_EDITOR_REMOVE_ALL_TITLE")
                                                        : of_game(each.does == Does::kYes ? u"#GUI_YES" : u"#GUI_NO"));
        wide = std::max(wide, Panel::width_of(*font, texts.back(), size) + icon + room);
    }
    wide = std::round(wide + 2 * room);
    const float high = std::round(row_height * (float(list_.size()) + 1.2f));
    // To the right of the square, or to its left where there is no room, and always within the map's place.
    float left = x + square + 3 * line;
    if (left + wide > float(at.width)) left = x - 3 * line - wide;
    left = std::round(std::clamp(left, 0.0f, std::max(0.0f, float(at.width) - wide)));
    const float top = std::round(std::clamp(y - row_height, 0.0f, std::max(0.0f, bottom - high)));
    const auto top_of = [&](size_t which) { return top + row_height * (float(which) + 1.1f); };
    frame.add(left, top, wide, high, {}, {kDarkGround.r, kDarkGround.g, kDarkGround.b, 0.95f});
    frame.add(left, top_of(chosen_), wide, row_height, {}, {0.2f, 0.45f, 0.6f, 0.8f});
    add_frame(left, top, wide, high, std::max(1.0f, std::round(line / 2)), {0.35f, 0.62f, 0.78f, 1});
    frame.draw(renderer, nullptr, height);

    Panel pins(at), words(at);
    words.add_text(*font, head, left + wide / 2, top + row_height * 0.25f, size, kPale);
    static const String kPin(kPinPicture);
    const SpriteItem* const picture = sprite_sheets().item(kPin);
    for (size_t i = 0; i < list_.size(); ++i) {
        const float shown = list_[i].can_be ? 1 : 0.3f;
        Color its = pin_color(list_[i].kind);
        its.a = shown;
        if (picture && list_[i].does == Does::kPin) pins.add(left + room, top_of(i) + (row_height - icon) / 2, icon, icon, *picture->m_frames.begin(), its);
        const float from = asks_ ? left : left + room + icon;
        words.add_text(*font, texts[i], asks_ ? left + wide / 2 : from + room / 2 + Panel::width_of(*font, texts[i], size) / 2, top_of(i) + row_height * 0.2f, size, {1, 1, 1, shown});
    }
    pins.draw(renderer, &map_texture, height);
    words.draw_text(renderer, *font, height);
}

void MapCursor::draw_words(gfx::Renderer& renderer, const ViewRect& at, float strip, int height, const std::u16string& lit, float cut) const {
    const text::Font* const font = text::g_fonts && text::g_texts ? text::g_fonts->get(0, "digital_medium") : nullptr;
    if (!font || !map()) return;
    const float top = float(at.height) - strip, middle = float(at.width) / 2;
    Panel ground(at, cut);                           // an elevator's shaft may reach there
    ground.add(0, top, float(at.width), strip, {}, {kDarkGround.r, kDarkGround.g, kDarkGround.b, 0.9f});
    ground.draw(renderer, nullptr, height);
    Panel words(at);
    const float size = strip * 0.28f;
    words.add_text(*font, signs(), middle, top + strip * 0.07f, size, {1, 1, 1, 1});
    words.add_text(*font, lit, strip * 0.2f + Panel::width_of(*font, lit, size) / 2, top + strip * 0.07f, size, kGold);
    words.add_text(*font, of_ours("help"), middle, top + strip * 0.42f, strip * 0.22f, kPale);
    words.add_text(*font, of_ours("help_more"), middle, top + strip * 0.7f, strip * 0.22f, kPale);
    words.draw_text(renderer, *font, height);
}

}  // namespace msr
