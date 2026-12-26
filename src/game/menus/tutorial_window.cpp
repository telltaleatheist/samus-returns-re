#include "game/menus/tutorial_window.h"

#include "game/menus/menu_manager.h"
#include "game/menus/widget_requests.h"
#include "game/text/button_signs.h"

namespace msr::game {

TutorialWindowPlace g_tutorial_window_place;
TutorialWindow* g_tutorial_window = nullptr;

namespace {

constexpr float kLeft = 0.0375f, kMiddle = 0.5f, kHalfWide = 0.4625f, kFadeSeconds = 0.2f;
constexpr float kDown = 0.041666f, kLowerEdge = 0.929166f + 0.008333f;
constexpr Color kWhite{1, 1, 1, 1}, kTextColor{0.8f, 0.9f, 1, 1};

struct PieceMade {
    TutorialWindow::Piece piece;
    const char* name;
    const char* picture;
    Vector2 at;
    float height;
    bool flipped;
};
constexpr const char *kTop = "TutorialWindowTop", *kRow = "TutorialWindowMid", *kBottom = "TutorialWindowBot";
constexpr PieceMade kMade[] = {   // in the original's order
    {TutorialWindow::kBottomLeft, "USTBL", kBottom, {kLeft, 0.929166f}, 0.008333f, false},
    {TutorialWindow::kBottomRight, "USTBR", kBottom, {kMiddle, 0.929166f}, 0.008333f, true},
    {TutorialWindow::kLeft1, "USTL1", kRow, {kLeft, 0.870833f}, 0.058333f, false},
    {TutorialWindow::kRight1, "USTR1", kRow, {kMiddle, 0.870833f}, 0.058333f, true},
    {TutorialWindow::kLeft2, "USTL2", kRow, {kLeft, 0.8125f}, 0.058333f, false},
    {TutorialWindow::kRight2, "USTR2", kRow, {kMiddle, 0.8125f}, 0.058333f, true},
    {TutorialWindow::kLeft3, "USTL3", kRow, {kLeft, 0.754166f}, 0.058333f, false},
    {TutorialWindow::kRight3, "USTR3", kRow, {kMiddle, 0.754166f}, 0.058333f, true},
    {TutorialWindow::kLeft4, "USTL4", kRow, {kLeft, 0.695833f}, 0.058333f, false},
    {TutorialWindow::kRight4, "USTR4", kRow, {kMiddle, 0.695833f}, 0.058333f, true},
    {TutorialWindow::kTopLeft, "USTTL", kTop, {kLeft, 0.670833f}, 0.025f, false},
    {TutorialWindow::kTopRight, "USTTR", kTop, {kMiddle, 0.670833f}, 0.025f, true},
};

// The upper edge and the text, by the lines.
constexpr struct { float top, text; } kFits[] = {{0.845832f, 0.766666f}, {0.787499f, 0.7375f}, {0.729166f, 0.704166f}, {0.670833f, 0.679166f}};

constexpr const char* kTexts[] = {nullptr, "#GUI_TUTORIAL_MISSILE_00", "#GUI_TUTORIAL_AIMING_00", "#GUI_TUTORIAL_AIMING_01",   // @ 0x00795280
                                  "#GUI_TUTORIAL_MISSILE_AIMING_00", "#GUI_MELEE_TUTO_TEXT", "#GUI_MELEE_TUTO_REMINDER_TEXT"};

// A place or a size in the window for how large it is. Its parts have it themselves, as one that is moved later doesn't take the window's scale again: docs/menus.md, "Place".
Vector2 sized(const Vector2& by) { return {by.x * g_tutorial_window_place.size, by.y * g_tutorial_window_place.size}; }

// Its step comes once a step of the game, whatever has changed, as the menu's does.
class MenuOfPlay : public CDisplayObjectContainer {
 public:
    MenuOfPlay() {
        mF0 = true;
        g_tutorial_window = &m_tutorial;
    }
    ~MenuOfPlay() override {
        if (g_tutorial_window == &m_tutorial) g_tutorial_window = nullptr;
    }
    void step(float seconds) override {
        m_tutorial.step(seconds);
        CDisplayObjectContainer::step(seconds);
    }

