#include "game/menus/panels_lock.h"
#include "game/menus/message_window.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/math/ease.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/script/script_host.h"
#include "game/text/button_signs.h"
#include "game/world/ability_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/pickable_component.h"
#include "game/world/sound_there.h"
#include "game/world/sub_areas.h"

namespace msr::game {

namespace {

constexpr Color kWhite{1, 1, 1, 1}, kTextColor{0.8f, 0.9f, 1, 1};
constexpr float kCornerWide = 0.065f, kCornerHigh = 0.108333f, kAboveText = 0.1499989926815033f;   // of the corners

struct PieceMade {
    MessageWindow::Piece piece;
    const char* name;
    const char* picture;
    bool flipped_across = false, flipped_down = false;
};
constexpr PieceMade kMade[] = {   // in the original's order
    {MessageWindow::kTopLeft, "USMTL", "TopScreen_Box04"},
    {MessageWindow::kTopRight, "USMTR", "TopScreen_Box05"},
    {MessageWindow::kBottomLeft, "USMBL", "TopScreen_Box05"},
    {MessageWindow::kBottomRight, "USMBR", "TopScreen_Box03", true},
    {MessageWindow::kTop, "USMT", "TopScreen_Box02"},
    {MessageWindow::kBottom, "USMB", "TopScreen_Box02", false, true},
    {MessageWindow::kLeft, "USML", "TopScreen_Box06"},
    {MessageWindow::kRight, "USMR", "TopScreen_Box06", true},
    {MessageWindow::kMiddle, "USMM", "TopScreen_Box01", true},
};

// One that is on is empty: there is nothing to press.
constexpr Color kButtonBase[3] = {{1, 1, 1, 0}, {1, 1, 1, 2}, {2, 2, 2, 2}};         // @ 0x00794B84
constexpr Color kButtonIcon[3] = {{0, 0, 0, 0}, {0.85f, 0.925f, 1, 1}, {1, 1, 1, 1}};   // @ 0x00794BB4
constexpr ButtonColors kButton{kButtonBase, kButtonIcon, kButtonIcon};

// The places are lay_out's.
CSprite* add_sprite(CDisplayObjectContainer& in, const char* name, const char* picture, const Vector2& size) {
    CSprite* const made = make_sprite(StringId(name), String(picture));
    if (!made) return nullptr;
    place_on_top(made, {.m_position = {0, 0}, .m_size = size});
    made->set_color(kWhite);
    in.add(*made);
    return made;
}

CLabel* add_label(CDisplayObjectContainer& in, const char* name, const char* font, const char* first_text, float down) {
    auto* const made = new CLabel;
    start_widget(*made, StringId(name), nullptr);
    place_on_top(made, {.m_position = {0.15f, down}, .m_size = {0.7f, 0.333333f}});
    made->set_color(kTextColor);
    made->set_font(String(font));
    made->set_text(String(first_text));
    made->set_align(1);
    made->set_centered(true);
    in.add(*made);
    return made;
}

// Whole steps of that many in the screen, and an even number of them.
float even_steps(float size, float rest, float steps, float step) {
    const int32_t whole = crt::to_s32(std::floor((size + rest) * steps));
    return float(whole + (whole & 1)) * step;
}

}  // namespace

// FIX (A), here and in lay_out: a part that isn't there is left out, as when no sheet has its picture. The original goes on through null.
void MessageWindow::make(CDisplayObjectContainer& in) {
    CDisplayObjectContainer* const window = make_container(StringId("USMComposition"), nullptr);
    m_window = window;
    place_on_top(window, {.m_position = {0, 0}, .m_size = {1, 1}, .m_enabled = false});
    in.add(*window);
    for (const PieceMade& each : kMade) {
        CSprite* const made = add_sprite(*window, each.name, each.picture, {kCornerWide, kCornerHigh});
        m_pieces[each.piece] = made;
        if (each.flipped_across || each.flipped_down) flip(made, each.flipped_across, each.flipped_down);
    }
    constexpr Vector2 kBase{0.1525f, 0.104166f}, kSign{0.0425f, 0.0625f}, kLetter{0.0375f, 0.0625f};
    m_yes = {.m_base = add_sprite(*window, "USMABase", "ButtonUpWindow", kBase), .m_icon = add_sprite(*window, "USMAIconA", "IconOK_01", kSign),
             .m_icon_b = add_sprite(*window, "USMAIconB", "A_01", kLetter), .m_colors = kButton};
    CSprite* const no = add_sprite(*window, "USMBBase", "ButtonUpWindow", kBase);
    flip(no, true, false);
    m_no = {.m_base = no, .m_icon = add_sprite(*window, "USMBIconA", "IconX_01", kSign), .m_icon_b = add_sprite(*window, "USMBIconB", "B_01", kLetter), .m_colors = kButton};
    m_item_text = add_label(*window, "USMLH", "digital_hefty", "MessageFontHefty", 0.325f);
    m_text = add_label(*window, "USMLM", "digital_medium", "MessageFontMedium", 0.329166f);
    lay_out({0.2f, 0.066666f});
}

void MessageWindow::lay_out(const Vector2& text) {
    const float wide = even_steps(text.x < 0.2f ? 0.2f : text.x, 0.0025f, 400.0f, 0.0025f);
    const float high = even_steps(text.y < 0.066666f ? 0.066666f : text.y, 0.00416f, 240.0f, 0.004166666883975267f);
    const float side = high + 0.041666f * 2.0f;
    const auto put = [](CDisplayObject* part, const CDisplayObject* from, const Vector2& by) {
        if (!part || !from) return;
        const Vector2 at = from->m_own.place_of_edge(Edge::kOrigin, Edge::kOrigin);
        part->set_position({at.x + by.x, at.y + by.y}, Edge::kOrigin, Edge::kOrigin);
    };
    const auto size = [](CSprite* part, const Vector2& to) { if (part) part->set_size(to); };
    CSprite* p[kPieces];
    for (int i = 0; i < kPieces; ++i) p[i] = m_pieces[i].get();
    const float top = 0.5f - high * 0.5f;
    place(p[kTopLeft], {(0.5f - wide * 0.5f) - kCornerWide, top - kAboveText});
    place(p[kTopRight], {0.5f + wide * 0.5f, top - kAboveText});
    put(p[kTop], p[kTopLeft], {kCornerWide, 0});
    size(p[kTop], {wide, kCornerHigh});
    put(p[kLeft], p[kTopLeft], {0, kCornerHigh});
    size(p[kLeft], {kCornerWide, side});
    put(p[kRight], p[kTopRight], {0, kCornerHigh});
    size(p[kRight], {kCornerWide, side});
    put(p[kBottomLeft], p[kTopLeft], {0, side + kCornerHigh});
    put(p[kBottomRight], p[kTopRight], {0, side + kCornerHigh});
    put(p[kBottom], p[kBottomLeft], {kCornerWide, 0});
    size(p[kBottom], {wide, kCornerHigh});
    put(p[kMiddle], p[kTopLeft], {kCornerWide, kCornerHigh});
    size(p[kMiddle], {wide, side});
    put(m_yes.m_base, p[kBottomRight], {-0.09f, 0});
    put(m_yes.m_icon_b, m_yes.m_base, {0.105f, 0.033333f});
    put(m_yes.m_icon, m_yes.m_base, {0.05f, 0.029166f});
    put(m_no.m_base, p[kBottomLeft], {0.0025f, 0});
    put(m_no.m_icon, m_no.m_base, {0.0575f, 0.033333f});
    put(m_no.m_icon_b, m_no.m_base, {0.01f, 0.033333f});
}

void MessageWindow::begin(Kind kind, const String& yes, const String& no) {
    m_is_open = m_is_moving = m_comes = true;
    m_kind = kind;
    m_part = 0;
    m_seconds = m_there_seconds = 0;
    m_said_yes = m_said_no = false;
    m_yes_function = yes;
    m_no_function = no;
}

// Left out: that what the menu's screen plays is stopped (0x004FC730).
void MessageWindow::ask(const String& text, const String& yes, const String& no) {
    begin(Kind::kAsks, yes, no);
    if (text == "#GUI_USEDNA_CANNOTUSE") {
        m_kind = Kind::kNoDna;
        lock_panels({.lower = true});
        m_dna_light_falls = true;
        paint(m_dna_light.get(), {4, 0.25f, 0.25f, 1});
        const CEntity* const player = g_game ? game_entities().m_player.get() : nullptr;
        if (CAbilityComponent* const abilities = player ? abilities_of(*player) : nullptr) abilities->allow(false);
    }
    enable(true, m_text);
    enable(false, m_item_text);
    const auto has = [](const String& function) { return function.c_str() && *function.c_str(); };
    has(yes) ? m_yes.turn_off(true) : m_yes.turn_on(true);
    has(no) ? m_no.turn_off(true) : m_no.turn_on(true);
    if (CSprite* const corner = m_pieces[kBottomLeft].get()) {
        corner->set_picture(String(has(no) ? "TopScreen_Box03" : "TopScreen_Box05"));   // of 0x007951E0 and 0x007951F4
        flip(corner, !has(no), !has(no));
    }
    if (CLabel* const label = m_text.get()) {
        label->set_text(text);
        label->show_now(false);
        lay_out(label->first_page_size());
    }
    g_menus->m_pauses_game = true;
}

void MessageWindow::show_text(const char* text, bool with_yes, bool as_item) {
    enable(!as_item, m_text);
    enable(as_item, m_item_text);
    CLabel* const label = (as_item ? m_item_text : m_text).get();
    if (label) label->set_text(String(text));
    m_no.turn_on(true);
    with_yes ? m_yes.turn_off(true) : m_yes.turn_on(true);
    if (CSprite* const corner = m_pieces[kBottomLeft].get()) {
        corner->set_picture(String("TopScreen_Box05"));   // of 0x007951F4
        flip(corner, true, true);
    }
    if (label) {
        label->show_now(false);
        lay_out(label->first_page_size());
    }
}

// Left out, here and in the next two: that what the menu's screen plays is stopped (0x004FC730).
void MessageWindow::tell_tank(const String& text, const String& then) {
    begin(Kind::kTank, then, String(""));
    m_said_yes = true;                               // however it is closed
    show_text(text.c_str(), false, true);
    lock_panels();
    script::call("guicallbacks.SetAudioForPickable");
    play_music_stream("streams/music/tank_jingle.wav");
    g_menus->m_pauses_game = true;
}

void MessageWindow::tell_ability(const String& text, const String& then, bool by_script) {
    begin(Kind::kAbility, then, String(""));
    m_said_yes = true;
    show_text(text.c_str(), false, true);
    lock_panels({.upper = by_script});
    if (g_game) g_game->fade_sound_for_menu(true);
    play_music_stream(by_script ? "streams/music/special_ability2_32.wav" : "streams/music/sphere_jingle_placeholder.wav");
    g_menus->m_pauses_game = true;
}

// The original pauses the game for any other number as well, with an empty window. FIX (A): then there is none.
void MessageWindow::tell(Kind kind) {
    if (kind == Kind::kAmiibo && !tells_of_amiibo()) {   // FIX (B): all is as after its answer
        let_abilities_unlock(true);
        return unlock_panels();
    }
    if (kind == Kind::kAmiibo) {
        begin(kind, String(""), String(""));
        show_text("#GUI_AMIIBO_AVAILABLE", true, false);
        lock_panels({.lower = true});
    } else if (kind == Kind::kScanPulse) {
        begin(kind, String("guicallbacks.GoToStateItemSpecialAbilities"), String(""));
        show_text("#GUI_ITEM_ACQUIRED_SCANNING_PULSE", false, true);
        if (g_game) g_game->fade_sound_for_menu(true);
        play_music_stream("streams/music/special_ability2_32.wav");
        // The statue's room has another piece of music from now on, also after a save is loaded. FIX (A): the original makes the sub-areas here when there are none.
        if (g_sub_areas) g_sub_areas->change_setup(StringId("collision_camera_011"), StringId("After_ScanningPulse"), true, false);
    } else {
        return;
    }
    g_menus->m_pauses_game = true;
}

void MessageWindow::give_at_end(CEntity& item) { m_item = EntityHandle(&item); }

void MessageWindow::answer(bool yes) {
    MenuButton& button = yes ? m_yes : m_no;
    if (button.m_is_on) return;
    const char* const function = (yes ? m_yes_function : m_no_function).c_str();
    if (function && *function) (yes ? m_said_yes : m_said_no) = true;
    if (!yes || !leads_to_page()) play_menu_sound(yes ? "gui/hud_ok.wav" : "gui/hud_back.wav");   // of 0x00755560 and 0x00755564
    else if (m_kind == Kind::kScanPulse && g_game) g_game->keep(String("AfterNewAbilityAcquired"), String(""), {});
    button.press(false);
    go();
}

void MessageWindow::go() {
    m_is_moving = true;
    m_seconds = 0;
    m_comes = false;
    if (m_kind == Kind::kAmiibo) let_abilities_unlock(true);
    if (m_kind == Kind::kNoDna || m_kind == Kind::kAmiibo || m_kind == Kind::kTank) unlock_panels();
    if (m_kind == Kind::kScanPulse && m_part < 2) ++m_part;
    else if (leads_to_page()) script::call(String(m_said_yes ? m_yes_function : m_no_function).c_str());
}

void MessageWindow::close() {
    m_is_open = m_is_moving = false;
    m_kind = Kind::kNoDna;
    m_part = 0;
    m_seconds = 0;
    m_comes = true;
    enable(false, m_window);
    g_menus->m_pauses_game = false;
}

// The second and the third text of the Scan Pulse's row.
void MessageWindow::go_on() {
    m_is_moving = m_comes = true;
    m_seconds = m_there_seconds = 0;
    show_text(m_part == 1 ? "#GUI_ITEM_ACQUIRED_SCANNING_PULSE_2" : "#GUI_ITEM_ACQUIRED_SCANNING_PULSE_3_V2", false, false);
}

void MessageWindow::end() {
    if (m_kind == Kind::kTank) play_menu_sound("generic/obtencion.wav");   // of 0x007555A8
    close();
    // Its function may ask the next question.
    if (m_said_yes) script::call(String(m_yes_function).c_str());
    else if (m_said_no) script::call(String(m_no_function).c_str());
}

// Its item is what the page shows as new.
void MessageWindow::give_item() {
    CEntity* const item = m_item.get();
    m_item = EntityHandle();
    static const StringId kPickable("PICKABLE");
    if (auto* const its = item ? dynamic_cast<CPickableItemComponent*>(item->part(kPickable)) : nullptr) its->give_once();
}

void MessageWindow::blink_dna(float seconds) {
    m_there_seconds = crt::canonical(m_there_seconds + seconds);
    const float blinks = m_there_seconds * 3.0f;
    const bool falls = !(crt::to_s32(std::floor(blinks)) & 1);
    if (falls != m_dna_light_falls && !falls) play_menu_sound("gui/hud_nodna.wav", 0.25f);
    m_dna_light_falls = falls;
    set_alpha(m_dna_light.get(), interpolate(0.4f, 1, ease(back_and_forth(blinks))));
}

// It shares its time and its way with the window, and the window gets its light.
void MessageWindow::step_dna_comes(float seconds) {
    constexpr float kEachWay = 0.25f;
    if (!m_dna_comes) return;
    m_seconds = crt::canonical(m_seconds + seconds);
    const float share = crt::canonical(m_seconds * 4.0f);
    const float light = m_comes ? share : crt::canonical(1.0f - share);
    CSprite* const dna = m_dna_light.get();
    set_alpha(dna, m_comes || !dna ? light : crt::canonical(dna->m_own.m_color.a * light));
    set_alpha(m_window.get(), light);
    if (m_seconds >= kEachWay) m_comes = !m_comes, m_seconds = 0;
}

void MessageWindow::wait_for_button(float seconds) {
    if (m_kind == Kind::kNoDna) return blink_dna(seconds);
    if (m_kind != Kind::kTank && m_kind != Kind::kAbility && m_kind != Kind::kScanPulse) return;
    if (!m_yes.m_is_on) return;
    m_there_seconds = crt::canonical(m_there_seconds + seconds);
    const bool is_long = m_kind == Kind::kAbility || (m_kind == Kind::kScanPulse && m_part == 0);   // the music's length
    if (m_there_seconds > (is_long ? 0x1.99999ap+2f : 3.0f)) m_yes.turn_off(false);
}

bool MessageWindow::step(float seconds) {
    if (!m_is_open) return false;
    if (!m_is_moving) {
        wait_for_button(seconds);
        return false;
    }
    constexpr float kMoveSeconds = 0.25f;
    CDisplayObjectContainer* const window = m_window.get();
    if (window && !window->m_own.m_enabled) window->set_enabled(true);
    m_seconds += seconds;
    const bool is_over = !(m_seconds < kMoveSeconds);
    if (is_over) m_seconds = kMoveSeconds;
    const float share = m_comes ? m_seconds * 4.0f : 1.0f - m_seconds * 4.0f;
    if (m_comes && (m_kind == Kind::kTank || m_kind == Kind::kAbility || (m_kind == Kind::kScanPulse && m_part == 0))) {   // with a flash
        const float light = share < 0.5f ? 2.0f : 2.0f - (share - 0.5f) * 2.0f;
        paint(window, {light, light, light, share < 0.5f ? share * 2.0f : 1.0f});
    } else {
        set_alpha(window, share);
    }
    if (CSprite* const light = m_kind == Kind::kNoDna ? m_dna_light.get() : nullptr) set_alpha(light, m_comes ? share : light->m_own.m_color.a * share);
    if (!is_over) return false;
    if (!m_comes) {
        if (m_kind == Kind::kNoDna) paint(m_dna_light.get(), {1, 1, 1, 0});
        // The page's coming closes an ability's, which stays clear until then, and the row, whose last text begins to come once more.
        if (m_kind == Kind::kScanPulse) go_on();
        else if (m_kind != Kind::kAbility) end();
        return false;
    }
    m_is_moving = false;
    return true;
}

void MessageWindow::step_buttons(float seconds) {
    if (!m_is_open) return;
    if (const CLabel* const text = (m_item_text.get() && m_item_text.get()->m_own.m_enabled ? m_item_text : m_text).get(); text && text::g_button_name && text->first_page_lines()) lay_out(text->first_page_size());   // FIX (A): other buttons may take other lines
    if (!m_yes.m_is_on) m_yes.step(seconds);
    if (!m_no.m_is_on) m_no.step(seconds);
}

}  // namespace msr::game
