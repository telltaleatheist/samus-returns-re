// Ours: the new HUD's small signs, our own drawings. Each about its middle; `size` 1 is the design's.
#pragma once
#include <cstddef>

#include "upgrades/hud/canvas.h"

namespace msr::hud {

void rocket(Canvas& canvas, Point at, float size, const Tint& color);
void bomb(Canvas& canvas, Point at, float size, const Tint& color);
void helix(Canvas& canvas, Point at, float size, const Tint& color);
void metroid(Canvas& canvas, Point at, float size, const Tint& color);
void ability(Canvas& canvas, size_t which, Point at, float size, const Tint& color);   // in the order of HudValues::abilities

}  // namespace msr::hud
