// The game itself, without a window, with its language set to Japanese, which the US cartridge has the texts of but not the fonts: it goes on in English, says so once, and has English's fonts. A
// language that the copy has stays, and nothing is said. The dump is MSR_DUMP's.
#include "game/text/fonts.h"
#include "game/text/language_of_copy.h"
#include "game/text/texts.h"
#include "used_in_play.h"

namespace {

std::vector<std::pair<int, int>> told;

const std::vector<Part> kParts{
    {"the language", 10, [](uint32_t) {
        check(text::g_texts->language() == text::kEnglish && text::g_texts->count() > 100, "the texts are English");
        check(told == std::vector{std::pair{int(text::kJapanese), int(text::kEnglish)}}, "it was said once, before the title");
        check(text::g_fonts->are_there() && text::g_fonts->get(0, "digital_medium") && text::g_fonts->get(0, "digital_medium")->glyph_of(u'A'), "the fonts are English's");
        told.clear();
        bool all = true;
        for (const int language : {text::kFrench, text::kGerman, text::kItalian, text::kSpanish, text::kDutch}) {
            text::g_texts->use(language);
            script::call("GUIManager.LoadCurrentLanguageResources");
            text::take_language_of_copy();
            all &= text::g_texts->language() == language;
        }
        check(all && told.empty(), "the five others of the cartridge stay, and nothing is said");
        return true;
    }},
};
const std::vector<Part>& parts() { return kParts; }
void each_step() {}

}  // namespace

int main() {
    text::g_console_language = 0;
    text::g_language_changed = [](int asked, int taken) { told.emplace_back(asked, taken); };
    return play("language-in-play", 230, 5);
}
