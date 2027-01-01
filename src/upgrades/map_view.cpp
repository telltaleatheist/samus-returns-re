#include "upgrades/map_view.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <set>
#include <string>
#include <utility>

#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/shader_list.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/world_map_areas.h"
#include "game/minimap/minimap_drawing.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/resource_manager.h"
#include "game/text/fonts.h"
#include "game/text/texts.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/life_component.h"
#include "game/world/sub_areas.h"
#include "game/world/usable_component.h"
#include "upgrades/one_view.h"

namespace msr {

using namespace game;

namespace {

constexpr int kNamesHeight = 14;                     // of the map's place, in percent, above it and below it as a station is chosen
constexpr int kWordsHeight = 15;                     // the same below it, for what is under the cursor and what the buttons do
constexpr float kStep = 1.0f / 30, kOriginalHeight = 240;
constexpr float kZoomStep = 1.3f;                    // so many times as large
constexpr int kZoomWait = 9, kZoomAgain = 6;         // steps until a zoom that is held goes on, and then from one to the next
constexpr int kNoneLitFor = 45;                      // steps
constexpr float kUnlit = 0.3f, kUnlitSquare = 0.6f;  // what is left of the other signs, and of all the rest but her mark, while one kind is lit

int part_of(int whole, int percent) { return static_cast<int>(std::lround(double(whole) * percent / 100)); }

// The part of the map that she knows, in squares from its upper left corner.
struct Known {
    float left = 1e9f, top = 1e9f, right = 0, bottom = 0;
};
Known known_of(const Minimap& map, const StationChoice::Station* station) {
    Known known;
    MinimapScenario& its = *map.m_shown;
    const auto add = [&](int32_t column, int32_t row) {
        const auto x = static_cast<float>(column), y = static_cast<float>(its.m_data.m_rows - row - 1);
        known = {std::min(known.left, x), std::min(known.top, y), std::max(known.right, x + 1), std::max(known.bottom, y + 1)};
    };
    for (int32_t row = 0; row < its.m_data.m_rows; ++row)
        for (int32_t column = 0; column < its.m_data.m_columns; ++column)
            if (const MinimapCell& cell = *its.cell(column, row); cell.m_square && cell.m_state & 3) add(column, row);
    if (map.her_column() >= 0 && is_her_map(map)) add(map.her_column(), map.her_row());
    if (map.m_mark_flashes_for >= 0) add(map.m_marked_in->m_column, map.m_marked_in->m_row);   // the Metroid finder's, mostly where she hasn't been
    if (station) add(station->column, station->row);
    return known;
}

Known known_or_all(const Minimap& map, const StationChoice::Station* station) {
    const Known known = known_of(map, station);
    return known.left > known.right ? Known{0, 0, float(map.m_shown->m_data.m_columns), float(map.m_shown->m_data.m_rows)} : known;
}

// The squares that the cursor can be on: those of the box around what she knows.
MapSquares squares_of(const Minimap& map) {
    const MinimapData& data = map.m_shown->m_data;
    const Known known = known_of(map, nullptr);
    if (known.left > known.right) return {0, data.m_columns - 1, 0, data.m_rows - 1};
    return {int32_t(known.left), int32_t(known.right) - 1, data.m_rows - int32_t(known.bottom), data.m_rows - int32_t(known.top) - 1};
}

// Where the map's middle is, in squares, for the one at `at` to be seen: in the middle of what is known, unless that is longer than the place.
float middle_of(float from, float to, float place, float at) {
    const float half = place / 2;
    return to - from <= place ? (from + to) / 2 : std::clamp(at + 0.5f, from + half, to - half);
}

// She plays a level that has a map, with nothing over it: no menu, no message that waits for an answer, no cutscene.
bool plays() {
    if (!g_game || !g_game->m_mode || g_game->m_mode->m_name != "INGAME" || g_game->m_scenario_is_loading || cutscene_is_playing()) return false;
    const auto* const menu = static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get());
    return menu && menu->m_state == CIngameMenu::kPlay && !menu->m_is_changing && !menu->m_message.m_is_open && g_minimap && g_minimap->m_shown && g_minimap->her_column() >= 0;
}

bool is_paused_by_start() {
    if (!g_game || !g_game->m_mode || g_game->m_mode->m_name != "MAP_MENU") return false;
    const auto* const menu = static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get());
    return menu && menu->m_state == CIngameMenu::kPause && !menu->m_is_changing && g_minimap && g_minimap->m_shown && g_minimap->her_column() >= 0;
}

