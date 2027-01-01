// Ours: how the new HUD looks: the two corners of the design called Visor. docs/new-hud.md.
#pragma once
#include <string>

#include "platform/settings/settings.h"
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

void draw_visor(Canvas& canvas, const HudValues& values, const Moves& moves, const Names& names, const NewHudSettings& settings, const View& view);

}  // namespace msr::hud
