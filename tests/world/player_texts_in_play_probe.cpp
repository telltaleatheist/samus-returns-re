// The texts of the player's own copy, written into a table and read again: nothing is wrong in it, and each text is as it was. Then the game itself, without a window, with a small made-up
// table: one text is changed, one is in a language that was added, and a label shows them. The dump is MSR_DUMP's; nothing of its texts is printed.
#include <filesystem>
#include <fstream>
#include <random>

#include "app/own_texts.h"
#include "app/player_texts.h"
#include "game/menus/label.h"
#include "game/text/texts.h"
#include "used_in_play.h"

namespace {

PlayerTexts texts;
Strings strings;
std::string table;
constexpr const char* kSkip = "GUI_PRESS_START_TO_SKIP";

const ControlSettings& keys() {
    static const ControlSettings all;
    return all;
}
void plays_with(const PlayerTexts* its) {
    use_own_texts(table, strings, [] { return OwnTextsPlayer{&keys(), nullptr}; }, its);
}

// The line that says how to pass a scene over. It is laid out in the next step that it is seen in.
CLabel& line() { return *menu().m_skip_text.get(); }
void looks_again() {
    for (CDisplayObject* each = &line(); each; each = each->m_parent) each->set_enabled(true);
    line().look_up_again();
}
bool shows(const std::u16string& what) { return line().laid_out().find(what) != std::u16string::npos; }

std::u16string other;
const std::vector<Part> kParts{
    {"the menu", 400, [](uint32_t) { return g_game->m_menu_of_play.get() && menu().m_skip_text.get(); }},
    {"a changed text", 20, [](uint32_t since) {
        if (!since) looks_again();
        if (since < 5) return false;
        other = text::g_texts->find(StringId("GUI_STATUS_POWERBEAM"));
        check(shows(u"changed, \"so\""), "a label shows the text that was changed");
        texts.use_added("made_up"), looks_again();
        return true;
    }},
    {"an added language", 20, [](uint32_t since) {
        if (since < 5) return false;
        check(shows(u"added"), "and the one in the language that was added");
        check(!other.empty() && text::g_texts->find(StringId("GUI_STATUS_POWERBEAM")) == other, "a text without a row is the game's own");
        plays_with(nullptr), looks_again();
        return true;
    }},
    {"without the table", 20, [](uint32_t since) {
        if (since < 5) return false;
        check(!line().laid_out().empty() && !shows(u"added") && !shows(u"changed") && !shows(u"[!:"), "without the table the game's own is there");
        return true;
    }},
};
const std::vector<Part>& parts() { return kParts; }
void each_step() {}

bool is_written_and_read(const std::string& path) {
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return false;
    const auto saves = open_save_files(path + "-saves/");
    const auto files = file::start_files(rom.get(), saves.get());
    std::vector<Message> problems;
    Message refused;
    if (!write_texts(files->devices, strings, table, path, &refused)) return false;
    texts.read(path, &problems);
    const auto known = keys_of_texts(files->devices, strings);
    size_t count = 0, same = 0, wrong = problems.size() + texts.added_languages().size();
    plays_with(nullptr);
    for (const int language : {text::kEnglish, text::kFrench, text::kGerman, text::kItalian, text::kSpanish, text::kDutch, text::kJapanese}) {
        wrong += texts.check(language, known).size();
        for (const auto& [key, text] : text::texts_in_file(files->devices, language)) {
            const std::u16string ours = text::g_own_text(key.c_str(), language);
            ++count, same += texts.find(key, language) == (ours.empty() ? text : ours);
        }
    }
    std::printf("  %zu texts of %zu keys, %zu the same, %zu wrong\n", count, known.size(), same, wrong);
    return count > 1500 && same == count && !wrong;
}

}  // namespace

int main(int count, char** arguments) {
    if (count < 2 || !strings.load(arguments[1])) return std::fprintf(stderr, "the table of texts can't be read\n"), 1;
    table = arguments[1];
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-player-texts-" + std::to_string(std::random_device()()));
    std::filesystem::create_directories(folder);
    check(is_written_and_read((folder / kPlayerTexts).string()), "the copy's texts are written and read as they were");
    std::ofstream(folder / "small.csv") << "key,context,en,made_up\n" << kSkip << ",,\"changed, \"\"so\"\"\",added\n";
    std::vector<Message> problems;
    texts.read((folder / "small.csv").string(), &problems);
    std::filesystem::remove_all(folder);
    check(problems.empty(), "the small table is read");
    plays_with(&texts);
    return play("player-texts-in-play", 700, 7);
}
