#include "upgrades/loudness_page.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/main_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/sound/game_sounds.h"
#include "game/text/fonts.h"
#include "upgrades/one_view.h"

namespace msr {

using namespace game;

std::function<std::u16string(const std::string&)> g_loudness_words;
std::function<void(const SoundSettings&)> g_keep_loudness;
const LoudnessPage* g_loudness_page = nullptr;

namespace {

struct Row {
    const char* name;
    int SoundSettings::* value;
};
constexpr Row kRows[] = {{"all", &SoundSettings::all}, {"music", &SoundSettings::music}, {"effects", &SoundSettings::effects}};
constexpr int kStep = 5;                             // percent
constexpr int kPushed = 77;                          // half of the way that a stick goes
constexpr int kFirstWait = 10, kNextWait = 3;        // steps, while a direction is held
constexpr const char* kUpSound = "gui/hud_up.wav";       // of 0x00755588
constexpr const char* kDownSound = "gui/hud_down.wav";   // of 0x00755584
constexpr const char* kOpenSound = "gui/hud_ok.wav";     // of 0x00755560
constexpr const char* kBackSound = "gui/hud_back.wav";   // of 0x00755564
constexpr Color kPale{0.7f, 0.85f, 0.95f, 1}, kWhite{1, 1, 1, 1};

int way_of(uint32_t held, uint32_t up, uint32_t down, int stick) { return held & up || stick >= kPushed ? 1 : held & down || stick <= -kPushed ? -1 : 0; }

// The pause menu's options, or those of a file at the title.
bool shows_options() {
    if (g_game && g_game->m_mode && g_game->m_mode->m_name == "MAINMENU") {
        const auto* const title = static_cast<const CLowerScreenMenu*>(static_cast<const MainMenuMode&>(*g_game->m_mode).m_menu.get());
        return title && title->m_state == 23 && !title->m_is_changing;
    }
    const auto* const menu = g_game ? static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get()) : nullptr;
    return menu && g_game->m_mode && g_game->m_mode->m_name == "MAP_MENU" && menu->m_state == CIngameMenu::kOptions && !menu->m_is_changing;
}

void use(const SoundSettings& its) {
    if (g_sounds) g_sounds->set_loudness(float(its.all) / 100, float(its.music) / 100, float(its.effects) / 100);
}

std::u16string words(const char* which) { return g_loudness_words ? g_loudness_words(which) : std::u16string(); }

}  // namespace

LoudnessPage::LoudnessPage(const SoundSettings& settings) : settings_(settings) {
    g_loudness_page = this;
    use(settings_);
}

LoudnessPage::~LoudnessPage() {
    if (is_open_) close();
    g_loudness_page = nullptr;
}

void LoudnessPage::close() {
    is_open_ = false;
    if (g_keep_loudness) g_keep_loudness(settings_);
}

void LoudnessPage::step(const PadSample& pad, bool cancelled) {
    const uint32_t pressed = pad.held & ~std::exchange(held_before_, pad.held);
    is_offered_ = shows_options();
    if (!is_open_) {
        if (!is_offered_ || !(pressed & kButtonY)) return;
        is_open_ = waits_ = true;
        chosen_ = 0;
        across_before_ = up_before_ = 0;
        return play_menu_sound(kOpenSound);
    }
    if (cancelled || !is_offered_) {
        play_menu_sound(kBackSound);
        return close();
    }
    int across = way_of(pad.held, kButtonRight, kButtonLeft, pad.x), up = way_of(pad.held, kButtonUp, kButtonDown, pad.y);
    waits_ = waits_ && (across || up);               // what is held as it opens does nothing until it is let go
    if (waits_) across = up = 0;
    if (up) across = 0;
    const bool is_new = across != across_before_ || up != up_before_;
    across_before_ = across, up_before_ = up;
    if ((!across && !up) || (!is_new && --to_next_ > 0)) return;
    to_next_ = is_new ? kFirstWait : kNextWait;
    if (across) return change(across);
    chosen_ = (chosen_ + std::size(kRows) - size_t(up)) % std::size(kRows);
    play_menu_sound(up > 0 ? kUpSound : kDownSound);
}

