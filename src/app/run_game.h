// The game's main thread, on the PC: what the original's main does (0x00108E1C), as far as it is ported.
#pragma once
#include <cstdint>

#include "app/made_up_input.h"
#include "app/over_game.h"
#include "game/file/pack_manager.h"
#include "platform/audio/step_sound.h"
#include "platform/gfx/game_window.h"
#include "platform/input/pc_input.h"
#include "platform/settings/settings.h"
#include "upgrades/hud/new_hud.h"

namespace msr {

struct RunResult {
    uint32_t frames;
    float game_seconds;   // the game clock's total
    int menu_state = 0;   // the main menu's, 0 without one
};

// Runs the main loop for `frames` frames (0: until the player closes it), at the speed the game runs, on the calling thread, which
// must be the program's first (SDL's events come there). The game's scripts and pictures come out of `files`. Without a
// `window` nothing is drawn. `map`, `view`: how the map, and what was on the lower screen, lie over the view. `made_up` presses buttons as the run goes, if given.
// `over` lies over all of it, if given. The sound comes out of `sound_device`; without one it is mixed all the same, for nobody.
// `new_hud` is drawn in place of the 3DS's parts, if given and `view` asks for it.
// `gifts`: how the gift bags are had; none if nobody says so, as for the tests in play and their walks, which rest on the original's play. The program passes on the setting.
RunResult run_game(uint32_t frames, PcInput& input, file::Files& files, gfx::GameWindow* window, MadeUpInput* made_up = nullptr,
                   const MapSettings& map = {}, const ViewSettings& view = {}, OverGame* over = nullptr,
                   audio::SoundDevice* sound_device = nullptr, const SoundSettings& sound = {}, GiftSetting gifts = GiftSetting::kNone,
                   hud::NewHud* new_hud = nullptr);

}  // namespace msr
