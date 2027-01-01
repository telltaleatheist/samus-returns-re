// The texts of the player's own copy, written into a table and read again: nothing is wrong in it, and each text is as it was. Then the game itself, without a window, with a small made-up
// table: one text is changed, one is in a language that was added, and a label shows them. The dump is MSR_DUMP's; nothing of its texts is printed.
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <random>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "app/own_texts.h"
#include "app/player_texts.h"
#include "game/graphics/texture_units.h"
#include "game/menus/label.h"
#include "game/text/button_signs.h"
#include "game/text/fonts.h"
#include "game/text/more_letters.h"
#include "game/text/texts.h"
#include "platform/gfx/texture_decoder.h"
#include "upgrades/more_letters.h"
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

// Made-up Polish, Czech, Portuguese, Turkish, Greek and Russian, and one letter that no font here has.
constexpr const char* kWords = "\u017B\u00F3\u0142w \u011B\u0161\u010D\u0159\u017E a\u00E7\u00F5es \u0131\u015F\u011F \u03A0\u03CD\u03C1 \u0416\u0443\u043A \u3042";
constexpr std::u16string_view kNew = u"\u017B\u0142\u011B\u0161\u010D\u0159\u017E\u00F5\u0131\u015F\u011F\u03A0\u03CD\u03C1\u0416\u0443\u043A";
std::u16string lacking;

std::vector<uint8_t> pixels_of(const Texture& of) { return gfx::decode_texture(chip_texture_format(of.m_format), of.m_width, of.m_height, of.m_texels); }

// In each of the four fonts: every letter has a picture of its own that stands on the line, is as bright as the font's own, and lies over no other; the font's part of the texture is as it was.
void look_at_letters() {
    for (const char* const name : {"digital_small", "digital_medium", "digital_hefty", "digital_big"}) {
        const text::Font* const font = text::g_fonts->get(0, name);
        const std::string where = std::string(" in ") + name;
        if (!font || !font->file()) return check(false, "the font is there" + where);
        const Texture &ours = *font->texture(), &its = *font->file()->texture();
        const std::vector<uint8_t> now = pixels_of(ours), before = pixels_of(its);
        const size_t shapes_from = size_t(its.m_width) * (its.m_height - 24u) * 4;
        check(ours.m_width == its.m_width && ours.m_height > its.m_height && std::equal(before.begin(), before.begin() + ptrdiff_t(shapes_from), now.begin()), "the font's own pixels are as they were" + where);
        std::set<size_t> taken;
        int good = 0;
        const auto& h = *font->glyph(font->glyph_of(u'H'));
        for (const char16_t each : kNew) {
            const uint32_t number = font->glyph_of(each);
            const auto* const at = font->glyph(number);
            if (!number || !at || at->width < 3 || at->height < 5 || at->advance < 2 || at->advance > 2 * h.advance) continue;
            int brightest = 0;
            bool is_alone = true;
            for (int y = 0; y < int(at->height); ++y)
                for (int x = 0; x < int(at->width); ++x) {
                    const size_t pixel = size_t(std::lround(at->v * float(ours.m_height)) + y) * ours.m_width + size_t(std::lround(at->u * float(ours.m_width)) + x);
                    brightest = std::max(brightest, int(now[pixel * 4 + 3])), is_alone &= taken.insert(pixel).second && pixel * 4 >= before.size();
                }
            const float above = at->y - h.y;       // of the H's upper edge: its accent, or less than it
            good += is_alone && brightest > 200 && above > -h.height / 2 && above < h.height / 2;
        }
        check(good == int(kNew.size()), "every letter is there" + where + ": " + std::to_string(good));
    }
    check(lacking == u"\u3042", "only the one that no font has is told");
}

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
        check(shows(u"added") && shows(std::u16string(kNew.substr(0, 1))), "and the one in the language that was added");
        look_at_letters();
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
    std::ofstream(folder / "small.csv") << "key,context,en,made_up\n" << kSkip << ",,\"changed, \"\"so\"\"\",added " << kWords << "\n";
    std::vector<Message> problems;
    texts.read((folder / "small.csv").string(), &problems);
    std::filesystem::remove_all(folder);
    check(problems.empty(), "the small table is read");
    plays_with(&texts);
    texts.use_added("made_up");
    text::g_more_letters = texts.letters(text::kEnglish), text::g_draw_letter = draw_more_letter;
    texts.use_added("");
    text::g_button_sign = [](uint64_t) { return std::u16string(); };     // as the program does, which gives the fonts our copy of the texture
    text::g_letters_lacking = [](const std::u16string& letters) { lacking = letters; };
    return play("player-texts-in-play", 700, 16);
}