bool is_black(const ScreenFade& fade) {
    const FadeColor& to = fade.m_rectangle->m_to;
    return fade.m_is_out && to.a > 0 && to.r + to.g + to.b == 0;     // one that never began is "out" too, and a power bomb's flash is white
}

// She uses a station, a ship or an elevator: from her way to its middle until she is free again.
bool is_at_station() {
    static const StringId kUsable("USABLE");
    for (const CEntity* const each : game_entities().m_stepped.m_entities) {
        CComponent* const part = each && each->on && !each->is_going ? each->part(kUsable) : nullptr;
        if (!part || !is_a(*part, &CUsableComponent::s_class)) continue;
        if (const uint32_t state = static_cast<const CUsableComponent*>(part)->state(); state >= CUsableComponent::kPrepares && state <= CUsableComponent::kEnds) return true;
    }
    return false;
}

// The game moves her, not the player. A hit and a creature that has hold of her do too, but they are of a fight, and aren't meant.
bool is_led(const CEntity& her) {
    const auto* const input = static_cast<const CInputComponent*>(her.way(Way::kInput));
    return !input || input->m_ignores_all || (input->m_is_deaf && is_at_station());
}

// It is said that the next seal has enough DNA, or a seal shows the husk of the next Metroid: the map goes to that square and back, while she stands still.
bool shows_seal() { return static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get())->m_enough_step > 0; }

// Which place of the map, in squares, the small one has in its middle.
Vector2 small_middle(const Minimap& map) {
    const MinimapData& data = map.m_shown->m_data;
    if (!map.m_follows_camera && !map.m_shows_square) return {float(map.her_column()) + 0.5f, float(data.m_rows - map.her_row()) - 0.5f};
    const Vector2 at = map.looks_at(), first = her_mark_place(data, 0, 0);
    return {(at.x - first.x) / kMapSquare.x + 0.5f, (at.y - first.y) / kMapSquare.y + float(data.m_rows) - 0.5f};
}

CIngameMenu* menu_of_play() { return g_game ? static_cast<CIngameMenu*>(g_game->m_menu_of_play.get()) : nullptr; }

// The kinds of signs on the squares that she knows, by their numbers in the legend. Only those that the legend names to her.
std::set<int> kinds_of(const Minimap& map) {
    std::set<int> all;
    MinimapScenario& its = *map.m_shown;
    for (int32_t row = 0; row < its.m_data.m_rows; ++row)
        for (int32_t column = 0; column < its.m_data.m_columns; ++column) {
            const MinimapCell& cell = *its.cell(column, row);
            if (!cell.m_square || !(cell.m_state & (MinimapCell::kBeenThere | MinimapCell::kScanned))) continue;
            for (const MinimapSign& sign : cell.m_square->m_signs)
                if (const int kind = sign.m_has_picture && sign.m_is_shown ? legend_number_of(sign.m_shows) : -1; kind > 0 && legend_text_of(sign.m_shows) != kUnknownSign) all.insert(kind);
        }
    return all;
}

}  // namespace

const MapView* g_map_view = nullptr;

bool goes_into_dark_door() { return g_sub_areas && g_sub_areas->crossing() == SubAreas::Crossing::kFaded; }
bool view_is_black() { return g_game && (is_black(g_game->m_first_fade) || is_black(g_game->m_second_fade)); }

MapView::MapView(const MapSettings& settings) : settings_(settings), cursor_(settings.cursor_speed, settings.cursor_fast) {
    g_map_view = this;
    g_open_pins_page = [this] { pins_asked_ = true; };
}

MapView::~MapView() {
    g_map_view = nullptr;
    g_open_pins_page = nullptr;
    if (file_) g_shader_list->resources().give_back(file_);
}

