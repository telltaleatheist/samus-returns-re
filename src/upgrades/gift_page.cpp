#include "upgrades/gift_page.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/menu_manager.h"
#include "game/text/fonts.h"

namespace msr {

using namespace game;

std::function<std::u16string(const std::string&)> g_gift_words;
const GiftPage* g_gift_page = nullptr;

namespace {

constexpr const char* kUpSound = "gui/hud_up.wav";       // of 0x00755588
constexpr const char* kDownSound = "gui/hud_down.wav";   // of 0x00755584
constexpr const char* kOpenSound = "gui/hud_ok.wav";     // of 0x00755560
constexpr const char* kBackSound = "gui/hud_back.wav";   // of 0x00755564
constexpr Color kPale{0.7f, 0.85f, 0.95f, 1}, kWhite{1, 1, 1, 1}, kNew{1, 0.85f, 0.2f, 1}, kUnusable{0.45f, 0.55f, 0.62f, 1};

bool is_paused() {
    const auto* const menu = g_game ? static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get()) : nullptr;
    return menu && g_game->m_mode && g_game->m_mode->m_name == "MAP_MENU" && menu->m_state == CIngameMenu::kPause && !menu->m_is_changing;
}

std::u16string words(const std::string& which) { return g_gift_words ? g_gift_words(which) : std::u16string(); }

const char* name_of(GiftBags::Use use) {
    switch (use) {
        case GiftBags::Use::kFull: return "full";
        case GiftBags::Use::kNotNow: return "not_now";
        case GiftBags::Use::kNoneLeft: return "none_left";
        case GiftBags::Use::kIsMarked: return "is_marked";
        default: return "use";
    }
}

}  // namespace

GiftPage::GiftPage(GiftBags& bags) : bags_(bags) {
    g_gift_page = this;
    g_open_gift_page = [this] { return is_asked_for_ = bags_.are_there(); };
    g_gifts_now = [this] { return GiftsNow{bags_.are_there(), bags_.are_won(), bags_.are_won() ? bags_.book().given > 0 : bags_.are_there()}; };
}

GiftPage::~GiftPage() {
    g_gift_page = nullptr;
    g_open_gift_page = nullptr;
    g_gifts_now = nullptr;
}

void GiftPage::list() {
    const GiftBook book = bags_.book();
    kinds_.clear();
    for (size_t i = 0; i < kGifts; ++i)
        if (book.held[i]) kinds_.push_back(Gift(i));
    chosen_ = std::min(chosen_, kinds_.empty() ? 0 : kinds_.size() - 1);
}

void GiftPage::open() {
    is_open_ = true, asks_ = false, did_.clear();
    chosen_ = 0;
    way_.begin();
    list();
    const GiftBook book = bags_.book();
    for (size_t i = 0; i < kGifts; ++i) new_[i] = !book.looked_at[i];
    bags_.look_at(kinds_);
    play_menu_sound(kOpenSound);
}

bool GiftPage::menu_changed() { return std::exchange(menu_changed_, false); }

void GiftPage::step(const PadSample& pad, bool cancelled) {
    const uint32_t pressed = pad.held & ~std::exchange(held_before_, pad.held);
    const bool asked = std::exchange(is_asked_for_, false);
    if (!is_open_) {
        if (asked && is_paused()) open();
        return;
    }
    if (cancelled && std::exchange(asks_, false)) return play_menu_sound(kBackSound);
    if (cancelled || !is_paused()) {
        is_open_ = false;
        return play_menu_sound(kBackSound);
    }
    if (pressed) did_.clear();
    if (kinds_.empty()) return;
    if (pressed & kButtonA) {
        const Gift gift = kinds_[chosen_];
        const bool is_sure = std::exchange(asks_, false) || !GiftBags::is_asked_first(gift);
        if (!is_sure && bags_.can_use(gift) == GiftBags::Use::kYes) {
            asks_ = true;
            return play_menu_sound(kOpenSound);
        }
        if (bags_.use(gift)) {
            play_menu_sound(kOpenSound), list();
            if (GiftBags::is_for_gallery(gift)) did_ = "opened";
            if (gift == Gift::kMetroidFinder) did_ = "marked";
            if (gift == Gift::kFusionMode) did_ = "in_file";
            if (g_dress_pause_menu) {                // its button has another number, and the menu stands still
                g_dress_pause_menu(static_cast<CIngameMenu&>(*g_game->m_menu_of_play.get()));
                g_menus->redraw(0);
                menu_changed_ = true;
            }
        }
        return;
    }
    if (asks_) return;
    const int up = way_.step(pad).up;
    if (!up || kinds_.size() < 2) return;
    did_.clear();
    chosen_ = (chosen_ + kinds_.size() - size_t(up)) % kinds_.size();
    play_menu_sound(up > 0 ? kUpSound : kDownSound);
}

