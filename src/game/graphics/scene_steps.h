// What the scene and a frame's drawing call that isn't ported: each a function with the original's address, that does nothing or
// gives the answer the game has at rest. One that is ported moves to its own file, and its line goes.
#pragma once

namespace msr::game {

struct CameraView;

void clear_pictures();                                // 0x00153794: both screens to black, video memory's; ours start black
void show_pictures();                                 // 0x0013EFFC: what was told so far goes to the graphics chip
void free_put_off();                                  // 0x0013D1D8: what was to be freed once its frame was drawn
void free_let_go();                                   // 0x0013FE40: things of the scene that nothing holds any more
void find_seen_large_items(const CameraView* view);   // 0x001B9958: which of the large pool's items the camera sees, sorted
bool sphere_is_seen(const float (&center)[3], float radius, const CameraView* view);   // 0x0019E6F0
void owner_is_seen(void* owner);                      // 0x00194B1C, for each once, with what is at the owner's +0x44 and 0.0

}  // namespace msr::game
