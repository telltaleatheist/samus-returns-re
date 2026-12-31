// The game itself, without a window: three gift bags open what an amiibo opens in the gallery, before the game was ever finished. Then from the title into the pictures of Metroid II and the concept art by keys, into the music by a
// gamepad's buttons, and out of each again. What is new is marked until it was seen, which goes into the file; the bar at the bottom fades over pictures, but not over the music; and after the music the menu has its own again.
#include "title_by_keys.h"
#include "made_up_pad.h"

#include "game/sound/game_music.h"
#include "upgrades/gift_bags.h"
#include "upgrades/one_view.h"

namespace {

const char* const kFile = "profile0";
constexpr SDL_Scancode kPadLeft = SDL_SCANCODE_LEFT, kPadRight = SDL_SCANCODE_RIGHT;
constexpr int32_t kOfFile = 18, kOptions = 23, kGallery = 26, kMetroid2 = 31, kConceptArt = 32, kMusic = 33;
const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-gallery-extras-" + std::to_string(std::random_device()()));

bool is_marked(int button) { return menu().m_big_buttons[size_t(button)].m_badge->m_own.m_enabled; }
bool is_at_rest(int32_t state) { return rests_in(state) && !menu().m_goes_to_image && menu().m_gallery_part == 0; }
std::string text_of(const CLabel* label) {
    std::string text;
    for (const uint16_t each : label->m_text) text += char(each);
    return text;
}
std::string number() { return text_of(menu().m_gallery_text.get()); }

// The picture on the upper screen has the whole of it, and none of it is black.
bool shows_picture(const char* name) {
    const CSprite& its = *menu().m_picture_left.get();
    return menu().m_top_gallery.get()->m_own.m_enabled && menu().m_complete_images.get()->m_own.m_enabled && its.m_own.m_enabled && its.m_drawn && its.m_picture && its.m_picture->m_name == name && menu().m_top_fade.get()->m_own.m_color.a == 0;
}

// How much of our bar is seen.
float bar() {
    const auto over = g_one_view->parts({0, 0, 1920, 1080});
    return over.size() == 2 && over[0].seen == over[1].seen ? over[0].seen : -1;
}

// Which of the pieces that the game knows plays now.
std::set<std::string> plays_now() {
    std::set<std::string> all;
    for (const auto& each : g_music->pieces())
        if (g_music->plays(each.name, sound::kAllMusic)) all.insert(each.name.c_str());
    return all;
}
std::set<std::string> of_menu;

// What the file on the disk says of the three, a digit each.
std::string file_says(const char* what) {
    saving().finish();                               // it is written beside the game
    Blackboard settings, common;
    if (saving().look_into(String(kFile), settings, common) != Saving::Found::kWhole) return "";
    std::string all;
    for (const char* const part : {"GalleryMetroidII", "GalleryConceptArt", "GalleryMusic"}) {
        bool is_set = false;
        settings.get(StringId("SETTINGS").hash(), StringId((std::string(part) + what).c_str()), &is_set);
        all += is_set ? '1' : '0';
    }
    return all;
}

void let_go() {
    let_all_go();
    for (const SDL_Scancode each : {kPadLeft, kPadRight}) push(each, false);
}

// Out of a part of the gallery: its button is chosen, and what was seen isn't marked any more.
bool is_back(int button, const char* marked, const char* seen) {
    if (!rests_in(kGallery)) return false;
    std::string marks;
    for (int i = 1; i < 4; ++i) marks += is_marked(i) ? '1' : '0';
    check(chosen() == button && marks == marked, "back in the gallery its button is chosen, and only what wasn't seen is marked: " + marks);
    check(file_says("Seen") == seen, "and so it is in the file");
    return true;
}

// By the gamepad's button, for two of every 24 steps.
void taps_pad(const char* button, uint32_t since) { press(button, since % 24 == 12 || since % 24 == 13); }

const Part kParts[] = {
    {"three bags", 200,
     [](uint32_t since) {
         if (since == 0) {
             script::call("Game.SaveNewGame");
             g_gift_bags->set(GiftSetting::kPlay);
         }
         if (since < 31) return false;
         check(file_says("Unlocked") == "000", "nothing of it is open in a new file");
         GiftBook book = g_gift_bags->book();
         book.of(Gift::kMetroid2Art) = book.of(Gift::kConceptArt) = book.of(Gift::kMusic) = 1;
         write_gifts(g_game->m_board, book);
         for (const Gift each : {Gift::kMetroid2Art, Gift::kConceptArt, Gift::kMusic}) check(g_gift_bags->use(each) && !g_gift_bags->use(each), "each bag opens its part, once");
         check(file_says("Unlocked") == "111", "which is in the file at once");
         g_game->ask_for_mode(String("MAINMENU"));
         return true;
     }},
    {"to the file's options", 2400,
     [](uint32_t since) {
         let_all_go();
         if (rests_in(kOptions)) return true;
         if (!is_title() || menu().m_is_changing) return false;
         if (menu().m_state == kOfFile) takes_button(2, since);
         else taps(kAccepts, since);
         return false;
     }},
    {"the gallery", 300,
     [](uint32_t since) {
         let_go();
         if (since == 0) check(is_marked(1), "the gallery is marked there");
         if (rests_in(kOptions)) takes_button(1, since);
         if (since < 80 || !rests_in(kGallery)) return false;
         save_both("extras_gallery");
         const auto& buttons = menu().m_big_buttons;
         check(says(buttons[1].m_label, "GUI_METROID_II_ART") && says(buttons[2].m_label, "GUI_CONCEPT_ART") && says(buttons[3].m_label, "GUI_MUSIC") && is_marked(1) && is_marked(2) && is_marked(3), "all three are there, and marked");
         of_menu = plays_now();
         check(of_menu.contains("m_select99"), "the menu has its tune");
         return true;
     }},
    {"into Metroid II", 300,
     [](uint32_t since) {
         let_go();
         if (rests_in(kGallery)) return takes_button(1, since), false;
         if (!is_at_rest(kMetroid2)) return false;
         save_both("extras_metroid_2");
         check(shows_picture("metroidgallery000") && number() == "1 / 37" && bar() == 1, "its first picture, and our bar with the number");
         check(file_says("Seen") == "100" && plays_now() == of_menu, "that it was seen is in the file at once. The menu's tune goes on");
         return true;
     }},
    {"to the last and the first", 300,
     [](uint32_t since) {
         let_go();
         push(kPadLeft, since == 2 || since == 3);
         push(kPadRight, since == 60 || since == 61 || since == 120 || since == 121);
         if (since == 50) save_both("extras_metroid_2_last"), check(is_at_rest(kMetroid2) && shows_picture("metroidgallery036") && number() == "37 / 37", "the pad's left leads around to the last one");
         if (since == 110) check(is_at_rest(kMetroid2) && shows_picture("metroidgallery000") && number() == "1 / 37", "its right to the first");
         if (since == 170) check(is_at_rest(kMetroid2) && shows_picture("metroidgallery001") && number() == "2 / 37", "and to the second");
         return since == 175;
     }},
    {"alone", 200,
     [](uint32_t since) {
         let_go();
         if (since < 100) return false;
         save_both("extras_metroid_2_alone");
         check(bar() == 0, "with nothing pressed the bar fades");
         return true;
     }},
    {"out of it", 200, [](uint32_t since) { return let_go(), push(kGoesBack, since == 2 || since == 3), is_back(1, "011", "100"); }},
    {"into the concept art", 300,
     [](uint32_t since) {
         let_go();
         if (rests_in(kGallery)) return takes_button(2, since), false;
         if (!is_at_rest(kConceptArt)) return false;
         save_both("extras_concept_art");
         check(shows_picture("ConceptArtLeft1") && number() == "1 / 35" && bar() == 1 && file_says("Seen") == "110", "its first picture");
         return true;
     }},
    {"B while it changes", 200,
     [](uint32_t since) {
         let_go();
         push(kPadRight, since == 2 || since == 3);
         push(kGoesBack, since == 6 || since == 7);
         return is_back(2, "001", "110");
     }},
    {"into the music by a gamepad", 300,
     [](uint32_t since) {
         let_go();
         if (rests_in(kGallery)) return taps_pad(chosen() == 3 ? "a" : "down", since), false;
         press("a", false), press("down", false);
         if (!is_at_rest(kMusic)) return false;
         check(says(menu().m_top_text.get(), "GUI_AMIIBO_MUSIC_GALLERY_TRACK_1") && menu().m_top_text.get()->m_own.m_enabled && menu().m_top_text.get()->m_own.m_color.a == 1, "the first piece's name is on the upper screen");
         check(number() == "1 / 21" && file_says("Seen") == "111" && !menu().m_complete_images.get()->m_own.m_enabled, "and its number below");
         return true;
     }},
    {"it plays", 200,
     [](uint32_t since) {
         if (since < 100) return false;
         save_both("extras_music");
         check(plays_now().contains("m_prologue99") && !plays_now().contains("m_select99"), "it plays in place of the menu's tune");
         check(bar() == 1, "and our bar stays, though nothing is pressed");
         return true;
     }},
    {"the next and the last", 300,
     [](uint32_t since) {
         press("right", since == 2 || since == 3);
         press("left", since == 60 || since == 61 || since == 120 || since == 121);
         if (since == 55) check(number() == "2 / 21" && says(menu().m_top_text.get(), "GUI_AMIIBO_MUSIC_GALLERY_TRACK_2") && !plays_now().contains("m_prologue99"), "the pad's right leads to the second");
         if (since < 200) return false;
         save_both("extras_music_last");
         check(number() == "21 / 21" && plays_now().contains("k_matad_result"), "left, around to the last");
         return true;
     }},
    {"out of the music", 300,
     [](uint32_t since) {
         press("b", since == 2 || since == 3);
         if (since < 60) return false;
         check(is_back(3, "000", "111") && plays_now() == of_menu, "B: the menu has its own tune again");
         save_both("extras_seen");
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
    void(&alpha), void(&fight_is_on);                // of the first Metroid's
    const int failed = play(16000, 30);
    saving().keep_in(nullptr);
    std::filesystem::remove_all(folder);
    return failed;
}