std::string GiftPage::says() const { return kinds_.empty() ? "back" : asks_ ? "sure" : name_of(bags_.can_use(kinds_[chosen_])); }

void GiftPage::draw(gfx::Renderer& renderer, const ViewRect& view, int height) const {
    const text::Font* const font = is_open_ && text::g_fonts ? text::g_fonts->get(0, "digital_medium") : nullptr;
    if (!font) return;
    const auto part = [&](double percent) { return static_cast<int>(std::lround(view.height * percent / 100)); };
    ViewRect at{0, 0, std::min(part(133), view.width), part(80)};
    at.x = view.x + (view.width - at.width) / 2, at.y = view.y + (view.height - at.height) / 2;
    draw_ground(renderer, at, 1, height);
    const float wide = float(at.width), high = float(at.height), first = high * 0.13f, all = high * 0.65f, room = wide * 0.05f;
    const float row = std::min(high * 0.1f, all / float(std::max<size_t>(kinds_.size(), 1))), size = std::min(high * 0.055f, row * 0.75f), line = high * 0.045f;
    Panel shapes(at), texts(at);
    texts.add_text(*font, words("title"), wide / 2, high * 0.04f, high * 0.055f, kWhite);
    if (kinds_.empty()) texts.add_text(*font, words("none"), wide / 2, high * 0.42f, line, kPale);
    const GiftBook book = bags_.book();
    for (size_t i = 0; i < kinds_.size(); ++i) {
        const Gift gift = kinds_[i];
        const float top = first + row * float(i), middle = top + (row - size) / 2;
        const bool is_chosen = i == chosen_, is_usable = bags_.can_use(gift) == GiftBags::Use::kYes;
        const Color color = !is_usable ? kUnusable : is_chosen ? kWhite : kPale;
        if (is_chosen) shapes.add(room / 2, top, wide - room, row, {}, {0.2f, 0.45f, 0.6f, 0.55f});
        if (new_[size_t(gift)]) shapes.add(room, top + row * 0.4f, row * 0.2f, row * 0.2f, {}, kNew);
        const std::u16string name = words(gift_kind(gift).name);
        const std::string number = std::to_string(book.held[size_t(gift)]);
        texts.add_text(*font, name, room * 1.8f + Panel::width_of(*font, name, size) / 2, middle, size, color);
        if (bags_.are_won()) texts.add_text(*font, std::u16string(number.begin(), number.end()), wide * 0.92f, middle, size, color);
    }
    if (!did_.empty()) texts.add_text(*font, words(did_), wide / 2, high * 0.82f, line, kWhite);
    else if (!kinds_.empty()) texts.add_text(*font, words(asks_ ? "put_in" : std::string(gift_kind(kinds_[chosen_]).name) + "_does"), wide / 2, high * 0.82f, line, kWhite);
    texts.add_text(*font, words(says()), wide / 2, high * 0.91f, line, kPale);
    shapes.draw(renderer, nullptr, height);
    texts.draw_text(renderer, *font, height);
    draw_edge(renderer, at, view.height, height);
}

}  // namespace msr
