// The game itself, without a window: half hours pass, and bags come into the game's own blackboard, its checkpoint and its file on the disk. Back after a death, from the last save, from a copy, in a new game over the old one, and after the ending.
// The time played is set, not waited for.
#include "title_by_keys.h"

#include <cmath>
#include <fstream>
#include <iterator>

#include "platform/system/close_request.h"
#include "upgrades/gift_bags.h"

namespace {

const char* const kFile = "profile0";
const char* const kCopy = "profile1";
constexpr float kBag = 1800;
const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-gift-bags-" + std::to_string(std::random_device()()));

bool is_there() { return is_mode("INGAME") && !g_game->m_scenario_is_loading && !g_game->m_request.m_asked && game_entities().m_player.get(); }
bool has_section(Blackboard& board) { return board.has_section(StringId("GIFT_BAGS").hash()); }

int all_held(const GiftBook& book) {
    int all = 0;
    for (const int each : book.held) all += each;
    return all;
}
bool has_all_permanent(const GiftBook& book) {
    for (size_t i = 0; i < kGifts; ++i)
        if (gift_kind(Gift(i)).is_permanent() && book.held[i] != 1) return false;
    return true;
}

GiftBook on_disk(const char* name, float* seconds = nullptr) {
    Blackboard settings, common;
    if (saving().look_into(String(name), settings, common) != Saving::Found::kWhole) return {};
    float time = 0;
    common.get(StringId("GAME").hash(), StringId("TotalPlayTime"), &time);
    if (seconds) *seconds = time;
    return read_gifts(common, gift_bags_due(time));
}

std::map<std::string, std::string> files_of(const char* name) {
    std::map<std::string, std::string> all;
    for (const auto& each : std::filesystem::directory_iterator(folder / name)) {
        std::ifstream from(each.path(), std::ios::binary);
        all[each.path().filename().string()] = std::string(std::istreambuf_iterator<char>(from), {});
    }
    return all;
}

void saves() { g_game->save(String("test"), String("[MANTAIN]"), true, {}); }
std::map<std::string, std::string> files_before;
GiftBook saved;

const Part kParts[] = {
    {"none", 200,
     [](uint32_t since) {
         if (since == 0) g_game->m_time_played = 20 * kBag;
         if (since == 30) saves(), g_game->m_time_played = 20 * kBag;
         if (since < 60) return false;
         files_before = files_of(kFile);
         return check(!has_section(g_game->m_board) && on_disk(kFile).state == GiftBook::State::kNone && files_before.size() > 2, "with none nothing comes, and the file has nothing of ours"), true;
     }},
    {"less than half an hour", 200,
     [](uint32_t since) {
         if (since == 0) g_gift_bags->set(GiftSetting::kPlay), g_game->m_time_played = 100;
         if (since < 60) return false;
         return check(!has_section(g_game->m_board), "won by playing, nothing is written before the first one"), true;
     }},
    {"the first", 200,
     [](uint32_t since) {
         if (since == 0) g_game->m_time_played = kBag - 0.5f;
         if (since == 5) check(!has_section(g_game->m_board), "it isn't there half a second before");
         if (since < 40) return false;
         const GiftBook book = g_gift_bags->book();
         return check(book.state == GiftBook::State::kGood && book.given == 1 && all_held(book) == 1, "after half an hour of play it is there"), true;
     }},
    {"an old save", 200,
     [](uint32_t since) {
         if (since == 0) g_game->m_board.remove(StringId("GIFT_BAGS").hash()), g_game->m_time_played = 20 * kBag;
         if (since == 10) saves();
         if (since < 40) return false;
         saved = g_gift_bags->book();
         float seconds = 0;
         const GiftBook disk = on_disk(kFile, &seconds);
         check(saved.given == 20 && all_held(saved) == 20 && has_all_permanent(saved), "ten hours are worth twenty at once, with all that is permanent");
         check(!saved.of(Gift::kSuperMissiles) && !saved.of(Gift::kPowerBombs), "and nothing for what she hasn't");
         return check(disk.state == GiftBook::State::kGood && disk.held == saved.held && disk.order == saved.order && seconds >= 20 * kBag, "they are in the file, with the time"), true;
     }},
    {"another one, and a death", 1500,
     [](uint32_t since) {
         if (since == 0) g_game->m_time_played = 21 * kBag;
         if (since == 10) {
             check(g_gift_bags->book().given == 21, "the next one comes");
             g_game->go_back_to_checkpoint();
         }
         if (since < 30 || !is_there()) return false;
         const GiftBook book = g_gift_bags->book();
         return check(book.given == 20 && book.held == saved.held && g_game->m_time_played < 21 * kBag, "after a death both the time and the bags are as at the checkpoint"), true;
     }},
    {"one that is used, and the last save", 1500,
     [](uint32_t since) {
         if (since == 0) {
             GiftBook book = g_gift_bags->book();
             --book.of(Gift::kEnergy);
             write_gifts(g_game->m_board, book);
             g_game->keep(String("one less"), String("[MANTAIN]"), {});
             GiftBook at_checkpoint = read_gifts(g_game->m_checkpoint_board, 20);
             check(at_checkpoint.of(Gift::kEnergy) == saved.of(Gift::kEnergy) - 1, "a checkpoint has one less");
             check(g_game->go_on_from_save(), "the file is read");
         }
         if (since < 30 || !is_there()) return false;
         return check(g_gift_bags->book().held == saved.held, "with the last save it is back"), true;
     }},
    {"none after all", 200,
     [](uint32_t since) {
         if (since == 0) g_gift_bags->set(GiftSetting::kNone), g_game->m_time_played = 25 * kBag;
         if (since == 30) check(g_gift_bags->book().given == 20, "with none again it stays as it is"), g_gift_bags->set(GiftSetting::kPlay);
         if (since < 60) return false;
         return check(g_gift_bags->book().given == 25, "and goes on when it is turned back"), true;
     }},
    {"a copy", 1500,
     [](uint32_t since) {
         if (since == 0) check(g_game->copy_file(String(kFile), String(kCopy)), "the file is copied");
         if (since == 5) {
             const GiftBook disk = on_disk(kCopy);
             check(disk.state == GiftBook::State::kGood && disk.held == saved.held && disk.order == saved.order, "the copy has them too");
             check(g_game->read_profile_file(String(kCopy)) && g_game->go_on_from_save(), "and is gone on with");
         }
         if (since < 30 || !is_there()) return false;
         return check(g_gift_bags->book().held == saved.held, "there as well"), true;
     }},
    {"a new game over it", 1500,
     [](uint32_t since) {
         if (since == 0) {
             g_game->start_over(String(kCopy));
             check(script::call("Init.InitGameBlackboard"), "the game's scripts begin a new game");
             g_game->m_time_played = 0;
             g_game->ask_for_scenario(String("c10_samus"), String("s110_surfaceb"), String("ST_SG_Ridley"), StringId("samus"), 0, String(""), String(""));
         }
         if (since < 30 || !is_there()) return false;
         check(!has_section(g_game->m_board), "a new game has none");
         g_game->m_time_played = kBag;
         return true;
     }},
    {"the ending", 1500,
     [](uint32_t since) {
         if (since == 5) check(g_gift_bags->book().given == 1, "and wins its own"), g_game->keep_new_game();
         if (since == 10) g_game->save_as_finished();
         if (since == 15) check(on_disk(kCopy).finished, "the file knows that it was finished"), check(g_game->go_on_from_save(), "and is gone on with");
         if (since < 40 || !is_there()) return false;
         const GiftBook book = g_gift_bags->book();
         return check(book.given == 1 && has_all_permanent(book) && !book.finished, "then all that is permanent and was missing is there"), true;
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
    if (late) check(false, std::string(part.name) + ": it takes too long");
    if (!late && !part.step(frame - began)) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    ++now, began = frame + 1;
    if (now == std::size(kParts)) request_close();
}

}  // namespace

int main() {
    void(&alpha), void(&fight_is_on), void(&press);  // of the first Metroid's
    const int failed = play(16000, 25);
    saving().keep_in(nullptr);
    std::filesystem::remove_all(folder);
    return failed;
}
