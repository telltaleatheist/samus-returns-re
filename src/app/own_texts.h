// Our own texts in the place of some of the game's, from the program's table of texts. docs/texts.md, "Texts of ours".
#pragma once
#include <SDL3/SDL_gamepad.h>

#include <functional>
#include <string>

#include "platform/input/controls.h"

namespace msr {

class Strings;

// Who plays now.
struct OwnTextsPlayer {
    const ControlSettings* settings;
    SDL_Gamepad* gamepad;   // null: only the keyboard
};

// A row `game.KEY` of the table stands for the game's text KEY, in each language that it has a cell for; the {places} in it are the player's buttons, as the menus show them.
// `path`: the table, UTF-8. `strings`: the program's own texts, for the buttons' names; it must outlive the game, or `game_texts_alone`.
void use_own_texts(const std::string& path, const Strings& strings, std::function<OwnTextsPlayer()> player);
void game_texts_alone();

}  // namespace msr