ViewPart MapView::small_place() const {
    const float right = 1 - float(settings_.small_across) / 100, top = float(settings_.small_down) / 100;
    return {right - float(settings_.small_width) / 100, top, right, top + float(settings_.small_height) / 100};
}

void MapView::open(const PadSample& pad, const MapButtons& ours) {
    is_open_ = true;
    lit_ = none_lit_for_ = 0;
    held_before_ = pad.held, ours_before_ = ours;
    zoom_now_ = zoom_;
    cursor_.open(squares_of(*g_minimap), pad);
}

void MapView::close() {
    is_open_ = false;
    if (from_pause_) {
        if (shows_in_pause_) menu_of_play()->say_what_was_found(g_minimap->area());   // with the number of pins
    } else if (g_minimap && g_minimap->m_shown && g_game && !is_her_map(*g_minimap)) {
        g_minimap->show(String(""), GameObject::blackboard_section_of(g_game->m_scenario), {});
    }
}

// The menu takes her map for the one that is shown, so that has to be it.
void MapView::open_page(int page) {
    CIngameMenu& menu = *menu_of_play();
    if (from_pause_) {
        close();
        menu.open_page_of_map(CIngameMenu::StateNumber(page));
        return;
    }
    const StringId shown = *g_minimap->area();
    g_minimap->show(String(""), GameObject::blackboard_section_of(g_game->m_scenario), {});
    if (menu.open_page_of_map(CIngameMenu::StateNumber(page))) is_open_ = false, page_asked_ = true;
    else g_minimap->show(String(""), shown, {});
}

void MapView::step_zoom(const MapButtons& ours) {
    const int way = int(ours.larger) - int(ours.smaller), before = int(ours_before_.larger) - int(ours_before_.smaller);
    if (way && (way != before || --zoom_wait_ <= 0)) {
        zoom_wait_ = way != before ? kZoomWait : kZoomAgain;
        const Whole its = whole_in(view_);
        // From what is seen: a zoom that was kept from another map may be more than this one has.
        const float least = its.all / its.first, most = std::max(1.0f, its.usual * float(settings_.zoom_most) / 100 / its.first);
        const float from = std::clamp(zoom_, least, most), to = way > 0 ? from * kZoomStep : from / kZoomStep;
        const bool passes_first = (from < 0.99f && to > 1) || (from > 1.01f && to < 1);
        zoom_ = std::clamp(passes_first ? 1.0f : to, least, most);
        zoom_now_ = std::clamp(zoom_now_, least, most);
    }
    zoom_now_ = std::fabs(zoom_ - zoom_now_) < 0.02f * zoom_ ? zoom_ : zoom_now_ + (zoom_ - zoom_now_) * 0.5f;
}

void MapView::light_next() {
    const std::set<int> kinds = kinds_of(*g_minimap);
    const auto next = kinds.upper_bound(lit_);
    none_lit_for_ = kinds.empty() ? kNoneLitFor : 0;
    lit_ = next == kinds.end() ? 0 : *next;
}

std::u16string MapView::lit_words() const {
    if (none_lit_for_ > 0) return g_map_words ? g_map_words("no_signs") : std::u16string();
    const char* const key = lit_ ? legend_text_at(lit_) : nullptr;
    return key && text::g_texts ? text::g_texts->with_keys(std::u16string(key, key + std::strlen(key))) : std::u16string();
}

// What the cursor doesn't answer to. While its list is open only that does.
void MapView::step_open(const PadSample& pad, const MapButtons& ours) {
    const uint32_t pressed = pad.held & ~std::exchange(held_before_, pad.held);
    const MapButtons now{ours.samus, ours.smaller || pad.held & kButtonZL, ours.larger || pad.held & kButtonZR};
    if (none_lit_for_ > 0) --none_lit_for_;
    step_zoom(cursor_.list().empty() ? now : MapButtons{});
    const bool to_samus = now.samus && !ours_before_.samus;
    ours_before_ = now;
    if (!cursor_.list().empty()) return;
    if (to_samus) {
        if (!is_her_map(*g_minimap)) {
            lit_ = 0;
            g_minimap->show(String(""), GameObject::blackboard_section_of(g_game->m_scenario), {});
            if (from_pause_) menu_of_play()->name_area();
        }
        cursor_.go_to_her(squares_of(*g_minimap));
    }
    if (pressed & kButtonY) light_next();
    if (pressed & (kButtonX | kButtonR)) open_page(pressed & kButtonX ? CIngameMenu::kWorldMapPage : CIngameMenu::kStatusPage);
}

