// Ours: how the new HUD looks: the two corners of the design called Visor. docs/new-hud.md.
#pragma once
#include <string>

#include "platform/settings/settings.h"
#include "upgrades/behind_map.h"
#include "upgrades/hud/canvas.h"
#include "upgrades/hud/motion.h"
#include "upgrades/hud/values.h"

namespace msr::hud {

// The view in the picture, in pixels.
struct View {
    int x = 0, y = 0, width = 0, height = 0;
};

struct Names {
    std::u32string beam, ability;   // what is in her hand, and the ability that is chosen
};

struct Shares {
    float upper = 1, lower = 1;     // how much is left of each corner
};

void draw_visor(Canvas& canvas, const HudValues& values, const Moves& moves, const Names& names, const NewHudSettings& settings, const View& view, const Shares& left = {});

// Where the two corners lie at rest, in parts of a view that is so many times as wide as high.
struct Corners {
    Box upper, lower;
};
// Who has each of them give way. The energy has to be readable in a fight, so the upper one only does for Samus, and not as she is nearly dead.
struct GiveWayTo {
    Behind upper, lower;
};
GiveWayTo give_way_to(const Moves& moves);
Corners corners_of(const HudValues& values, const Moves& moves, const NewHudSettings& settings, float aspect);

// The frame of the small map in the upper right corner, in the same style.
constexpr float kMapCut = 26;       // what its lower right corner lacks, in the design's units
float unit_of(const NewHudSettings& settings, int view_height);    // in pixels
void draw_map_frame(Canvas& canvas, const NewHudSettings& settings, int view_height, const View& place, float left);

}  // namespace msr::hud
