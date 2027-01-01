// Ours: the game's map over its view, for one screen: a small one in a corner while playing, and the whole one on a button, while the game stands still. docs/map-view.md.
#pragma once
#include <functional>
#include <utility>

#include "game/menus/placement.h"
#include "platform/gfx/draw_settings.h"
#include "platform/settings/settings.h"
#include "upgrades/behind_map.h"
#include "upgrades/map_cursor.h"
#include "upgrades/panel.h"
#include "upgrades/station_choice.h"

namespace msr::resource {
class Resource;
}

namespace msr {

// Another look of the small one, in place of its own ground and the line around it.
struct SmallFrame {
    game::Color ground;                                       // its alpha counts for nothing: the settings say how much it hides
    float cut = 0;                                            // of its lower right corner, in parts of the view's height
    std::function<void(ViewRect& at, const ViewRect& view)> move;   // from its place, in pixels, and not out of the view
    std::function<void(gfx::Renderer& renderer, const ViewRect& at, int view_height, int height, float stays)> draw;
};

class MapView {
public:
    explicit MapView(const MapSettings& settings);
    ~MapView();   // while the game's textures are there
    MapView(const MapView&) = delete;
    MapView& operator=(const MapView&) = delete;

    // Once a step. `pressed`: the map's button went down; `cancelled`: the one that goes back in a menu; `pad`: what is held, for the cursor and the choice of a station.
    void step(bool pressed, bool cancelled = false, const game::PadSample& pad = {});
    bool shows_small() const { return shows_small_; }
    bool shows_in_pause() const { return shows_in_pause_; }   // the whole one, between the bars of the opened pause menu
    bool is_open() const { return is_open_ || choice_.is_open(); }   // the whole one is there: the game stands still
    float gives_way() const { return gives_way_.share(); }    // the small one, to a creature behind it: 1 as far as it does
    ViewPart small_place() const;                             // where the small one lies
    const StationChoice& choice() const { return choice_; }
    const MapCursor& cursor() const { return cursor_; }       // of the whole one, while it is open
    // Over what is there: `view` is where the game's view lies in a picture of that height.
    void draw(gfx::Renderer& renderer, const ViewRect& view, int height) const;
    void set_small_frame(SmallFrame frame) { frame_ = std::move(frame); }

private:
    void draw_names(gfx::Renderer& renderer, const ViewRect& at, int height) const;   // which station is chosen, and what the buttons do

    MapSettings settings_;
    SmallFrame frame_;
    StationChoice choice_;
    MapCursor cursor_;
    GivesWay gives_way_;
    bool is_open_ = false, shows_small_ = false, shows_in_pause_ = false;
    bool pins_asked_ = false, from_pause_ = false;   // the pause menu's button for the pins opens it as well, over that menu
    bool goes_through_door_ = false;   // through one with the picture black meanwhile, until it is light again
    float seconds_ = 0;      // her mark's time
    resource::Resource* file_ = nullptr;
};

bool view_is_black();              // or it becomes so: not by a power bomb's flash, which is white
bool goes_into_dark_door();        // one that makes the picture black for a moment
extern const MapView* g_map_view;   // the one of the game that runs, or null

}  // namespace msr
