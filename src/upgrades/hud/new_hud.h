// Ours: what Samus has, in two corners of the view, drawn by us in place of the 3DS's parts ([view] new_hud). It only reads the game. docs/new-hud.md.
#pragma once
#include <functional>
#include <string>
#include <utility>

#include "platform/settings/settings.h"
#include "upgrades/behind_map.h"
#include "upgrades/hud/canvas.h"
#include "upgrades/hud/letters.h"
#include "upgrades/hud/motion.h"
#include "upgrades/hud/values.h"
#include "upgrades/hud/visor.h"
#include "upgrades/map_view.h"

namespace msr::hud {

class NewHud {
public:
    NewHud(FontFiles fonts, const NewHudSettings& settings) : settings_(settings), letters_(std::move(fonts)), canvas_(letters_), motion_(settings_) {}
    bool is_ready() const { return letters_.is_ready(); }    // false: without letters it can't be used
    NewHud(const NewHud&) = delete;
    NewHud& operator=(const NewHud&) = delete;
    void step();                                             // once after each step of the game: looks at the game, and what moves goes on
    // `keep` makes the letters' sheet a texture, as GameWindow::keep_texture does. `height`: the whole picture's.
    bool is_seen() const { return values_.upper_seen > 0 || values_.lower_seen > 0; }
    // The small map beside it: its settings in place of [map]'s, and its frame, which moves along with the corners. Both as long as this is there.
    MapSettings map_settings(MapSettings as_ever) const;
    SmallFrame map_frame(std::function<const void*(const Letters& sheet)> keep);
    void draw(gfx::Renderer& renderer, const View& view, int height, const std::function<const void*(const Letters& sheet)>& keep);

private:
    void give_way(const HudValues& now, bool goes);

    NewHudSettings settings_;
    Letters letters_;
    Canvas canvas_;
    Motion motion_;
    GivesWay upper_gives_way_, lower_gives_way_;
    HudValues values_;
    Names names_;
    float game_time_ = -1;
};

}  // namespace msr::hud
