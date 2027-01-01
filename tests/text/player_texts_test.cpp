// The player's own table of the game's texts (docs/translating.md): written from made-up language files, read again, as other spreadsheets save it, and with what can be wrong in it.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <vector>

#include "../file/printing_cartridge.h"
#include "app/own_texts.h"
#include "app/player_texts.h"
#include "game/file/pack_manager.h"
#include "game/text/button_signs.h"
#include "game/text/texts.h"

using namespace msr;

namespace {

int checks = 0, failed = 0;
void check(bool good, const std::string& what) {
    ++checks;
    if (!good) std::printf("FAIL: %s\n", what.c_str()), ++failed;
}

using Pairs = std::vector<std::pair<std::string, std::u16string>>;
std::vector<uint8_t> file_of(const Pairs& pairs) {
    std::vector<uint8_t> data(8);
    for (const auto& [key, text] : pairs) {
        data.insert(data.end(), key.c_str(), key.c_str() + key.size() + 1);
        for (size_t i = 0; i <= text.size(); ++i) data.push_back(uint8_t(text.c_str()[i] & 0xFF)), data.push_back(uint8_t(text.c_str()[i] >> 8));
    }
    return data;
}

std::string all_of(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

const Pairs kEnglish{{"GUI_ONE", u"made up, \"quoted\"; and|a second line@|a page"}, {"GUI_TWO", u"press \u262F or \u2631"}, {"CREDIT_1", u"a name"}, {"GUI_BALL", u"of the game"}, {"GUI_START", u"@[START]: on "}, {"GUI_LINES", u"two\nlines"}};
const Pairs kGerman{{"GUI_TWO", u"dr\u00FCcke \u262F"}, {"GUI_MORE", u"- nur hier -"}};

}  // namespace

int main() {
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-player-texts-" + std::to_string(std::random_device()()));
    std::filesystem::create_directories(folder);
    const std::string path = (folder / kPlayerTexts).string(), ours = (folder / "ours.csv").string();
    const auto put = [&path](const std::string& text) { std::ofstream(path, std::ios::binary) << text; };
    std::ofstream(ours) << "key,context,en,de\ngame.GUI_BALL,,ours {ball},\ngame.HUD_OURS,,alone,allein\n";
    Strings strings;
    check(strings.load(ours), "our own table");

    Cartridge rom("rom:/"), save("data:/");
    rom.files[text::language_file(text::kEnglish)] = {"whole", file_of(kEnglish)};
    rom.files[text::language_file(text::kGerman)] = {"whole", file_of(kGerman)};
    const auto files = file::start_files(&rom, &save);
    const auto keys = keys_of_texts(files->devices, strings);
    check(keys == std::vector<std::string>{"GUI_ONE", "GUI_TWO", "GUI_BALL", "GUI_START", "GUI_LINES", "GUI_MORE", "HUD_OURS"}, "the keys are the game's, without the credits, then ours");

    std::vector<Message> problems;
    PlayerTexts texts;
    texts.read(path, &problems);
    check(problems.empty() && texts.find("GUI_ONE", text::kEnglish).empty() && texts.added_languages().empty(), "no file is no problem");

    Message why;
    check(write_texts(files->devices, strings, ours, path, &why), "it is written");
    const std::string written = all_of(path);
    check(written.rfind("\xEF\xBB\xBFkey,context,en,fr,de,it,es,nl,ja\r\n", 0) == 0, "it begins with the mark and the columns");
    check(written.find("\"made up, \"\"quoted\"\"; and|a second line@|a page\"") != written.npos, "a text with commas and quotes is in quotes");
    check(!write_texts(files->devices, strings, ours, path, &why) && why.key == "texts.there_already" && all_of(path) == written, "one that is there stays as it is");
    texts.read(path, &problems);
    check(problems.empty() && texts.check(text::kEnglish, keys).empty() && texts.check(text::kGerman, keys).empty() && texts.added_languages().empty(), "nothing is wrong in it");
    for (const auto& [language, its] : {std::pair{text::kEnglish, kEnglish}, {text::kGerman, kGerman}})
        for (const auto& [key, text] : its)
            if (key != "GUI_BALL" && key != "CREDIT_1") check(texts.find(key, language) == text, key + " is read as it was");
    const char16_t ball = *sign_of_place("ball");
    check(texts.find("GUI_BALL", text::kEnglish) == std::u16string(u"ours ") + ball && texts.find("HUD_OURS", text::kGerman) == u"allein", "where the game shows our words, those are in it");
    check(texts.find("GUI_ONE", text::kGerman).empty() && texts.find("CREDIT_1", text::kEnglish).empty(), "what the language hasn't is empty");

    // As Excel saves it where commas are in numbers, with its line breaks, a row left empty and a language more.
    put("\xEF\xBB\xBFkey;context;en;pt \r\nGUI_ONE;;changed, \"\"\"so\"\"\";mudado\r\n;;;\r\nGUI_TWO;;;\"uma\r\nduas\"\r\nGUI_BALL;;{ball}{fire};\r\n");
    texts.read(path, &problems);
    check(problems.empty() && texts.added_languages() == std::vector<std::string>{"pt"}, "semicolons, and a column more is a language");
    check(texts.find("GUI_ONE", text::kEnglish) == u"changed, \"so\"" && texts.find("GUI_TWO", text::kEnglish).empty() && texts.find("GUI_BALL", text::kEnglish).size() == 2, "the game's language has its own column");
    texts.use_added("pt");
    check(texts.find("GUI_ONE", text::kEnglish) == u"mudado" && texts.find("GUI_TWO", text::kGerman) == u"uma\nduas" && texts.find("GUI_BALL", text::kEnglish).empty(), "the one that was added goes for all");
    check(texts.letters(text::kEnglish) == u"admosu", "its letters, each once and without the places' signs: " + std::to_string(texts.letters(text::kEnglish).size()));
    texts.use_added("");

    // In front of ours, and ours in front of the game's.
    const ControlSettings controls;
    use_own_texts(ours, strings, [&] { return OwnTextsPlayer{&controls, nullptr}; }, &texts);
    text::Texts game(&files->devices);
    game.start(1);
    check(game.find(StringId("GUI_ONE")) == u"changed, \"so\"" && game.find(StringId("GUI_TWO")) == kEnglish[1].second && game.find(StringId("HUD_OURS")) == u"alone", "the player's, else ours, else the game's");
    game_texts_alone();

    // What is wrong is told with its row, and left out.
    put("key,context,en\nGUI_ONE,,an @ alone\nGUI_TWO,,@[START] and @[Z]\n\nGUI_BALL,,{bal}\nGUI_START,,#NAME?\nGUI_LINES,,\"fine,\nin two\"\nGUI_LINES,,again\nGUI_NONE,,x\nGUI_MORE,,\xF0\x9F\x8E\xAE\nHUD_OURS,,{fire\n");
    texts.read(path, &problems);
    const auto wrong = texts.check(text::kEnglish, keys);
    const std::pair<const char*, const char*> expected[] = {{"2", "texts.wrong.at"}, {"3", "texts.wrong.picture"}, {"5", "texts.wrong.place"}, {"6", "texts.wrong.error"}, {"8", "texts.repeated_key"}, {"9", "texts.no_such_key"}, {"10", "texts.wrong.character"}, {"11", "texts.wrong.place"}};
    check(problems.empty() && wrong.size() == std::size(expected), "each thing that is wrong is told once");
    for (size_t i = 0; i < wrong.size() && i < std::size(expected); ++i) check(wrong[i].args.at("row") == expected[i].first && wrong[i].key == expected[i].second, std::string("row ") + expected[i].first);
    bool none = true;
    for (const char* const key : {"GUI_ONE", "GUI_TWO", "GUI_BALL", "GUI_START", "GUI_MORE", "HUD_OURS"}) none &= texts.find(key, text::kEnglish).empty();
    check(none && texts.find("GUI_LINES", text::kEnglish) == u"fine,\nin two", "those are left out, and the others are there");
    check(texts.check(text::kGerman, keys).size() == 2, "of another language only the rows' own faults are told");

    const std::pair<std::string, const char*> bad[] = {{"key,en\nGUI_ONE,dr\xFC" "cke\n", "texts.not_utf8"}, {"name,en\nGUI_ONE,x\n", "texts.no_key"}, {"key,en\nGUI_ONE,\"x\n", "texts.open_quotes"}, {"", "texts.no_key"}};
    for (const auto& [text, key] : bad) {
        put(text), problems.clear();
        texts.read(path, &problems);
        check(problems.size() == 1 && problems[0].key == key && texts.find("GUI_ONE", text::kEnglish).empty(), std::string(key) + ": nothing of the file is taken");
    }
    std::filesystem::remove_all(folder);
    std::printf("player's texts: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