void MapView::step(bool pressed, bool cancelled, const PadSample& pad, const MapButtons& ours) {
    choice_.step(pad);
    seconds_ = std::fmod(seconds_ + kStep, 4.0f);                    // three times there and back
    if (is_open() && g_minimap) g_minimap->step_flashes(kStep);
    const CEntity* const her = game_entities().m_player.get();
    const bool there = plays() && her, black = there && view_is_black();
    goes_through_door_ = there && (goes_into_dark_door() || (goes_through_door_ && black));
    const bool free = there && !goes_through_door_ && !black && !is_led(*her);
    shows_small_ = settings_.small && (free || goes_through_door_ || (there && !black && shows_seal()));
    shows_in_pause_ = is_paused_by_start();
    const bool pins_asked = std::exchange(pins_asked_, false) && shows_in_pause_;
    const CIngameMenu* const menu = menu_of_play();
    const bool comes_back = menu && menu->comes_back_to_map() && g_minimap && g_minimap->m_shown && her;
    if (is_open_) {
        if (!(from_pause_ ? shows_in_pause_ : there || comes_back) || pressed || !cursor_.step(squares_of(*g_minimap), pad, cancelled)) close();
        else step_open(pad, ours);
    } else if (page_asked_) {
        if (comes_back) page_asked_ = from_pause_ = false, open(pad, ours);
        else if (there || !g_game || !g_game->m_mode || g_game->m_mode->m_name == "MAINMENU") page_asked_ = false;
    } else if (pins_asked || (free && pressed && life_of(*her) && !life_of(*her)->is_dead())) {
        from_pause_ = pins_asked;
        open(pad, ours);
    }
    if (shows_small_ && settings_.small_behind < 100 && !shows_seal())   // what it shows then is what matters
        gives_way_.step(small_place());
    else
        gives_way_.forget();
    if (!file_ && (there || shows_in_pause_)) file_ = g_shader_list->resources().load(StringId(kMapTexture), resource::Group::Graphics, 3);
}

MapView::Whole MapView::whole_in(const ViewRect& view) const {
    Whole its{{0, 0, part_of(view.width, settings_.whole_width), part_of(view.height, settings_.whole_height)}, 0, 0, 0, 0, 0};
    ViewRect& at = its.at;
    at.x = view.x + (view.width - at.width) / 2, at.y = view.y + (view.height - at.height) / 2;
    if (shows_in_pause_) at = g_one_view ? g_one_view->map_place(view, settings_.whole_width) : ViewRect{};
    its.above = choice_.is_open() ? part_of(at.height, kNamesHeight) : 0, its.below = is_open_ ? part_of(at.height, kWordsHeight) : its.above;
    const Known known = known_or_all(*g_minimap, choice_.is_open() && !choice_.stations().empty() ? &choice_.chosen() : nullptr);
    its.usual = float(view.height) / kOriginalHeight * 10;
    its.all = std::min({float(at.width) / (known.right - known.left + 2), float(at.height - its.above - its.below) / (known.bottom - known.top + 2), its.usual * float(settings_.whole_zoom) / 100});
    its.all = std::max(1.0f, its.all);
    its.first = is_open_ ? std::max(its.all, its.usual * float(settings_.cursor_zoom) / 100) : its.all;   // large enough to point at; it moves along if it doesn't fit
    return its;
}

