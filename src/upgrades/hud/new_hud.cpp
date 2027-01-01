#include "upgrades/hud/new_hud.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/engine/game_object.h"
#include "game/graphics/beside_view.h"
#include "upgrades/hud/values.h"
#include "upgrades/hud/words.h"
#include "upgrades/panel.h"

namespace msr::hud {

namespace {

constexpr float kTopHeight = 240;      // of the 3DS's upper screen
constexpr float kCapital = 0.58f, kLine = 0.94f;   // of a line of the game's menu font: how high its capitals are, and how far down they stand
constexpr int kCutAt = 1080;           // any height: it is asked for as a part of it

}  // namespace

void NewHud::step() {
    const HudValues now = read_hud();
    const float time = game::g_game ? game::g_game->m_game_time : -1;
    const bool goes = time != game_time_;
    motion_.step(now, goes);
    game_time_ = time;
    give_way(now, goes);
    // Not one with a box in it: the font has no Japanese.
    const auto known = [&](std::u32string name) { return std::ranges::all_of(name, [&](char32_t c) { return letters_.has(c); }) ? name : std::u32string(); };
    if (const float seen = motion_.moves().beam_name; seen > 0 && (now.beam != values_.beam || names_.beam.empty())) names_.beam = known(name_of(now.beam));
    for (size_t i = 0; motion_.moves().ability_name > 0 && i < now.abilities.size(); ++i)
        if (now.abilities[i].is_chosen && (!values_.abilities[i].is_chosen || names_.ability.empty())) names_.ability = known(name_of_ability(i));
    if (motion_.moves().beam_name <= 0) names_.beam.clear();
    if (motion_.moves().ability_name <= 0) names_.ability.clear();
    values_ = now;
}

// Each corner for what is behind that one alone.
void NewHud::give_way(const HudValues& now, bool goes) {
    if (now.upper_seen <= 0 && now.lower_seen <= 0) return upper_gives_way_.forget(), lower_gives_way_.forget();
    if (!goes || settings_.behind >= 100) return;
    const Corners at = corners_of(now, motion_.moves(), settings_, float(game::kTopLength) / kTopHeight * game::beside_factor());
    const auto part = [](const Box& box) { return ViewPart{box.left, box.top, box.right, box.bottom}; };
    const GiveWayTo who = give_way_to(motion_.moves());
    upper_gives_way_.step(part(at.upper), who.upper);
    lower_gives_way_.step(part(at.lower), who.lower);
}

MapSettings NewHud::map_settings(MapSettings map) const {
    map.small_width = settings_.map_width, map.small_height = settings_.map_height, map.small_zoom = settings_.map_zoom, map.small_ground = settings_.map_ground;
    map.small_across = settings_.across, map.small_down = settings_.down, map.small_behind = settings_.behind;
    return map;
}

MapFrame NewHud::map_frame(std::function<const void*(const Letters& sheet)> keep) {
    const uint32_t ground = settings_.ground;
    MapFrame frame;
    frame.ground = {float(ground >> 16 & 0xFF) / 255, float(ground >> 8 & 0xFF) / 255, float(ground & 0xFF) / 255, 1};
    frame.cut = kMapCut * unit_of(settings_, kCutAt) / float(kCutAt);
    frame.move = [this](ViewRect& at, const ViewRect& view) {
        const float unit = unit_of(settings_, view.height);
        at.x = std::clamp(at.x + int(std::round(motion_.moves().both.x * unit)), view.x, std::max(view.x, view.x + view.width - at.width));
        at.y = std::clamp(at.y + int(std::round(motion_.moves().both.y * unit)), view.y, std::max(view.y, view.y + view.height - at.height));
    };
    frame.letters.has = [this](std::u16string_view text) { return can_write(letters_, text); };
    frame.letters.width_of = [this](std::u16string_view text, float size, int height) {
        canvas_.begin(height);
        return width_of_line(canvas_, kCapital * size, text);
    };
    frame.letters.draw = [this, keep](gfx::Renderer& renderer, const ViewRect& at, int height, const std::vector<TextLine>& lines) {
        canvas_.begin(height);
        canvas_.put(float(at.x), float(at.y), 1, 1);
        for (const TextLine& each : lines) {
            const game::Color& color = each.color;
            write_line(canvas_, each.left, each.top + kLine * each.size, kCapital * each.size, each.text, {color.r, color.g, color.b, color.a}, {kDarkGround.r, kDarkGround.g, kDarkGround.b, color.a});
        }
        canvas_.draw(renderer, keep(letters_), at.x, at.y, at.width, at.height);
    };
    frame.draw = [this, keep = std::move(keep)](gfx::Renderer& renderer, const ViewRect& at, int view_height, int height, float left) {
        canvas_.begin(height);
        draw_map_frame(canvas_, settings_, view_height, {at.x, at.y, at.width, at.height}, left);
        canvas_.draw(renderer, keep(letters_), at.x, at.y, at.width, at.height);
    };
    return frame;
}

void NewHud::draw(gfx::Renderer& renderer, const View& view, int height, const std::function<const void*(const Letters& sheet)>& keep) {
    if (!is_seen()) return;
    const auto left = [&](const GivesWay& its) { return 1 - its.share() * (1 - float(settings_.behind) / 100); };
    canvas_.begin(height);
    draw_visor(canvas_, values_, motion_.moves(), names_, settings_, view, {left(upper_gives_way_), left(lower_gives_way_)});
    canvas_.draw(renderer, keep(letters_), view.x, view.y, view.width, view.height);
}

}  // namespace msr::hud
