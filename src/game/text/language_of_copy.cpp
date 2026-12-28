#include "game/text/language_of_copy.h"

#include "game/script/script_host.h"
#include "game/text/fonts.h"
#include "game/text/texts.h"

namespace msr::text {

std::function<void(int asked, int taken)> g_language_changed;

namespace {

bool can_be_shown() { return g_fonts->are_there() && g_texts->count() != 0; }

// As the original does at its start: which fonts a language has is known to the menus' script alone.
void go_on_in(int language) {
    g_texts->use(language);
    script::call("GUIManager.LoadCurrentLanguageResources");
}

}  // namespace

void take_language_of_copy() {
    if (can_be_shown()) return;
    const int asked = g_texts->language();
    for (const int other : {kEnglish, kFrench, kSpanish, kGerman, kItalian, kDutch, kJapanese}) {
        if (other == asked) continue;
        go_on_in(other);
        if (!can_be_shown()) continue;
        if (g_language_changed) g_language_changed(asked, other);
        return;
    }
    go_on_in(asked);
}

}  // namespace msr::text