void MapView::draw_names(gfx::Renderer& renderer, const ViewRect& at, int height, float cut, const OtherLetters* letters) const {
    const text::Font* const font = text::g_fonts ? text::g_fonts->get(0, "digital_medium") : nullptr;
    if (!font || !text::g_texts) return;
    const auto in_one_line = [](std::u16string text) {
        std::ranges::replace(text, u'|', u' ');
        return text;
    };
    const std::string key = kWorldMapAreas[choice_.chosen().area].m_text;
    const float strip = float(part_of(at.height, kNamesHeight)), middle = float(at.width) / 2;
    Panel ground(at, cut);                           // an elevator's shaft may reach there
    for (const float top : {0.0f, float(at.height) - strip}) ground.add(0, top, float(at.width), strip, {}, {kDarkGround.r, kDarkGround.g, kDarkGround.b, 0.9f});
    ground.draw(renderer, nullptr, height);
    Words names(at, height, *font, letters);
    names.add_about(text::g_texts->with_keys(std::u16string(key.begin(), key.end())), middle, strip * 0.12f, strip * 0.5f, {1, 1, 1, 1});
    names.add_about(in_one_line(text::g_texts->find(StringId("GUI_TELEPORT_SELECT_TELEPORT_HELP"))), middle, strip * 0.62f, strip * 0.3f, {0.7f, 0.85f, 0.95f, 1});
    if (g_station_choice_help) names.add_about(g_station_choice_help(), middle, float(at.height) - strip * 0.65f, strip * 0.35f, {1, 1, 1, 1});
    names.draw(renderer);
}

