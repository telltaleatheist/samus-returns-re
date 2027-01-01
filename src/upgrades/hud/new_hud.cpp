#include "upgrades/hud/new_hud.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <string>

#include "game/engine/game_object.h"
#include "upgrades/hud/values.h"

namespace msr::hud {

void NewHud::step() {
    const HudValues now = read_hud();
    const float time = game::g_game ? game::g_game->m_game_time : -1;
    motion_.step(now, time != game_time_);
    game_time_ = time;
    // Not one with a box in it: the font has no Japanese.
    const auto known = [&](std::u32string name) { return std::ranges::all_of(name, [&](char32_t c) { return letters_.has(c); }) ? name : std::u32string(); };
    if (const float seen = motion_.moves().beam_name; seen > 0 && (now.beam != values_.beam || names_.beam.empty())) names_.beam = known(name_of(now.beam));
    for (size_t i = 0; motion_.moves().ability_name > 0 && i < now.abilities.size(); ++i)
        if (now.abilities[i].is_chosen && (!values_.abilities[i].is_chosen || names_.ability.empty())) names_.ability = known(name_of_ability(i));
    if (motion_.moves().beam_name <= 0) names_.beam.clear();
    if (motion_.moves().ability_name <= 0) names_.ability.clear();
    values_ = now;
}

void NewHud::draw(gfx::Renderer& renderer, const View& view, int height, const std::function<const void*(const Letters& sheet)>& keep) {
    if (values_.upper_seen <= 0 && values_.lower_seen <= 0) return;
    canvas_.begin(height);
    draw_visor(canvas_, values_, motion_.moves(), names_, settings_, view);
    canvas_.draw(renderer, keep(letters_), view.x, view.y, view.width, view.height);
}

}  // namespace msr::hud
