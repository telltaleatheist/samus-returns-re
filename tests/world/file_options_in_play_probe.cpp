// The game itself, without a window, with a file whose game was finished: its options at the title, by keys alone. The controls open our own page and Y the one for how loud the game is; the gallery leads to its own menu; B goes back to the file. The credits run with
// a picture of Samus at their end, each time the next of those that the file has, and lead back to the title. The file is marked as finished and given three of the pictures before all that, as the game's end would do it.
#include "title_by_keys.h"

#include "game/menus/ingame_menu.h"
#include "upgrades/loudness_page.h"

namespace {

const char* const kFile = "profile0";
constexpr SDL_Scancode kY = SDL_SCANCODE_J, kPadLeft = SDL_SCANCODE_LEFT;
constexpr int32_t kOptions = 23;
constexpr uint32_t kHerPictures = 0b10010001;   // the numbers 0, 4 and 7
const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-file-options-" + std::to_string(std::random_device()()));

int asked_for_controls = 0;
std::vector<SoundSettings> kept_loudness;

CreditsMode& credits() { return static_cast<CreditsMode&>(*g_game->find_mode(String("CREDITS"))); }
const LoudnessPage& page() { return *g_loudness_page; }

// Whether the file on the disk is whole, still that of the finished game, and has it that the credits' button was seen.
bool file_says(bool credits_seen) {
    Blackboard settings, common;
    const bool is_whole = saving().look_into(String(kFile), settings, common) == Saving::Found::kWhole;
    bool finished = false, seen = false;
    String level{""};
    settings.get(StringId("SETTINGS").hash(), StringId("GAME_COMPLETED"), &finished);
    settings.get(StringId("SETTINGS").hash(), StringId("CreditsButtonSeen"), &seen);
    common.get(StringId("PLAYER").hash(), StringId("ScenarioID"), &level);
    return is_whole && finished && seen == credits_seen && level == "s110_surfaceb";
}

bool to_options(uint32_t since) {
    let_all_go();
    if (rests_in(kOptions)) return true;
    if (!is_title() || menu().m_is_changing) return false;
    if (menu().m_state == 18) takes_button(2, since);
    else taps(kAccepts, since);
    return false;
}

// Through the credits by START twice, to the picture of that number and back to the title.
bool runs_credits(uint32_t since, uint16_t picture) {
    static bool is_seen = false;
    let_all_go();
    if (since == 0) is_seen = false;
    if (rests_in(kOptions)) return takes_button(2, since), false;
    if (is_mode("CREDITS")) {
        const float at = credits().m_seconds;
        push(SDL_SCANCODE_RETURN, at > 3.2f && !credits().m_goes_to_picture && !credits().m_picture_step && since % 20 < 2);
        if (credits().m_picture_step == 5) {
            if (!is_seen) check(credits().mDD && credits().m_shows_picture && credits().m_picture == picture && !credits().m_shows_time, "Samus stands at the end as in picture " + std::to_string(picture) + ", without a time");
            is_seen = true;
            taps(kAccepts, since);
        }
        return false;
    }
    push(SDL_SCANCODE_RETURN, false);
    return is_seen && is_title() && !menu().m_is_changing && (menu().m_state == 11 || menu().m_state == 12);
}

const Part kParts[] = {
    {"to the title", 900,
     [](uint32_t since) {
         if (since == 0) {
             g_game->set_in_profile("GAME_COMPLETED"), g_game->set_in_profile("AMIIBO_MENU_UNLOCKED");
             g_game->m_profile_board.set_bits(StringId("SETTINGS").hash(), StringId("SuitsUnlocked"), kHerPictures);
             script::call("Game.SaveNewGame");
             g_open_controls_page = [] { ++asked_for_controls; };
             g_keep_loudness = [](const SoundSettings& its) { kept_loudness.push_back(its); };
         }
         if (since == 30) check(file_says(false), "the file is one whose game was finished, and nobody has seen its credits' button");
         if (since == 31) g_game->ask_for_mode(String("MAINMENU"));
         return since > 31 && rests_in(12);
     }},
    {"to the file", 900,
     [](uint32_t since) {
         let_all_go();
         if (rests_in(18)) return true;
         if (is_title() && !menu().m_is_changing) taps(kAccepts, since);
         return false;
     }},
    {"its options", 300,
     [](uint32_t since) {
         if (since == 0) check(menu().m_big_buttons[2].m_badge->m_own.m_enabled, "the options are marked, as something in them is new");
         return to_options(since);
     }},
    {"a look at them", 100,
     [](uint32_t since) {
         if (since < 40) return false;
         save_both("options");
         const auto& buttons = menu().m_big_buttons;
         check(chosen() == 0 && says(buttons[0].m_label, "GUI_CONTROLS") && says(buttons[1].m_label, "GUI_GALLERY") && says(buttons[2].m_label, "GUI_CREDITS") && !buttons[3].m_base->m_own.m_enabled,
               "the controls are chosen, and below are the gallery and the credits, but no amiibo, though the game unlocked them");
         check(buttons[2].m_badge->m_own.m_enabled && !buttons[1].m_badge->m_own.m_enabled && file_says(true), "the credits are marked as new, and the file has it that they were seen");
         return true;
     }},
    {"the controls", 60,
     [](uint32_t since) {
         push(kAccepts, since == 12);
         if (since < 20) return false;
         check(asked_for_controls == 1 && rests_in(kOptions), "the first button opens our page for the controls, over the menu");
         return true;
     }},
    {"how loud", 90,
     [](uint32_t since) {
         if (since == 0) check(page().is_offered() && !page().is_open(), "how loud the game is can be set here");
         push(kY, since == 2 || since == 3);
         push(kPadLeft, since == 20 || since == 21);
         if (since == 40) check(page().is_open() && page().settings().all == 95, "Y opens the page for it, and left makes the game softer");
         if (since == 41) save_both("options_how_loud");
         push(kGoesBack, since == 50 || since == 51);
         if (since < 70) return false;
         check(!page().is_open() && rests_in(kOptions) && kept_loudness.size() == 1 && kept_loudness[0].all == 95, "B closes it and nothing else, and what was set is to be kept");
         return true;
     }},
    {"the gallery", 150,
     [](uint32_t since) {
         let_all_go();
         static bool is_there = false;
         if (rests_in(26)) return is_there = true, taps(kGoesBack, since), false;
         if (!rests_in(kOptions)) return false;
         if (!is_there) return takes_button(1, since), false;
         check(chosen() == 1, "the gallery leads to its own menu, and that back here");
         return true;
     }},
    {"back", 100,
     [](uint32_t since) {
         let_all_go();
         taps(kGoesBack, since);
         if (!rests_in(18)) return false;
         let_all_go();
         check(chosen() == 2 && !menu().m_big_buttons[2].m_badge->m_own.m_enabled, "B leads back to the file, whose options have no mark any more");
         return true;
     }},
    {"the options again", 300, to_options},
    {"the credits", 4000, [](uint32_t since) { return runs_credits(since, 0); }},
    {"from the title to the options", 1500, to_options},
    {"nothing is new", 1, [](uint32_t) { return check(!menu().m_big_buttons[2].m_badge->m_own.m_enabled && file_says(true), "the credits aren't new any more, and the file is as it was"), true; }},
    {"the credits again", 4000, [](uint32_t since) { return runs_credits(since, 4); }},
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
    const int failed = play(16000, 14);
    saving().keep_in(nullptr);
    std::filesystem::remove_all(folder);
    return failed;
}