void LoudnessPage::change(int way) {
    int& value = settings_.*kRows[chosen_].value;
    const int before = value;
    // From a number of the file's that is between two steps to the next of them.
    value = std::clamp(way > 0 ? value / kStep * kStep + kStep : (value + kStep - 1) / kStep * kStep - kStep, 0, 100);
    if (value == before) return;
    use(settings_);
    play_menu_sound(way > 0 ? kUpSound : kDownSound);    // the sound of it tells how loud the effects are now; music goes on by itself
}

void LoudnessPage::draw(gfx::Renderer& renderer, const ViewRect& view, int height) const {
    const text::Font* const font = is_offered_ && text::g_fonts ? text::g_fonts->get(0, "digital_medium") : nullptr;
    if (!font) return;
    const auto part = [&](double percent) { return static_cast<int>(std::lround(view.height * percent / 100)); };
    if (!is_open_) {
        const auto parts = g_one_view ? g_one_view->parts(view) : std::vector<TouchPart>();
        const ViewRect menu = parts.empty() ? view : parts[0].to;
        Panel line(view);
        line.add_text(*font, words("open"), float(menu.x - view.x) + float(menu.width) / 2, float(menu.y - view.y) + float(menu.height) * 0.828f, float(menu.height) * 0.05f, kPale);
        return line.draw_text(renderer, *font, height);
    }
    ViewRect at{0, 0, std::min(part(110), view.width), part(56)};
    at.x = view.x + (view.width - at.width) / 2, at.y = view.y + (view.height - at.height) / 2;
    draw_ground(renderer, at, 1, height);
    const float wide = float(at.width), high = float(at.height), row = high * 0.18f, first = high * 0.22f, size = row * 0.5f, room = wide * 0.05f;
    const float bar_left = wide * 0.40f, bar_wide = wide * 0.42f, bar_high = row * 0.3f, line = std::max(1.0f, std::round(high / 250));
    Panel shapes(at), texts(at);
    texts.add_text(*font, words("title"), wide / 2, high * 0.06f, size * 1.1f, kWhite);
    for (size_t i = 0; i < std::size(kRows); ++i) {
        const float top = first + row * float(i), bar_top = top + (row - bar_high) / 2;
        const bool is_chosen = i == chosen_;
        const int value = settings_.*kRows[i].value;
        const Color color = is_chosen ? kWhite : kPale;
        if (is_chosen) shapes.add(room / 2, top, wide - room, row, {}, {0.2f, 0.45f, 0.6f, 0.55f});
        shapes.add(bar_left - line, bar_top - line, bar_wide + 2 * line, bar_high + 2 * line, {}, {0.35f, 0.62f, 0.78f, 0.9f});
        shapes.add(bar_left, bar_top, bar_wide, bar_high, {}, {kDarkGround.r, kDarkGround.g, kDarkGround.b, 1});
        shapes.add(bar_left, bar_top, bar_wide * float(value) / 100, bar_high, {}, is_chosen ? Color{1, 0.85f, 0.2f, 1} : Color{0.55f, 0.75f, 0.88f, 1});
        const std::u16string name = words(kRows[i].name);
        const std::string number = std::to_string(value);
        texts.add_text(*font, name, room + Panel::width_of(*font, name, size) / 2, top + (row - size) / 2, size, color);
        texts.add_text(*font, std::u16string(number.begin(), number.end()), wide * 0.90f, top + (row - size) / 2, size, color);
    }
    texts.add_text(*font, words("help"), wide / 2, high * 0.85f, size * 0.8f, kPale);
    shapes.draw(renderer, nullptr, height);
    texts.draw_text(renderer, *font, height);
    draw_edge(renderer, at, view.height, height);
}

}  // namespace msr