void MapView::draw(gfx::Renderer& renderer, const ViewRect& view, int height) const {
    if ((!is_open() && !shows_small_ && !shows_in_pause_) || !g_minimap || !g_minimap->m_shown) return;
    if (!is_open() && !shows_in_pause_ && !plays()) return;   // a scene that has just begun: this is seen before the next step
    const auto* const loaded = dynamic_cast<const resource::GraphicsResource*>(file_);
    const Texture* const texture = loaded && loaded->texture_file() ? loaded->texture_file()->texture() : nullptr;
    if (!texture) return;
    const MinimapData& data = g_minimap->m_shown->m_data;
    view_ = view;
    // Where it lies, how large a square is, and which place of the map, in squares, is in its middle.
    ViewRect at{};
    float square = 0;
    Vector2 middle{0, 0};
    int solid = 0;
    float stays = 1;                                 // of it all, but her mark
    const bool is_framed = !shows_in_pause_ && frame_.draw;
    float light = 1;                                 // of its pictures: it is dimmed while the original's lower screen is
    if (is_open() || shows_in_pause_) {
        const Whole its = whole_in(view);
        at = its.at;
        const int above = its.above, below = its.below;
        const Known known = known_or_all(*g_minimap, choice_.is_open() && !choice_.stations().empty() ? &choice_.chosen() : nullptr);
        square = its.first;
        if (is_open_) square = std::clamp(square * zoom_now_, its.all, std::max(its.first, its.usual * float(settings_.zoom_most) / 100));
        square = std::max(1.0f, std::floor(square));
        middle = {(known.left + known.right) / 2, (known.top + known.bottom) / 2};
        if (is_open_)
            middle = {middle_of(known.left - 1, known.right + 1, float(at.width) / square, float(cursor_.column())),
                      middle_of(known.top - 1, known.bottom + 1, float(at.height - below) / square, float(data.m_rows - cursor_.row() - 1))};
        middle.y += float(below - above) / 2 / square;
        solid = settings_.whole_ground;
    } else {
        at = {0, 0, part_of(view.width, settings_.small_width), part_of(view.height, settings_.small_height)};
        at.x = view.x + view.width - at.width - part_of(view.width, settings_.small_across), at.y = view.y + part_of(view.height, settings_.small_down);
        square = float(view.height) / kOriginalHeight * 10 * float(settings_.small_zoom) / 100;
        middle = small_middle(*g_minimap);
        solid = settings_.small_ground;
        if (const auto* const menu = static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get())) light = menu->m_panel_light[kMapPanel];
        stays = 1 - gives_way_.share() * (1 - float(settings_.small_behind) / 100);
    }
    if (at.width < 1 || at.height < 1) return;
    if (is_framed && !is_open()) frame_.move(at, view);
    const OtherLetters* const letters = is_framed ? &frame_.letters : nullptr;
    const float cut = is_framed ? std::round(frame_.cut * float(view.height)) : 0;
    square = std::max(1.0f, std::floor(square));                     // whole pixels, so that the squares' lines are all as wide
    const float left = std::round(float(at.width) / 2 - middle.x * square), top = std::round(float(at.height) / 2 - middle.y * square);

    const bool hers = is_her_map(*g_minimap);
    draw_ground(renderer, at, float(solid) / 100 * stays, height, is_framed ? frame_.ground : kDarkGround, cut);
    Panel map(at, cut), plain(at, cut), glow(at, cut), around(at, cut);
    for (const MapPicture& each : map_pictures(*g_minimap, seconds_)) {
        if (each.m_is_her && !hers) continue;
        Color color = each.m_color;
        const bool is_lit = is_open_ && lit_ && each.m_sign && !each.m_is_light && legend_number_of(each.m_sign->m_shows) == lit_;
        if (is_open_ && lit_ && !is_lit && !each.m_is_her) color.a *= each.m_sign ? kUnlit : kUnlitSquare;
        if (is_lit) {                                // a white frame that blinks slowly, as large as a square at least
            const float line = std::max(2.0f, std::round(square / 10)), half = std::round(std::max({each.m_size.x / kMapSquare.x, each.m_size.y / kMapSquare.y, 1.0f}) * square / 2) + line;
            const float x = std::round(left + (each.m_place.x + each.m_size.x / 2) / kMapSquare.x * square) - half, y = std::round(top + (each.m_place.y + each.m_size.y / 2) / kMapSquare.y * square) - half, side = 2 * half;
            const Color white{1, 1, 1, 0.55f + 0.45f * std::fabs(std::fmod(seconds_, 1.0f) * 2 - 1)};
            around.add(x, y, side, line, {}, white), around.add(x, y + side - line, side, line, {}, white);
            around.add(x, y + line, line, side - 2 * line, {}, white), around.add(x + side - line, y + line, line, side - 2 * line, {}, white);
        }
        color.a *= light;
        if (!each.m_is_her) color.a *= stays;
        (each.m_is_light ? glow : each.m_is_plain ? plain : map).add(left + each.m_place.x / kMapSquare.x * square, top + each.m_place.y / kMapSquare.y * square, each.m_size.x / kMapSquare.x * square, each.m_size.y / kMapSquare.y * square, each.m_part, color);
    }
    map.draw(renderer, texture, height);
    plain.draw(renderer, nullptr, height);
    glow.draw(renderer, texture, height, true);
    around.draw(renderer, nullptr, height);
    if (choice_.is_open() && !choice_.stations().empty()) {
        const StationChoice::Station& its = choice_.chosen();
        const float light = 0.5f + 0.5f * std::fabs(std::fmod(seconds_, 1.0f) * 2 - 1), line = std::max(2.0f, std::round(square / 8)), side = square + 4 * line;
        const float x = left + float(its.column) * square - 2 * line, y = top + float(data.m_rows - its.row - 1) * square - 2 * line;
        const Color color{1, 0.85f, 0.2f, light};
        Panel frame(at);
        frame.add(x, y, side, line, {}, color), frame.add(x, y + side - line, side, line, {}, color);
        frame.add(x, y + line, line, side - 2 * line, {}, color), frame.add(x + side - line, y + line, line, side - 2 * line, {}, color);
        frame.draw(renderer, nullptr, height);
        draw_names(renderer, at, height, cut, letters);
    }
    if (is_open_) {
        cursor_.draw_words(renderer, at, float(part_of(at.height, kWordsHeight)), height, lit_words(), cut, letters);
        const float light = 0.6f + 0.4f * std::fabs(std::fmod(seconds_, 1.0f) * 2 - 1);
        cursor_.draw(renderer, at, left + float(cursor_.column()) * square, top + float(data.m_rows - cursor_.row() - 1) * square, square, float(at.height - part_of(at.height, kWordsHeight)), float(part_of(view.height, settings_.list_height)), light, *texture, height, letters);
    }
    is_framed ? frame_.draw(renderer, at, view.height, height, stays) : draw_edge(renderer, at, view.height, height, stays);
}

}  // namespace msr
