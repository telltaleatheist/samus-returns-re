// The game itself, without a window: Samus is given the Super Missiles, the Morph Ball, the Ice Beam and the Grapple Beam, and the page that comes for each is read in the game's seven languages. Our own lines stand
// there, in lines and pages of two as they were written, with letters that the font has, and with the player's buttons: a gamepad's, the keyboard's, and others that the player has set. None of them is about
// the touch screen, as all of the game's are. A text without a row is the game's own. Of the Japanese only the words are looked at:
// the fonts for it aren't on the US cartridge. The first argument is the table of texts, the dump is MSR_DUMP's.
#include "app/own_texts.h"
#include "game/text/button_signs.h"
#include "game/text/fonts.h"
#include "game/text/texts.h"
#include "new_item_page.h"
#include "platform/input/button_names.h"
#include "platform/text/strings.h"
#include "used_in_play.h"

namespace {

std::string table;
Strings strings;

std::u16string wide(const std::string& from) {
    std::u16string out;
    for (const char* at = from.c_str(); const Uint32 each = SDL_StepUTF8(&at, nullptr);) out += char16_t(each);
    return out;
}
std::string narrow(const std::u16string& from) {
    std::string out;
    for (const char16_t each : from) {
        char bytes[4];
        out.append(bytes, SDL_UCS4ToUTF8(each, bytes));
    }
    return out;
}

// Who plays: the keyboard alone, with the buttons as they come or as the player has set them. The made-up gamepad's are asked by its handle.
struct Player {
    const char* name;
    ControlSettings settings;
    bool has_gamepad;
};
std::vector<Player> players() {
    ControlSettings other;
    other.keys[kSuperMissile] = {"Right Shift"}, other.keys[kBall] = {"Left Ctrl"}, other.keys[kSwitchBeam] = {"Page Down"}, other.keys[kL] = {"Home"};
    return {{"a gamepad", {}, true}, {"the keyboard", {}, false}, {"other keys", other, false}};
}
const Player* playing = nullptr;
SDL_Gamepad* held() {
    static SDL_Gamepad* const its = SDL_OpenGamepad(SDL_GetJoystickID(pad));
    return playing->has_gamepad ? its : nullptr;
}
void plays(const Player& who) {
    playing = &who;
    text::g_button_sign = [](uint64_t input) { return wide(button_sign(input, playing->settings, held(), strings)); };
    use_own_texts(table, strings, [] { return OwnTextsPlayer{&playing->settings, held()}; });
}

struct Help {
    const char* item;
    const char* key;
    const char16_t* buttons[3];   // what is said of its button, by the player
};
constexpr Help kHelp[] = {   // the made-up gamepad has an Xbox one's letters, and so the names of its other buttons
    {"ITEM_WEAPON_SUPER_MISSILE_MAX", "GUI_STATUS_SUPERMISSILE", {u"RT", u"[O]", u"RS"}},
    {"ITEM_MORPH_BALL", "GUI_STATUS_MORPHBALL_V2", {u"LT", u"[U]", u"LC"}},
    {"ITEM_WEAPON_ICE_BEAM", "GUI_STATUS_ICEBEAM", {u"R3", u"[F]", u"Page Down"}},
    {"ITEM_WEAPON_GRAPPLE_BEAM", "GUI_STATUS_GRAPPLEBEAM", {u"LB", u"[Q]", u"Home"}},
};
struct Tongue {
    int number;
    const char* name;
};
constexpr Tongue kTongues[] = {{text::kEnglish, "en"}, {text::kFrench, "fr"}, {text::kGerman, "de"}, {text::kItalian, "it"}, {text::kSpanish, "es"}, {text::kDutch, "nl"}, {text::kJapanese, "ja"}};

// What a text says that is about the touch screen, in any of the languages.
bool is_about_touching(const std::u16string& what) {
    static const char* const words[] = {"touch", "Touch", " tap ", "Tap ", "tactile", "berühr", "Berühr", "tocca", "Tocca", "táctil", "toca ", "Toca ", "selecciona", " raak ", "Raak ", "タッチ"};
    std::string flat = narrow(what);
    std::ranges::replace(flat, '|', ' '), std::ranges::replace(flat, '\n', ' ');
    return std::ranges::any_of(words, [&](const char* word) { return flat.find(word) != std::string::npos; });
}

CLabel& page_text() { return *const_cast<CLabel*>(menu().m_long_text.get()); }
size_t lines_of(const CLabel& label) {
    size_t all = 0;
    for (const text::LabelPage& page : label.pages()) all += page.m_lines.size();
    return all;
}

template <int kWhich>
bool page(uint32_t since) {
    static const Help& help = kHelp[kWhich];
    static const std::vector<Player> all = players();
    static size_t at = 0;
    static uint32_t came = 0;
    static int in_lines = 0, in_font = 0, with_button = 0, not_touching = 0, touching = 0, of_the_game = 0;
    const size_t kAll = std::size(kTongues) * all.size();
    if (!since) {
        plays(all[0]);
        static_cast<CInventoryComponent*>(who().way(Way::kInventory))->set(StringId(help.item), 1);
        const_cast<CIngameMenu&>(menu()).m_new_item = StringId(help.item);
        check(script::call("Game.GoToStateItemStatus"), std::string(help.item) + ": its page is asked for");
        return false;
    }
    if (!came) {
        if (menu().m_state != CIngameMenu::kNewItemPage || menu().m_is_changing) return false;
        came = since;
    }
    if (at < kAll) {
        const Tongue& tongue = kTongues[at % std::size(kTongues)];
        const Player& player = all[at / std::size(kTongues)];
        const uint32_t step = (since - came) % 4;
        CLabel& label = page_text();
        if (step == 0) {
            plays(player);
            text::g_texts->use(tongue.number);
            label.look_up_again();
        }
        if (step != 3) return false;
        const std::string where = std::string(help.key) + " " + tongue.name + ", " + player.name + ": ";
        const std::u16string& written = label.m_text;
        const size_t lines = lines_of(label);
        const bool has_font = tongue.number != text::kJapanese;
        const auto say = [&](bool good, const char* what) {
            if (!good) std::printf("  %s%s\n", where.c_str(), what);
            return good;
        };
        in_lines += say(!has_font || (lines == size_t(std::ranges::count(written, u'|')) + 1 && size_t(label.page_count()) == (lines + 1) / 2), "its lines aren't those that were written");
        bool has_all = true;
        for (const text::LabelPage& one : label.pages())
            for (const text::LabelLine& line : one.m_lines)
                text::for_each_glyph(line.m_text, [&](char16_t before, char16_t c) { has_all &= before != 0 || c == u' ' || label.font()->glyph_of(c) != 0; });
        in_font += say(!has_font || has_all, "the font hasn't all of its letters");
        const std::u16string shown = label.laid_out(), button = help.buttons[at / std::size(kTongues)];
        with_button += say(shown.find(button) != std::u16string::npos, "the button isn't in it");
        not_touching += say(!is_about_touching(shown), "it is about the touch screen");
        if (std::getenv("MSR_TRACE")) std::printf("  %s%zu lines on %d pages: %s\n", where.c_str(), lines, int(label.page_count()), narrow(shown).c_str());
        if (at < std::size(kTongues)) {
            const std::u16string ours = text::g_texts->find(StringId(help.key));
            game_texts_alone();
            const std::u16string its = text::g_texts->find(StringId(help.key));
            touching += say(is_about_touching(its), "the game's own isn't about the touch screen");
            of_the_game += say(its != ours && its.find(u"[!:") == std::u16string::npos, "the game's own is the same");
            plays(player);
        }
        ++at;
        return false;
    }
    const int count = int(kAll);
    check(in_lines == count && in_font == count, std::string(help.key) + ": in six languages the lines are as written, two on a page, and the font has their letters");
    check(with_button == count, std::string(help.key) + ": the player's own button is named, of a gamepad, of the keyboard, and as set");
    check(not_touching == count, std::string(help.key) + ": nothing says to touch");
    check(touching == int(std::size(kTongues)) && of_the_game == touching, std::string(help.key) + ": without our table the game's own is there, which does");
    text::g_texts->use(text::kEnglish);
    page_text().look_up_again();
    return true;
}

bool leaves(uint32_t since) {
    if (!is_on_new_page(menu())) return since > 0;
    if (new_page_is_read(menu())) press_b(since % 2);
    else press_a(since % 4 < 2);
    if (menu().m_state == CIngameMenu::kPlay) press_a(false), press_b(false);
    return false;
}
bool lets_go(uint32_t since) {
    press_a(false), press_b(false);
    return since > 20 && menu().m_state == CIngameMenu::kPlay && !menu().m_is_changing;
}

const std::vector<Part> kParts{
    {"she stands", 400, [](uint32_t) { return menu().m_state == CIngameMenu::kPlay && !menu().m_is_changing && !dynamic_cast<CInputComponent*>(who().way(Way::kInput))->is_input_ignored(); }},
    {"super missiles", 400, page<0>}, {"on", 400, leaves}, {"off", 200, lets_go},
    {"morph ball", 400, page<1>}, {"on", 400, leaves}, {"off", 200, lets_go},
    {"ice beam", 400, page<2>}, {"on", 400, leaves}, {"off", 200, lets_go},
    {"grapple beam", 400, page<3>}, {"on", 400, leaves}, {"off", 200, lets_go},
    {"a text without a row", 10, [](uint32_t) {
        plays(players()[0]);
        const std::u16string ours = text::g_texts->find(StringId("GUI_STATUS_POWERBEAM"));
        game_texts_alone();
        check(!ours.empty() && ours == text::g_texts->find(StringId("GUI_STATUS_POWERBEAM")), "a text that our table hasn't is the game's own");
        text::g_button_sign = {};
        return true;
    }},
};
const std::vector<Part>& parts() { return kParts; }
void each_step() {}

}  // namespace

int main(int count, char** arguments) {
    if (count < 2 || !strings.load(arguments[1])) return std::fprintf(stderr, "the table of texts can't be read\n"), 1;
    table = arguments[1];
    return play("help-texts-in-play", 2400, 22);
}
