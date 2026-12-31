// The game itself, without a window, with a file whose game was finished: a new game over it asks how to play. Without an amiibo's gift the way to Fusion Mode leads nowhere; Normal asks at once, Hard says first what it is. Each of the three is begun by the keys
// alone and looked at in the first level: what harms Samus, which of her models are there, and what the file on the disk says. That one is marked as finished before all that, as Ridley's end would do it, and later given Fusion Mode, as an amiibo would.
#include "both_screens.h"

#include "game/combat/hit.h"
#include "game/engine/game_modes.h"
#include "game/graphics/held_model.h"
#include "game/menus/label.h"
#include "game/menus/main_menu.h"
#include "game/menus/sprite.h"
#include "game/text/texts.h"
#include "game/resource/resource_manager.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/model_component.h"

namespace {

const char* const kFile = "profile0";
constexpr SDL_Scancode kAccepts = SDL_SCANCODE_L, kGoesBack = SDL_SCANCODE_K, kPadUp = SDL_SCANCODE_UP, kPadDown = SDL_SCANCODE_DOWN;
const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-ways-to-play-" + std::to_string(std::random_device()()));

bool is_mode(const char* name) { return g_game->m_mode && g_game->m_mode->m_name == name; }
bool is_level(const char* name) { return is_mode("INGAME") && g_game->m_scenario == StringId(name) && !g_game->m_scenario_is_loading && !g_game->m_request.m_asked && game_entities().m_player.get(); }
CLowerScreenMenu& menu() { return static_cast<CLowerScreenMenu&>(*static_cast<MainMenuMode&>(*g_game->find_mode(String("MAINMENU"))).m_menu.get()); }
bool is_title() { return is_mode("MAINMENU") && static_cast<MainMenuMode&>(*g_game->find_mode(String("MAINMENU"))).m_menu.get(); }
bool rests_in(int32_t state) { return is_title() && menu().m_state == state && !menu().m_is_changing; }
int chosen() { return int(menu().m_chosen_big_button - menu().m_big_buttons.data()); }
bool says(const CLabel* label, const char* key) { return label && label->m_text == text::g_texts->find(StringId(key)); }

void push(SDL_Scancode key, bool down) {
    SDL_Event event{};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = key, event.key.down = down;
    keyboard->handle_event(event);
}
void let_all_go() {
    for (const SDL_Scancode each : {kAccepts, kGoesBack, kPadUp, kPadDown}) push(each, false);
}

// The key for two of every 24 steps.
void taps(SDL_Scancode key, uint32_t since) { push(key, since % 24 == 12 || since % 24 == 13); }

// To that button of the screen by the pad, and then on. Asked in every step.
void takes_button(int number, uint32_t since) {
    if (chosen() == number) return taps(kAccepts, since);
    push(kAccepts, false);
    taps(chosen() < number ? kPadDown : kPadUp, since);
}

// What the file on the disk says.
struct Kept {
    Saving::Found found = Saving::Found::kNothing;
    bool finished = false, hard_seen = false, fusion_seen = false;
    int32_t difficulty = -1;
    String level{""};
};
Kept on_disk(const char* name = kFile) {
    Blackboard settings, common;
    Kept its;
    its.found = saving().look_into(String(name), settings, common);
    const uint32_t of = StringId("SETTINGS").hash();
    settings.get(of, StringId("GAME_COMPLETED"), &its.finished);
    settings.get(of, StringId("HardModeButtonSeen"), &its.hard_seen);
    settings.get(of, StringId("FusionModeButtonSeen"), &its.fusion_seen);
    settings.get(of, StringId("Difficulty"), &its.difficulty);
    common.get(StringId("PLAYER").hash(), StringId("ScenarioID"), &its.level);
    return its;
}

// From the title through the files and the file's page to the ways to play.
bool to_ways(uint32_t since) {
    if (rests_in(42)) return let_all_go(), true;
    if (!is_title()) return false;
    const int32_t state = menu().m_state;
    let_all_go();
    if (menu().m_is_changing) return false;
    if (state == 18) takes_button(1, since);          // a new game
    else if (state == 40) takes_button(0, since);     // yes
    else taps(kAccepts, since);
    return false;
}

// From one of the questions, yes, through the story and into the first level.
bool begins(uint32_t since) {
    if (is_level("s000_surface")) return let_all_go(), true;
    let_all_go();
    if (!is_title() || menu().m_is_changing) return false;
    const int32_t state = menu().m_state;
    if (state == 41 || state == 44 || state == 46) takes_button(0, since);
    else taps(kAccepts, since);
    return false;
}

// How much of 10 from an enemy, and of 10 from spikes, she loses.
std::pair<float, float> is_harmed() {
    const auto one = [](uint32_t kinds) {
        CLifeComponent& hers = *life_of(her());
        hers.m_cannot_be_hurt = false;
        hers.set_life(hers.most(), true);
        Hit hit;
        hit.m_damage = 10, hit.m_kinds = kinds, hit.m_whatever = hit.m_without_reaction = true;
        const float before = hers.life();
        hers.hit(hit);
        const float lost = before - hers.life();
        hers.set_life(hers.most(), true);
        return lost;
    };
    return {one(0), one(kSpikes)};
}

bool has_fusion_models() {
    const auto* const model = static_cast<const CModelUpdaterComponent*>(her().way(Way::kModelUpdater));
    return model && model->m_held && model->m_held->m_file->name() == StringId("actors/characters/samusfusion/models/samusfpower.bcmdl").hash();
}

bool is_begun(int32_t difficulty, float factor) {
    const Kept its = on_disk();
    const auto [by_enemy, by_spikes] = is_harmed();
    std::printf("   difficulty %d on the disk; 10 of an enemy's is %g, of spikes %g; hard %d, fusion %d, fusion's models %d\n", its.difficulty, double(by_enemy), double(by_spikes), g_game->m_hard, g_game->m_fusion, has_fusion_models());
    return its.found == Saving::Found::kWhole && its.finished && its.difficulty == difficulty && its.level == "s000_surface" && g_game->m_hard == (difficulty == 1) && g_game->m_fusion == (difficulty == 2) && has_fusion_models() == (difficulty == 2) &&
           by_enemy == 10 * factor && by_spikes == 10;
}

bool back_to_title(uint32_t since) {
    if (since == 0) g_game->ask_for_mode(String("MAINMENU"));
    return rests_in(12);
}

// After a moment, for the picture.
bool looks(uint32_t since, const char* name) {
    if (since < 40) return false;
    save_both(name);
    return true;
}

const Part kParts[] = {
    {"to the title", 900,
     [](uint32_t since) {
         if (since == 0) {
             g_game->set_in_profile("GAME_COMPLETED");
             script::call("Game.SaveNewGame");
         }
         if (since == 30) check(on_disk().finished && !on_disk().hard_seen, "as one whose game was finished, and whose harder mode nobody has seen");
         return since >= 31 && back_to_title(since - 31);
     }},
    {"to the ways to play", 1500,
     [](uint32_t since) {
         static std::set<int32_t> seen;
         if (is_title()) seen.insert(menu().m_state);
         if (!to_ways(since)) return false;
         check(seen.contains(13) && seen.contains(18) && seen.contains(39) && seen.contains(40), "a new game over the file warns, asks, and then how to play");
         return true;
     }},
    {"a look at them", 100,
     [](uint32_t since) {
         if (!looks(since, "ways_locked")) return false;
         const auto& buttons = menu().m_big_buttons;
         check(chosen() == 0 && says(buttons[0].m_label, "GUI_NORMAL") && says(buttons[1].m_label, "GUI_HARD"), "Normal is chosen, and Hard is below it");
         check(buttons[1].m_badge->m_own.m_enabled, "Hard is marked as new");
         check(!*buttons[2].m_label->m_text.c_str() && buttons[2].m_badge->m_own.m_enabled, "the third button has a sign and no name");
         const Kept its = on_disk();
         check(its.found == Saving::Found::kWhole && its.hard_seen && !its.fusion_seen && its.finished && its.level == "s110_surfaceb", "that it was seen is in the file, whose game is still whole");
         return true;
     }},
    {"Fusion without the amiibo", 200,
     [](uint32_t since) {
         let_all_go();
         takes_button(2, since);
         if (since == 60) save_both("ways_locked_third");
         if (since < 150) return false;
         let_all_go();
         check(rests_in(42) && chosen() == 2, "pressing it leads nowhere");
         return true;
     }},
    {"Hard", 300,
     [](uint32_t since) {
         let_all_go();
         if (rests_in(43)) return true;
         if (rests_in(42)) takes_button(1, since);
         return false;
     }},
    {"what Hard is", 100,
     [](uint32_t since) {
         if (!looks(since, "hard_text")) return false;
         return true;
     }},
    {"on to its question", 300,
     [](uint32_t since) {
         let_all_go();
         if (rests_in(44)) return true;
         taps(kAccepts, since);
         return false;
     }},
    {"a look at it", 100, [](uint32_t since) { return looks(since, "hard_question"); }},
    {"back", 300,
     [](uint32_t since) {
         let_all_go();
         if (rests_in(42)) return check(chosen() == 1 && !menu().m_big_buttons[1].m_badge->m_own.m_enabled, "B leads back to Hard, which isn't new any more"), true;
         if (!menu().m_is_changing) taps(kGoesBack, since);
         return false;
     }},
    {"Hard again", 300,
     [](uint32_t since) {
         let_all_go();
         if (rests_in(43)) return true;
         if (rests_in(42)) takes_button(1, since);
         return false;
     }},
    {"a game in Hard", 3000, begins},
    {"it", 100,
     [](uint32_t since) {
         if (since < 60) return false;
         check(is_begun(1, CTunablePlayerLifeComponent::s_tunable.hard_mode_damage_factor), "the game is one in Hard: enemies harm more, the level doesn't");
         check(CTunablePlayerLifeComponent::s_tunable.hard_mode_damage_factor > 1, "by more than as usual");
         const Kept old = on_disk("profile0.erased-1");
         check(old.found == Saving::Found::kWhole && old.finished && old.difficulty < 1 && old.level == "s110_surfaceb", "the finished game is set aside");
         save_both("game_hard");
         return true;
     }},
    {"to the title again", 900, back_to_title},
    {"to the ways to play again", 1500, to_ways},
    {"Normal", 300,
     [](uint32_t since) {
         let_all_go();
         if (rests_in(41)) return true;
         if (rests_in(42)) takes_button(0, since);
         return false;
     }},
    {"a look at its question", 100, [](uint32_t since) { return looks(since, "normal_question"); }},
    {"a game in Normal", 3000, begins},
    {"it", 100,
     [](uint32_t since) {
         if (since < 60) return false;
         check(is_begun(0, 1), "the game is as usual again");
         g_game->set_in_profile("FusionMode");
         g_game->save_profile();
         return true;
     }},
    {"to the title with Fusion", 900, [](uint32_t since) { return since >= 30 && back_to_title(since - 30); }},
    {"to the ways to play with Fusion", 1500, to_ways},
    {"a look at them", 100,
     [](uint32_t since) {
         if (!looks(since, "ways_fusion")) return false;
         check(says(menu().m_big_buttons[2].m_label, "GUI_FUSION") && menu().m_big_buttons[2].m_badge->m_own.m_enabled && on_disk().fusion_seen, "Fusion is there, new, and seen now");
         return true;
     }},
    {"Fusion", 300,
     [](uint32_t since) {
         let_all_go();
         if (rests_in(45)) return true;
         if (rests_in(42)) takes_button(2, since);
         return false;
     }},
    {"what Fusion is", 100, [](uint32_t since) { return looks(since, "fusion_text"); }},
    {"a game in Fusion", 3000, begins},
    {"it", 100,
     [](uint32_t since) {
         if (since < 60) return false;
         check(is_begun(2, CTunablePlayerLifeComponent::s_tunable.fusion_damage_factor), "the game is one in Fusion Mode, with her other suit");
         save_both("game_fusion");
         return true;
     }},
};

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    static std::unique_ptr<file::Storage> storage;
    if (frame == kAsk) {
        std::filesystem::create_directories(folder);
        storage = open_save_files(folder.string() + "/");
        saving().keep_in(storage.get());
        game.begin_profile(String(kFile));
        check(script::call("Init.InitGameBlackboard"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s110_surfaceb"), String("ST_SG_Ridley"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    static size_t now = 0;
    static uint32_t began = kPut;
    if (frame < kPut || now == std::size(kParts)) return;
    const Part& part = kParts[now];
    const bool late = frame - began >= part.most;
    if (late) check(false, std::string(part.name) + ": it takes too long, in state " + std::to_string(is_title() ? menu().m_state : -1));
    if (!late && !part.step(frame - began)) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    ++now, began = frame + 1;
}

}  // namespace

int main() {
    void(&alpha), void(&fight_is_on), void(&press);  // of the first Metroid's
    const int failed = play(16000, 15);
    saving().keep_in(nullptr);
    std::filesystem::remove_all(folder);
    return failed;
}
