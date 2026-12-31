// The game itself, without a window, with a file whose game has won one quarter of the gallery's first image and all four of the second: by keys alone from the title to the images, where the new quarters open, on to one that is locked, and back. Then
// nothing is new any more, and that is in the file, too.
#include "title_by_keys.h"

#include "upgrades/one_view.h"

namespace {

const char* const kFile = "profile0";
constexpr SDL_Scancode kPadLeft = SDL_SCANCODE_LEFT, kPadRight = SDL_SCANCODE_RIGHT;
constexpr int32_t kOfFile = 18, kOptions = 23, kGallery = 26, kImages = 30;
const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-gallery-" + std::to_string(std::random_device()()));

bool is_marked(int button) { return menu().m_big_buttons[size_t(button)].m_badge->m_own.m_enabled; }
bool is_at_rest() { return rests_in(kImages) && !menu().m_gallery_is_busy && !menu().m_goes_to_image && menu().m_gallery_part == 0; }

// How many of the image's quarters are open, and how many are seen at all.
std::string quarters() {
    int open = 0, seen = 0;
    for (const GalleryQuarter& each : menu().m_quarters) {
        open += !each.m_lock.get()->m_own.m_enabled;
        seen += each.m_image.get()->m_own.m_enabled;
    }
    return std::to_string(open) + std::to_string(seen);
}
bool shows_whole() { return menu().m_complete_images.get()->m_own.m_enabled && menu().m_picture_center.get()->m_own.m_color.a == 1; }
std::string number() {
    std::string text;
    for (const uint16_t each : menu().m_gallery_text.get()->m_text) text += char(each);
    return text;
}

// How much of our bar is seen over the image.
float bar() {
    const auto over = g_one_view->parts({0, 0, 1920, 1080});
    return over.size() == 2 && over[0].seen == over[1].seen ? over[0].seen : -1;
}

// What the file on the disk has as seen of the first three.
bool file_says(int32_t first, int32_t second) {
    Blackboard settings, common;
    const bool is_whole = saving().look_into(String(kFile), settings, common) == Saving::Found::kWhole;
    int32_t seen[3] = {};
    for (int32_t i = 0; i < 3; ++i) settings.get(StringId("SETTINGS").hash(), StringId(name_of_quarters_seen(i).c_str()), &seen[i]);
    return is_whole && seen[0] == first && seen[1] == second && seen[2] == 0;
}

void let_go() {
    let_all_go();
    for (const SDL_Scancode each : {kPadLeft, kPadRight}) push(each, false);
}

// By A from the title, through the file and what it says on the way.
bool to_options(uint32_t since) {
    let_all_go();
    if (rests_in(kOptions)) return true;
    if (!is_title() || menu().m_is_changing) return false;
    if (menu().m_state == kOfFile) takes_button(2, since);
    else taps(kAccepts, since);
    return false;
}

const Part kParts[] = {
    {"to the title", 900,
     [](uint32_t since) {
         if (since == 0) {
             g_game->m_board.set(StringId("GAME_PROGRESS").hash(), StringId("s000_surface_PROGRESS"), int32_t{4});
             g_game->m_board.set(StringId("GAME_PROGRESS").hash(), StringId("s010_area1_PROGRESS"), int32_t{14});
             script::call("Game.SaveNewGame");
         }
         if (since == 31) g_game->ask_for_mode(String("MAINMENU"));
         return since > 31 && rests_in(12);
     }},
    {"to its options", 1500, to_options},
    {"the gallery", 300,
     [](uint32_t since) {
         let_go();
         if (since == 0) check(is_marked(1) && file_says(0, 0), "the gallery is marked in the options, as nothing of it was seen yet");
         if (since == 80) {
             save_both("gallery");
             const auto& buttons = menu().m_big_buttons;
             check(rests_in(kGallery) && chosen() == 0 && says(buttons[0].m_label, "GUI_CHOZO_STORY") && is_marked(0), "it has the images of the areas, which are marked");
             check(!buttons[1].m_base->m_own.m_enabled && !buttons[2].m_base->m_own.m_enabled && !buttons[3].m_base->m_own.m_enabled, "and nothing of what an amiibo opens");
         }
         if (rests_in(kOptions)) takes_button(1, since);
         return since > 80;
     }},
    {"a quarter opens", 400,
     [](uint32_t since) {
         let_go();
         if (rests_in(kGallery)) return taps(kAccepts, since), false;
         if (!rests_in(kImages)) return false;
         static int opens = 0;
         if (menu().m_quarters[0].m_opening.m_runs && ++opens) {
             static float most = 0;
             if (opens > 12) most = std::max(most, bar());
             if (opens == 90) check(most == 0, "our bar with the number stays away while it opens, whatever is pressed");
             if (opens == 10) check(quarters() == "01" && number() == "1 / 10", "the first image comes with its quarter locked, which begins to open");
             for (const int at : {15, 45, 75, 85, 90}) if (opens == at) save_both("gallery_opens_" + std::to_string(at));
             taps(kGoesBack, uint32_t(opens));              // that does nothing meanwhile
         }
         if (!is_at_rest() || !opens) return false;
         check(opens > 90 && quarters() == "11" && !shows_whole(), "three seconds later it is open, and the three others show only a padlock");
         return true;
     }},
    {"it is in the file", 60,
     [](uint32_t since) {
         let_go();
         if (since < 40) return false;
         save_both("gallery_quarter");
         check(file_says(1, 0) && rests_in(kImages), "that it was seen is in the file at once");
         const auto over = g_one_view->parts({0, 0, 1920, 1080});
         check(over.size() == 2 && over[0].to.y > 950 && over[1].to.y > 950 && over[0].to.x > 0 && over[0].to.x + over[0].to.width < over[1].to.x && over[1].to.x + over[1].to.width < 1920 &&
                   over[1].to.y + over[1].to.height <= 1080,
               "of the lower screen only the way back and the number lie over the view, next to each other at its bottom");
         return true;
     }},
    {"the next one opens and becomes whole", 700,
     [](uint32_t since) {
         let_go();
         push(kPadRight, since == 2 || since == 3);
         static bool is_saved = false;
         if (menu().m_unlock_flare.get()->m_own.m_enabled && menu().m_unlock_bars.get()->m_own.m_enabled && !std::exchange(is_saved, true)) save_both("gallery_completes");
         if (since < 30 || !is_at_rest()) return false;
         check(number() == "2 / 10" && shows_whole(), "the pad's right leads to the second, whose four quarters open one after the other until all of it is seen");
         return true;
     }},
    {"a large picture", 200,
     [](uint32_t since) {
         let_go();
         if (since == 40) save_both("gallery_whole"), check(file_says(1, 4) && bar() == 1, "and that is in the file. Our bar is there again");
         if (since == 70) check(bar() == 1, "it stays for two and a half seconds");
         if (since == 78) save_both("gallery_fades"), check(bar() > 0 && bar() < 1, "and fades");
         if (since == 100) save_both("gallery_alone"), check(bar() == 0, "until only the image is seen");
         push(kPadUp, since == 101);
         if (since == 104) check(bar() == 1 && number() == "2 / 10", "any press brings it back");
         return since == 105;
     }},
    {"a locked one", 200,
     [](uint32_t since) {
         let_go();
         push(kPadRight, since == 2 || since == 3);
         if (since < 60 || !is_at_rest()) return false;
         save_both("gallery_locked");
         check(number() == "3 / 10" && quarters() == "00" && !shows_whole(), "of the third there are only four padlocks");
         return true;
     }},
    {"back two images", 200,
     [](uint32_t since) {
         let_go();
         push(kPadLeft, since == 2 || since == 3 || since == 50 || since == 51 || since == 100 || since == 101);
         if (since == 49) check(number() == "2 / 10" && shows_whole() && is_at_rest(), "the pad's left leads back to the second, which is whole at once");
         if (since < 140) return false;
         check(number() == "1 / 10" && quarters() == "11" && is_at_rest(), "and to the first, before which there is none");
         return true;
     }},
    {"back to the file", 400,
     [](uint32_t since) {
         let_go();
         static bool in_gallery = false, in_options = false;
         if (rests_in(kGallery) && !in_gallery) in_gallery = true, check(!is_marked(0), "B leads back to the gallery, where nothing is new now");
         if (rests_in(kOfFile)) return check(in_gallery, "and on to the file"), true;
         if (rests_in(kOptions) && !std::exchange(in_options, true)) check(chosen() == 1 && !is_marked(1), "and to the options, with the gallery chosen and not marked");
         if (!menu().m_is_changing) taps(kGoesBack, since);
         return false;
     }},
    {"the options again", 300, to_options},
    {"the images again", 400,
     [](uint32_t since) {
         let_go();
         if (rests_in(kOptions)) return takes_button(1, since), false;
         if (rests_in(kGallery)) return taps(kAccepts, since), false;
         if (!is_at_rest()) return false;
         check(number() == "1 / 10" && quarters() == "11", "coming again nothing opens anew");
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
    const int failed = play(16000, 22);
    saving().keep_in(nullptr);
    std::filesystem::remove_all(folder);
    return failed;
}
