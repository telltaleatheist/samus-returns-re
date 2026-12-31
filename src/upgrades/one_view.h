// Ours: what the game shows on the 3DS's lower screen, over its view: what Samus has in the upper left corner while she plays, and the menus over the whole. docs/one-view.md.
#pragma once
#include <vector>

#include "platform/settings/settings.h"
#include "upgrades/map_view.h"
#include "upgrades/panel.h"

namespace msr {

struct TouchPart {
    ViewRect part;   // of the lower screen, in the console's points
    ViewRect to;     // in pixels, as the view is
};

class OneView {
public:
    enum class Shown { kNothing, kHud, kTitle, kMenu, kImage, kRide, kLoading };

    explicit OneView(const ViewSettings& settings);
    ~OneView();
    OneView(const OneView&) = delete;
    OneView& operator=(const OneView&) = delete;

    void step(const MapView& map);                                                   // once a step, by what the game has just drawn
    Shown shown() const { return shown_; }
    float ground() const { return ground_; }                                         // how much of the view is hidden under what lies there, 0 to 1
    void draw(gfx::Renderer& renderer, const ViewRect& view, int height) const;      // the ground
    std::vector<TouchPart> parts(const ViewRect& view) const;                        // what of the lower screen lies over the view now
    std::vector<TouchPart> over_map(const ViewRect& view) const;                     // and what of it lies over our map as well: what was found in the area
    ViewRect map_place(const ViewRect& view, int width) const;                       // between the bars of the opened pause menu, `width` percent of the view; empty: no menu is there

private:
    void see_question();

    ViewSettings settings_;
    Shown shown_ = Shown::kNothing;
    bool goes_through_door_ = false;
    float ground_ = 0;
    float question_top_ = 0, question_right_ = 0;   // of the window that asks before this ride, from the middle of the view and in its heights; 0: none did
};

extern const OneView* g_one_view;   // the one of the game that runs, or null

}  // namespace msr
