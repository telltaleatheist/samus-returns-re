// What scripts can do about the credits, and about the end of the game around them. The mode itself: game/engine/credits_mode.cpp. docs/game-object.md, "CREDITS"; docs/saves.md, "When the game is finished".
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/script/arguments.h"
#include "game/script/native_functions.h"
#include "game/sound/game_music.h"

namespace msr::script {

namespace {

game::CreditsMode* credits() { return static_cast<game::CreditsMode*>(game::g_game->find_mode(String("CREDITS"))); }

}  // namespace

// Whether a picture of Samus ends them, by which time in seconds instead of the game's, and as if in which mode. Left out: one value more that the original reads, and has no place for.
int show_end_game_credits(lua_State* L) {
    game::CreditsMode* const mode = credits();
    if (!mode) return 0;
    bool with_picture = false, unused = false;
    float time = -1;
    const char* as = "";
    if (lua_gettop(L) > 0) read_arguments(L, "b|fsb", &with_picture, &time, &as, &unused);
    mode->mDD = true;
    mode->m_shows_picture = with_picture;
    mode->m_picture = game::CreditsMode::kNoPicture;
    mode->m_time = time;
    mode->m_fusion_asked = std::strcmp(as, "FUSION") == 0, mode->m_hard_asked = std::strcmp(as, "HARD") == 0;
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

// One more of the small scenes behind the names: the file with its camera, how far the stick turns it to the side and up, its seconds, its lights, and a table for each actor.
int add_credits_diorama(lua_State* L) {
    static const StringId kModel("Model"), kName("CharClass"), kFile("Path"), kAction("Action"), kWeapon("Weapon"), kHidden("HideNodes"),   // the first four @ 0x007088FC, 0x00707FE0, 0x00708A74, 0x00707D40
        kRed("GunColorR"), kGreen("GunColorG"), kBlue("GunColorB");
    game::CreditsMode* const mode = credits();
    if (!mode) return 0;
    const char *camera = nullptr, *look = nullptr;
    float aside = 0, up = 0, seconds = 0;
    constexpr int kFirst = 5;                        // before the actors
    read_arguments_from(L, 0, true, "sfffs", &camera, &aside, &up, &seconds, &look);
    std::vector<game::CreditsScenes::Actor> actors;
    for (int i = kFirst + 1; i <= lua_gettop(L); ++i) {
        Properties says;
        read_properties(L, &says, i);
        const auto id = [&says](const StringId& of) { return StringId(says.get(of, std::string()).c_str()); };
        actors.push_back({id(kName), id(kFile), id(kAction), id(kModel), id(kWeapon), String(says.get(kHidden, std::string()).c_str()),
                          {says.number(kRed, 0), says.number(kGreen, 0), says.number(kBlue, 0)}});
    }
    mode->m_scenes.add(StringId(camera), aside, up, seconds, StringId(look), std::move(actors));
    return 0;
}

int save_game_complete(lua_State*) {
    game::g_game->save_as_finished();
    return 0;
}

int is_game_completed(lua_State* L) {
    lua_pushboolean(L, game::g_game->is_finished());
    return 1;
}

int set_game_completed_on_ridley_dead(lua_State* L) {
    bool was = false;
    if (read_arguments(L, "b", &was)) game::g_game->m_was_finished_before = was;
    return 0;
}

int get_game_completed_on_ridley_dead(lua_State* L) {
    lua_pushboolean(L, game::g_game->m_was_finished_before);
    return 1;
}

int go_to_main_menu(lua_State*) {
    game::stop_music(sound::kAllMusic, sound::kThenNext, 0);
    game::g_game->ask_for_mode(String("MAINMENU"));
    return 0;
}

}  // namespace msr::script
