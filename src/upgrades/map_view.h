// Ours: the game's map over its view, for one screen: a small one in a corner while playing, and the whole one on a button, while the game stands still. docs/map-view.md.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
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

// Another look of the small one, and of the whole one that is open, in place of their own ground and the line around them.
struct MapFrame {
    game::Color ground;                                       // its alpha counts for nothing: the settings say how much it hides
    float cut = 0;                                            // of its lower right corner, in parts of the view's height
    std::function<void(ViewRect& at, const ViewRect& view)> move;   // the small one, from its place, in pixels, and not out of the view
    std::function<void(gfx::Renderer& renderer, const ViewRect& at, int view_height, int height, float stays)> draw;
    OtherLetters letters;                                     // the whole one's words
};

// Ours among the buttons that the whole one answers to: held or not.
struct MapButtons {
    bool samus = false;                  // back to her
    bool smaller = false, larger = false;
};

class MapView {
public:
    explicit MapView(const MapSettings& settings);
    ~MapView();   // while the game's textures are there
    MapView(const MapView&) = delete;
    MapView& operator=(const MapView&) = delete;

    // Once a step. `pressed`: the map's button went down; `cancelled`: the one that goes back in a menu; `pad`: what is held, for the cursor and the choice of a station.
    void step(bool pressed, bool cancelled = false, const game::PadSample& pad = {}, const MapButtons& ours = {});
    bool shows_small() const { return shows_small_; }
    bool shows_in_pause() const { return shows_in_pause_; }   // the whole one, between the bars of the opened pause menu
    bool is_open() const { return is_open_ || choice_.is_open(); }   // the whole one is there: the game stands still
    float gives_way() const { return gives_way_.share(); }    // the small one, to a creature behind it: 1 as far as it does
    ViewPart small_place() const;                             // where the small one lies
    const StationChoice& choice() const { return choice_; }
    const MapCursor& cursor() const { return cursor_; }       // of the whole one, while it is open
    // Over what is there: `view` is where the game's view lies in a picture of that height.
    void draw(gfx::Renderer& renderer, const ViewRect& view, int height) const;
    float zoom() const { return zoom_; }                      // of the whole one: so many times as large as it is without
    int lit_kind() const { return lit_; }                     // of its signs, by its number in the legend; 0: all are as ever
    void set_frame(MapFrame frame) { frame_ = std::move(frame); }

private:
    // The whole one, in a view: its place, what of its height is kept for words, and how large a square is on the 3DS, for all that she knows to be seen, and as it opens.
    struct Whole {
        ViewRect at;
        int above, below;
        float usual, all, first;
    };
    Whole whole_in(const ViewRect& view) const;
    void step_open(const game::PadSample& pad, const MapButtons& ours);
    void open(const game::PadSample& pad, const MapButtons& ours);
    void close();                        // and the map is of her level again
    void open_page(int page);
    void step_zoom(const MapButtons& ours);
    void light_next();
    std::u16string lit_words() const;

    void draw_names(gfx::Renderer& renderer, const ViewRect& at, int height, float cut, const OtherLetters* letters) const;   // which station is chosen, and what the buttons do

    MapSettings settings_;
    MapFrame frame_;
    StationChoice choice_;
    MapCursor cursor_;
    GivesWay gives_way_;
    bool is_open_ = false, shows_small_ = false, shows_in_pause_ = false;
    bool pins_asked_ = false, from_pause_ = false;   // the pause menu's button for the pins opens it as well, over that menu
    bool goes_through_door_ = false;   // through one with the picture black meanwhile, until it is light again
    bool page_asked_ = false;          // one of the menu's pages was opened from the whole one, which comes back after it
    uint32_t held_before_ = 0;
    MapButtons ours_before_;
    float zoom_ = 1, zoom_now_ = 1;    // the second glides to the first
    int zoom_wait_ = 0;                // steps until it goes on, while its button is held
    int lit_ = 0, none_lit_for_ = 0;   // the second: steps for which it is said that she has found none
    mutable ViewRect view_{0, 0, 1280, 720};   // where it was drawn last
    float seconds_ = 0;      // her mark's time
    resource::Resource* file_ = nullptr;
};

bool view_is_black();              // or it becomes so: not by a power bomb's flash, which is white
bool goes_into_dark_door();        // one that makes the picture black for a moment
extern const MapView* g_map_view;   // the one of the game that runs, or null

}  // namespace msr
