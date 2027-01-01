// The game itself, without a window, going on from the title by keys with a game saved at a save station: while the tune of her arrival plays there, the effects are silent, and they are heard again at its end.
// The pause menu can't be opened meanwhile. So they are heard if the last save is loaded in the middle of it, or the game is left for the title and gone on with. Then the same at the ship.
// The dump is MSR_DUMP's; saves go into a folder made for this.
#include "title_by_keys.h"

#include <string>

#include "game/sound/game_sounds.h"
#include "game/sound/sound_player.h"
#include "game/world/sound_there.h"
#include "platform/system/close_request.h"

namespace {

const char* const kStation = "ST_SaveStation_004";
constexpr SDL_Scancode kPauses = SDL_SCANCODE_RETURN;

bool is_silent() { return g_sounds && g_sounds->is_silent(sound::kEffects); }
bool level_is_there() { return is_mode("INGAME") && !g_game->m_scenario_is_loading && game_entities().m_player.get() && g_game->m_menu_of_play.get(); }
bool tune_plays() { return music_stream_is_there("streams/music/matad_jintojo_32728k.wav"); }

// From wherever the title is, by A, on with the file's game, until the tune has played for a second.
bool goes_on(uint32_t since) {
    static uint32_t plays_since = 0;
    if (since == 0) plays_since = 0;
    let_all_go();
    if (is_title() && !menu().m_is_changing) taps(kAccepts, since);
    if (!level_is_there() || !tune_plays()) return false;
    if (!plays_since) plays_since = since;
    return since == plays_since + 30;
}

// Until the tune is over: silent in every step before, and not in any after.
bool tune_ends(uint32_t since) {
    static uint32_t wrong_steps = 0, free_since = 0;
    if (since == 0) wrong_steps = free_since = 0;
    if (tune_plays()) return wrong_steps += !is_silent(), false;
    if (!free_since) free_since = since, std::printf("  it is over after %u steps\n", since);
    wrong_steps += since > free_since && is_silent();   // the station looks once in a step
    if (is_ignored() || since < free_since + 30) return false;
    check(!wrong_steps && since > 60 && !is_ignored(), "she may go, and the effects are silent until the tune is over, and heard from then on; not so in " + std::to_string(wrong_steps) + " steps");
    return true;
}

bool is_silent_in_tune() { return tune_plays() && is_silent(); }

bool saves_at(const char* start, uint32_t since) {
    if (since == 0) her().put_at(thing(start)->place.place()), script::call("Game.SaveGame", {"savedata", "AProbe", start, true});
    if (since == 60) g_game->ask_for_mode(String("MAINMENU"));
    return since > 60 && rests_in(12);
}

const Part kParts[] = {
    {"a save at the station", 900, [](uint32_t since) {
         if (since == 0) check(!is_silent(), "in a new game the effects are heard");
         return saves_at(kStation, since);
     }},
    {"on with it", 1500, goes_on},
    {"the pause button, and to the tune's end", 600, [](uint32_t since) {
         if (since == 0) check(is_silent_in_tune(), "as the tune plays the effects are silent");
         push(kPauses, since == 10 || since == 11);
         if (since == 60) check(!g_game->is_paused() && is_silent_in_tune(), "the menu can't be opened as it plays");
         return tune_ends(since);
     }},
    {"to the title", 900, [](uint32_t since) { return since == 0 ? g_game->ask_for_mode(String("MAINMENU")), false : rests_in(12); }},
    {"on again", 1500, goes_on},
    {"the last save, in the middle", 900, [](uint32_t since) {
         if (since == 0) {
             check(is_silent_in_tune(), "the tune plays, and the effects are silent");
             g_game->ask_for_mode(String("INGAME")), g_game->restart_from_save();   // what the menu does
         }
         if (since < 30 || !level_is_there()) return false;
         check(!is_silent() && !tune_plays(), "the save is loaded: the effects are heard, and no tune plays");
         return true;
     }},
    {"to the title again", 900, [](uint32_t since) { return since == 0 ? g_game->ask_for_mode(String("MAINMENU")), false : rests_in(12); }},
    {"on once more", 1500, goes_on},
    {"left in the middle", 900, [](uint32_t since) {
         if (since == 0) check(is_silent_in_tune(), "the tune plays, and the effects are silent, this time too"), g_game->ask_for_mode(String("MAINMENU"));
         return since && rests_in(12);
     }},
    {"on after that", 1500, goes_on},
    {"to the tune's end", 600, tune_ends},
    {"a save at the ship", 900, [](uint32_t since) { return saves_at("ST_SamusShip", since); }},
    {"on at the ship", 1500, goes_on},
    {"to the tune's end at the ship", 600, tune_ends},
};

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    static size_t now = 0;
    static uint32_t began = kPut;
    if (frame < kPut || now == std::size(kParts)) return;
    const Part& part = kParts[now];
    const uint32_t since = frame - began;
    const bool late = since >= part.most;
    if (late) check(false, std::string(part.name) + ": it takes too long, in state " + std::to_string(is_title() ? menu().m_state : -1) + " of the title");
    if (!late && !part.step(since)) return;
    std::printf("-- %s: %u steps\n", part.name, since);
    ++now, began = frame + 1;
    if (now == std::size(kParts)) request_close();
}

}  // namespace

int main() {
    void(&alpha), void(&fight_is_on), void(&press), void(&says), void(&takes_button), void(&save_both);   // of the other tests'
    return play(12000, 10);
}
