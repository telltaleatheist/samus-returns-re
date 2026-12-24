// One frame of the game: its order is the order everything happens in. docs/main-loop.md, "A frame".
#pragma once

namespace msr::game {

bool run_frame();               // @ 0x001099AC
void draw_frame(float delta);   // @ 0x00112B80

}  // namespace msr::game
