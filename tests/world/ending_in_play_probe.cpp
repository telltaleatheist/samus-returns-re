// The game itself, without a window, from the credits of its end to the title. The surface's script asks for them as Ridley's end does; once they are over the surface is there again, the file is one whose game was finished, and the scene `postcredits` plays. The first time
// a message says what was won, and A leads from it to the title, whose file shows its marks. Going on with it leads to the last save; finished once more the credits can be skipped, and the scene leads straight to the title. Before all that a save fails, and costs nothing.
#include "both_screens.h"

#include "game/engine/credits_scenes.h"
#include "game/engine/fades.h"
#include "game/engine/game_modes.h"
#include "game/graphics/animation_nodes.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/label.h"
#include "game/menus/main_menu.h"
#include "game/menus/sprite.h"
#include "game/text/texts.h"
#include "game/world/animation_component.h"
#include "game/world/cutscene.h"
#include "game/world/sub_areas.h"
#include "upgrades/one_view.h"

namespace {

const char *const kSurface = "s110_surfaceb", *const kFile = "profile0";

// The folder for the saves, which can stop to work.
struct Saves : file::Storage {
    std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-ending-in-play-" + std::to_string(std::random_device()()));
    std::unique_ptr<file::Storage> its;
    bool works = true;
    int refused = 0;
    Saves() {
        std::filesystem::create_directories(folder);
        its = open_save_files(folder.string() + "/");
    }
    file::Status read(const std::string& path, std::vector<uint8_t>* out) override { return its->read(path, out); }
    file::Status size(const std::string& path, uint64_t* out) override { return its->size(path, out); }
    std::vector<std::string> files(const std::string& of) override { return its->files(of); }
    file::Status write(const std::string& path, const uint8_t* data, size_t size) override { return works ? its->write(path, data, size) : (++refused, file::Status::NoSize); }
    bool has_folder(const std::string& of) override { return its->has_folder(of); }
    file::Status move(const std::string& of, const std::string& to) override { return its->move(of, to); }
    file::Status remove_folder(const std::string& of, const std::string& last) override { return its->remove_folder(of, last); }
};
Saves* saves = nullptr;

CreditsMode& credits() { return static_cast<CreditsMode&>(*g_game->find_mode(String("CREDITS"))); }
MainMenuMode& title() { return static_cast<MainMenuMode&>(*g_game->find_mode(String("MAINMENU"))); }
CLowerScreenMenu* titles_menu() { return static_cast<CLowerScreenMenu*>(title().m_menu.get()); }
CIngameMenu* menu() { return static_cast<CIngameMenu*>(g_game->m_menu_of_play.get()); }
bool is_mode(const char* name) { return g_game->m_mode && g_game->m_mode->m_name == name; }
bool is_level(const char* name) { return g_game->m_scenario == StringId(name) && !g_game->m_scenario_is_loading && !g_game->m_request.m_asked; }
void push(SDL_Scancode key, bool down) {
    SDL_Event event{};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = key, event.key.down = down;
    keyboard->handle_event(event);
}

// What the file on the disk says.
struct Kept {
    Saving::Found found = Saving::Found::kNothing;
    bool finished = false;
    uint32_t pictures = 0;
    String level{""};
};
Kept on_disk() {
    Blackboard settings, common;
    Kept its;
    its.found = saving().look_into(String(kFile), settings, common);
    settings.get(StringId("SETTINGS").hash(), StringId("GAME_COMPLETED"), &its.finished);
    settings.get_bits(StringId("SETTINGS").hash(), StringId("SuitsUnlocked"), &its.pictures);
    common.get(StringId("PLAYER").hash(), StringId("ScenarioID"), &its.level);
    return its;
}


constexpr SDL_Scancode kAccepts = SDL_SCANCODE_L;
bool is_in_room() { return g_sub_areas && g_sub_areas->now() && g_sub_areas->now()->m_area->m_name == StringId("collision_camera_021"); }

// Beside her ship, in the room of Ridley's fight, where he dies: the camera keeps that place through the credits, and with it the room whose script begins the scene after them.
bool to_ship(uint32_t since) {
    if (!is_level(kSurface) || !game_entities().m_player.get() || since < 20) return false;
    static uint32_t there = 0;
    if (const CEntity* const ship = thing("LE_SamusShip"); there++ == 0 && ship) stands_at(her(), ship->place.place().x + 600, ship->place.place().y + 100);
    if (there < 60 || !is_in_room()) return false;
    there = 0;
    return true;
}

// The credits as the script begins them once he is dead, after his last scene.
bool asks_for_credits(uint32_t since) {
    if (since == 0) check(script::call("s110_surfaceb.OnRidleyDead"), "the surface's script is told that Ridley is dead");
    return is_mode("CREDITS") && is_level("s020_credits") && credits().m_seconds > 3.2f;
}

bool leaves_credits(uint32_t since) {
    if (!is_mode("CREDITS")) return push(SDL_SCANCODE_RETURN, false), push(kJumps, false), true;
    if (credits().m_picture_step < 5) push(SDL_SCANCODE_RETURN, since % 20 < 2 && !credits().m_goes_to_picture);
    else push(kJumps, since % 60 < 2);
    return false;
}

// From the credits' end to the scene's, and what is seen meanwhile.
struct After {
    std::vector<std::string> takes;
    uint32_t over = 0;                               // since when the scene is over
    bool nobody = true, no_hud = true;
} after;

bool sees_scene(uint32_t since) {
    static bool played = false;
    if (since == 0) after = {}, played = false;
    if (is_mode("MAINMENU")) return played;           // its last step asks for the title by itself
    if (g_cutscenes.plays()) {
        played = true;
        const std::string name = g_cutscenes.take().m_name.c_str();
        if (after.takes.empty() || after.takes.back() != name) after.takes.push_back(name);
        after.nobody &= !game_entities().m_player.get() && is_level(kSurface);
        after.no_hud &= !menu() || menu()->m_state == CIngameMenu::kResting;
        if (since % 90 == 45) save_both("scene_" + std::to_string(10000 + since));
        return false;
    }
    return played;
}

bool is_scene_right() {
    return after.nobody && after.no_hud && after.takes == std::vector<std::string>{"cutscenes/postcredits/takes/10/postcredits10.bmscu"};
}

bool shows_message(int number, const char* key) {
    const CLabel* const message = menu() ? menu()->m_pop_up_message.get() : nullptr;
    return message && menu()->m_state == CIngameMenu::kEndingMessage && !menu()->m_is_changing && menu()->m_ending_message == number && message->m_text == text::g_texts->find(StringId(key)) &&
           menu()->m_pop_up.get()->m_own.m_color.a >= 1 && g_one_view->shown() == OneView::Shown::kMenu;
}

// A leads from the title to the files, and to the first of them.
bool to_files(uint32_t since) {
    push(kAccepts, since % 60 < 2);
    if (!is_mode("MAINMENU") || !titles_menu() || titles_menu()->m_state != 13) return false;
    push(kAccepts, false);
    return true;
}

const Part kParts[] = {
    {"a save that fails", 60,
     [](uint32_t since) {
         static Kept before;
         if (since == 0) {
             before = on_disk();
             check(before.found == Saving::Found::kWhole && !before.finished && !g_game->is_finished(), "the file is there, and its game wasn't finished");
             saves->works = false;
             script::call("Game.SaveGameComplete");
         }
         if (since < 30) return false;
         const Kept now = on_disk();
         check(saves->refused > 0 && now.found == Saving::Found::kWhole && !now.finished && now.level == before.level.c_str(), "as saving fails the save that was there is still whole");
         saves->works = true;
         g_game->m_profile_board.set(StringId("SETTINGS").hash(), StringId("GAME_COMPLETED"), false);
         return true;
     }},
    {"to her ship", 900, to_ship},
    {"the credits", 2500, asks_for_credits},
    {"through them", 4000,
     [](uint32_t since) {
         if (since == 0) check(!credits().m_can_be_skipped && !g_game->m_was_finished_before, "the first time they can't be skipped"), credits().m_can_be_skipped = true;   // to be quick
         return leaves_credits(since);
     }},
    {"the scene after them", 2000,
     [](uint32_t since) {
         if (!sees_scene(since)) return false;
         check(is_scene_right(), "on the surface the scene after the credits plays, without a player and a HUD");
         const Kept its = on_disk();
         check(g_game->is_finished() && its.found == Saving::Found::kWhole && its.finished && its.level == "s000_surface" && its.pictures == 1u << 2, "the file is one whose game was finished, with its picture, and goes on from its last save");
         return true;
     }},
    {"the message", 300,
     [](uint32_t since) {
         if (!shows_message(0, "GUI_ENDING_HARD_MODE_UNLOCKED")) return false;
         check(since > 60, "after a moment the message is there, over the view");
         save_both("message");
         return true;
     }},
    {"the title", 400,
     [](uint32_t since) {
         static bool stays = true, has_second = false;
         if (since < 120) return stays &= shows_message(0, "GUI_ENDING_HARD_MODE_UNLOCKED"), false;
         push(kAccepts, since < 122);
         has_second |= shows_message(1, "GUI_ENDING_AMIIBO_GALLERY_AVAILABLE");
         if (!is_mode("MAINMENU") || !titles_menu() || titles_menu()->m_state != 12) return false;
         check(stays && !has_second && !g_cutscenes.plays(), "it stays until A, which leads to the title: without gift bags nothing is said about amiibo");
         return true;
     }},
    {"a look at it", 200,
     [](uint32_t since) {
         if (since < 150) return false;
         save_both("title");
         return true;
     }},
    {"the files", 300,
     [](uint32_t since) {
         if (!to_files(since)) return false;
         const auto& slot = titles_menu()->m_slots[0];
         check(slot.m_file->m_is_there && slot.m_file->m_is_completed && slot.m_federation.get()->m_own.m_visible && slot.m_weave.get()->m_own.m_visible, "the file shows that its game was finished");
         check(!titles_menu()->m_slots[1].m_file->m_is_completed && !titles_menu()->m_slots[2].m_file->m_is_there, "the others don't");
         return true;
     }},
    {"a look at them", 100,
     [](uint32_t since) {
         if (since < 60) return false;
         save_both("files");
         return true;
     }},
    {"the hatchling", 1500,
     [](uint32_t since) {
         push(kAccepts, since < 2);
         static std::vector<std::string> played;
         static const Action* last = nullptr;
         const CEntity* const baby = game_entities().find(StringId("LE_Baby"));
         const CAnimationComponent* const its = baby && baby->on ? animation_of(*baby) : nullptr;
         if (const Action* const now = its ? its->action_in("FullBody") : nullptr; now && now != last) played.push_back((last = now)->name.c_str());
         if (titles_menu()->m_state == 18 && (since == 120 || since == 400)) save_both(since == 120 ? "hatchling" : "hatchling-later");
         if (since < 1400) return false;
         std::string all;
         for (const std::string& each : played) all += " " + each;
         std::printf("  the hatchling:%s\n", all.c_str());
         const auto floats = std::ranges::count_if(played, [](const std::string& each) { return each.starts_with("relax") && each != "relaxout"; });
         check(titles_menu()->m_state == 18 && floats + std::ranges::count(played, "exit") > 2, "in her ship the hatchling goes from one action to another");
         return true;
     }},
    {"on with the file", 900,
     [](uint32_t since) {
         push(kAccepts, since % 60 < 2);
         if (titles_menu() && titles_menu()->m_state == 18 && since % 60 == 50) save_both("file");
         if (!is_mode("INGAME") || !is_level("s000_surface") || !game_entities().m_player.get()) return false;
         push(kAccepts, false);
         check(g_game->is_finished(), "it goes on from its last save, as one whose game was finished");
         return true;
     }},
    {"to the surface again", 900,
     [](uint32_t since) {
         if (since == 60) script::call("Game.LoadScenario", {"c10_samus", kSurface, "ST_SG_Ridley", "", 1.0f});
         return since > 60 && to_ship(since - 60);
     }},
    {"the credits again", 2500, asks_for_credits},
    {"through them again", 4000,
     [](uint32_t since) {
         if (since == 0) check(credits().m_can_be_skipped && g_game->m_was_finished_before, "the second time they can be skipped");
         return leaves_credits(since);
     }},
    {"the scene again", 2000,
     [](uint32_t since) {
         if (!sees_scene(since)) return false;
         check(is_scene_right() && on_disk().finished, "the scene plays again");
         return true;
     }},
    {"the title again", 600,
     [](uint32_t) {
         static bool said = false;
         said |= menu() && menu()->m_state == CIngameMenu::kEndingMessage;
         if (!is_mode("MAINMENU") || !titles_menu() || titles_menu()->m_state != 12) return false;
         check(!said, "and leads to the title without the message");
         return true;
     }},
};

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        saving().keep_in(saves);
        game.begin_profile(String(kFile));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String(kSurface), String("ST_SG_Ridley"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    static size_t now = 0;
    static uint32_t began = kPut;
    if (frame < kPut || now == std::size(kParts)) return;
    const Part& part = kParts[now];
    const bool late = frame - began >= part.most;
    if (late) check(false, std::string(part.name) + ": it takes too long");
    if (!late && !part.step(frame - began)) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    ++now, began = frame + 1;
}

}  // namespace

int main() {
    void(&alpha), void(&fight_is_on), void(&press);  // of the first Metroid's
    saves = new Saves;
    const int failed = play(20000, 17);
    std::filesystem::remove_all(saves->folder);
    return failed;
}