    TutorialWindow m_tutorial;
};

}  // namespace

// FIX (A), here and below: a part that isn't there is left out, as when no sheet has its picture. The original goes on through null.
void TutorialWindow::make(CDisplayObjectContainer& in) {
    const TutorialWindowPlace& place = g_tutorial_window_place;
    CDisplayObjectContainer* const window = make_container(StringId("USTComposition"), nullptr);
    m_window = window;
    place_on_top(window, {.m_position = {(1 - place.size) * kMiddle + place.across, kDown + (1 - place.size) * kLowerEdge + place.down}, .m_size = {1, 1}, .m_enabled = false});
    in.add(*window);
    for (const PieceMade& each : kMade) {
        CSprite* const made = make_sprite(StringId(each.name), String(each.picture));
        m_pieces[each.piece] = made;
        if (!made) continue;
        place_on_top(made, {.m_position = sized(each.at), .m_size = sized({kHalfWide, each.height})});
        made->set_color(kWhite);
        made->set_second_color(false);
        if (each.flipped) flip(made, true, false);
        window->add(*made);
    }
    auto* const text = new CLabel;
    start_widget(*text, StringId("USTL"), nullptr);
    m_text = text;
    place_on_top(text, {.m_position = sized({0.0625f, 0.6666667f}), .m_size = sized({0.875f, 0.25f})});
    text->m_text_size = place.size;
    text->set_color(kTextColor);
    text->set_font(String("digital_medium"));
    text->set_align(1);
    text->set_centered(true);
    window->add(*text);
}

void TutorialWindow::fade_out() {
    if (!m_is_fading) {
        m_is_fading = true;
        m_seconds = 0;
    } else if (m_fades_in) {
        m_seconds = kFadeSeconds - m_seconds;
    }
    m_fades_in = false;
}

void TutorialWindow::show(TutorialMessage message) {
    if (m_message == message) return;
    if (m_is_there) {
        fade_out();
        m_waiting = message;
        return;
    }
    m_is_there = m_is_fading = m_fades_in = true;
    m_seconds = 0;
    m_message = message;
    m_waiting = TutorialMessage::kNone;
    CLabel* const text = m_text.get();
    if (!text) return;
    if (message >= TutorialMessage::kMissile && message <= TutorialMessage::kMeleeAgain) {
        text->set_text(String(kTexts[int32_t(message)]));
        if (text::g_button_name) text->set_text(text::with_button_names(text->m_text));   // FIX (A): the player has other buttons
    }
    text->show_now(false);
    fit(text->first_page_lines());
}

void TutorialWindow::drop(bool also_waiting) {
    if (also_waiting) m_waiting = TutorialMessage::kNone;
    if (m_is_there) fade_out();
}

void TutorialWindow::forget(bool hide) {
    m_is_there = m_is_fading = m_fades_in = false;
    m_seconds = 0;
    m_message = TutorialMessage::kNone;
    if (CDisplayObject* const window = m_window.get(); hide && window) window->set_enabled(false);
}

void TutorialWindow::step(float seconds) {
    CDisplayObjectContainer* const window = m_window.get();
    if (!m_is_there || !m_is_fading || !window) return;
    if (!window->m_own.m_enabled) window->set_enabled(true);
    m_seconds += seconds;
    const bool is_over = !(m_seconds < kFadeSeconds);
    if (is_over) m_seconds = kFadeSeconds;
    Color color = window->m_own.m_color;
    color.a = m_fades_in ? m_seconds * 5 : 1 - m_seconds * 5;
    window->set_color(color);
    if (!is_over) return;
    m_is_fading = false;
    if (m_fades_in) return;
    m_is_there = false;
    m_seconds = 0;
    m_message = TutorialMessage::kNone;
    if (m_waiting != TutorialMessage::kNone)
        show(m_waiting);
    else
        window->set_enabled(false);
}

void TutorialWindow::fit(uint32_t lines) {
    if (lines < 1 || lines > 4) return;
    const auto turn = [&](Piece piece, bool on) { if (CSprite* const it = m_pieces[piece].get()) it->set_enabled(on); };
    const auto put = [](CDisplayObject* part, const Vector2& at) { if (part) part->set_position(sized(at), Edge::kOrigin, Edge::kOrigin); };
    for (uint32_t row = 1; row < 4; ++row) turn(Piece(kLeft1 + row), lines > row), turn(Piece(kRight1 + row), lines > row);
    const auto& fits = kFits[lines - 1];
    put(m_pieces[kTopLeft].get(), {kLeft, fits.top});
    put(m_pieces[kTopRight].get(), {kMiddle, fits.top});
    put(m_text.get(), {0.0625f, fits.text});
}

void make_menu_of_play(ObjectRef& menu) {
    take_away_menu_of_play(menu);
    if (!g_menus || !g_menus->m_root) return;            // nothing is shown, as in the tests
    auto* const made = new MenuOfPlay;
    start_widget(*made, StringId("IngameMenuRoot"), nullptr);
    menu = ObjectRef(made);
    made->set_focusable(false);
    made->m_tutorial.make(*made);
    g_menus->m_root->add_first(*made);
}

void take_away_menu_of_play(ObjectRef& menu) {
    if (auto* const there = static_cast<CDisplayObject*>(menu.get())) delete_widget(*there);
    menu.clear();
}

}  // namespace msr::game
