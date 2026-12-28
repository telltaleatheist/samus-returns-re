// The game itself, without a window, and the music that it has by itself: which files the player of streams has open. A new game's first level begins with its own piece; where Samus comes to another area
// it is that one's. The first Metroid's scene has a piece of its own, its fight a piece of its own, and so has its death; after that the area's is back. With MSR_TRACE each change is told.
#include "../world/alpha_in_play.h"

#include "game/sound/game_music.h"
#include "game/sound/game_sounds.h"
#include "game/world/level_music.h"

namespace {

const char* const kSurface = "streams/music/t_m2_surface_arr1.wav";
const char* const kCaves = "streams/music/m_allarea_a99.wav";
const char* const kShown = "streams/music/m_boss_before99.wav";
const char* const kFight = "streams/music/m_boss_alpha_mn.wav";
const char* const kDeath = "streams/music/boss_go.wav";

CEntity& her() { return *game_entities().m_player.get(); }
bool is_open(const char* file) { return g_sounds->streams().is_there(StringId(file)); }
bool only(const char* file) {
    for (const char* const each : {kSurface, kCaves, kShown, kFight, kDeath})
        if (is_open(each) != (each == std::string_view(file))) return false;
    return true;
}
std::string open_now() {
    std::string all;
    for (const char* const each : {kSurface, kCaves, kShown, kFight, kDeath})
        if (is_open(each)) all += std::string(" ") + each;
    return all;
}

bool crossed = false;

void put_at(const char* place) {
    const CEntity* const its = thing(place);
    check(its, std::string("the level has ") + place);
    if (its) her().put_at(ground_under(her(), its->place.place()));
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    static std::string before;
    if (const std::string now = open_now(); std::getenv("MSR_TRACE") && now != before) std::printf("  %u:%s\n", frame, now.c_str()), before = now;
    if (frame < 120 || !game_entities().m_player.get()) return;
    const auto state = g_music->states().state();
    if (frame == 120) check(only(kSurface), "a new game's first level begins with its own music");
    if (frame == 400) put_at("TG_SetCheckpoint_001_Alpha_001");
    if (frame == 401) check(only(kSurface), "it goes on until she is in another area");
    if (frame > 401 && frame < 430) crossed |= is_open(kSurface) && is_open(kCaves);
    if (frame == 450) check(crossed && only(kCaves), "there it crosses into that one's");
    if (frame == 700) put_at("TG_Intro_Alpha");
    if (frame == 1050) check(only(kShown) && state == sound::MusicState::kRelax && !g_game->m17F8.empty(), "as the first Metroid is shown that scene's own plays");
    if (frame == 1150) check(only(kFight) && state == sound::MusicState::kCombat, "with the fight that of the fight begins, alone");
    if (frame == 1250) stands_at(her(), -3000, -9900);
    if (frame == 1299) check(only(kFight), "and it goes on");
    if (frame == 1300)
        for (int i = 0; i < 7; ++i) shoot(alpha(), kMissile, "core");
    if (frame == 1330) check(is_open(kDeath) && is_open(kFight) && state == sound::MusicState::kDeath, "as the Metroid dies that of its death begins, and that of the fight fades");
    if (frame == 1600) check(only(kDeath), "then it is alone");
    if (frame == 2000) check(only(kCaves) && state == sound::MusicState::kRelax && g_game->m17F8.empty(), "after that the area's is back, and nobody is fought");
}

}  // namespace

int main() { return play(2010, 19); }
