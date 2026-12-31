// What scripts can do about the credits. The mode itself: game/engine/credits_mode.cpp. docs/game-object.md, "CREDITS".
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/script/arguments.h"
#include "game/script/native_functions.h"

namespace msr::script {

namespace {

game::CreditsMode* credits() { return static_cast<game::CreditsMode*>(game::g_game->find_mode(String("CREDITS"))); }

}  // namespace

// Whether a picture of Samus ends them. Left out: the time and the suits that a script can give for that picture; the original reads one value more, which it has no place for.
int show_end_game_credits(lua_State* L) {
    game::CreditsMode* const mode = credits();
    if (!mode) return 0;
    bool with_picture = false;
    if (lua_gettop(L) > 0) read_arguments(L, "b", &with_picture);
    mode->mDD = true;
    mode->m_shows_picture = with_picture;
    mode->m_can_be_skipped = game::g_game->m_was_finished_before;
    game::g_game->ask_for_mode(String("CREDITS"));
    return 0;
}

// Never.
int is_credits_disabled(lua_State* L) {
    if (!credits()) return 0;
    lua_pushboolean(L, false);
    return 1;
}

int show_credits(lua_State*) {
    game::CreditsMode* const mode = credits();
    if (!mode) return 0;
    mode->mDD = false;
    mode->m_can_be_skipped = true;
    game::g_game->ask_for_mode(String("CREDITS"));
    return 0;
}

}  // namespace msr::script
