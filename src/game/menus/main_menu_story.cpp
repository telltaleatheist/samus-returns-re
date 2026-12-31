// The main menu's story before a new game: state 35, ten pages that type themselves out, nine of them with a picture above.
// docs/menus.md, "From an empty file to the game".
#include "crt/arm_float.h"
#include "game/base/named_values.h"
#include "game/base/string.h"
#include "game/math/ease.h"
#include "game/menus/main_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/main_menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/menus/sprite_sheet.h"

namespace msr::game {

namespace {

constexpr int32_t kLastPage = 9, kSheetWidth = 512, kSheetHeight = 256;
constexpr float kFadeSeconds = 0.5f, kLettersASecond = 33, kLeaveSeconds = 0.75f;

// What m_page_part counts through.
enum PagePart : int32_t { kBegins, kIsMade, kComes, kTypes, kRests, kGoes };

// One of the three parts of a page's picture: the left eye's, the right eye's, and what both see. The original has their names in
// tables at 0x007961AC, 0x00796260 and 0x0079647C (the sheets) and at 0x00796314, 0x007963C8 and 0x00796530 (the pictures).
struct PicturePart {
    const char *in_file, *in_name;
};
constexpr PicturePart kPictureParts[3] = {{"left", "Left"}, {"right", "Right"}, {"center", "Center"}};

String sheet_name(int32_t picture, const PicturePart& part) {
    return String(("gui/textures/intro00" + std::to_string(picture + 1) + "texture" + part.in_file + ".bctex").c_str());
}

// Does nothing for the page before the first picture. The original reads the string before each table there, which no sheet is named.
void drop_picture(int32_t picture) {
    if (picture < 0) return;
    for (const PicturePart& part : kPictureParts) sprite_sheets().remove_sheet(sheet_name(picture, part), true);
}

}  // namespace

void set_picture_box(NamedValues& values, const PixelBox& box) {
    values.set(StringId("TextureWidth"), kSheetWidth);
    values.set(StringId("TextureHeight"), kSheetHeight);
    values.set(StringId("AngleOffset"), 0);
    values.set(StringId("UPixelOffset"), box.x);
    values.set(StringId("VPixelOffset"), box.y);
    values.set(StringId("UPixelScale"), box.width);
    values.set(StringId("VPixelScale"), box.height);
}

void show_picture_part(CSprite* sprite, const String& sheet, const String& name, int32_t shown_to, const PixelBox& box) {
    NamedValues values;
    set_picture_box(values, box);
    sprite_sheets().add_sheet(sheet, kSheetWidth, kSheetHeight);
    sprite_sheets().add_item(sheet, name, values);
    if (!sprite) return;
    sprite->set_enabled(true);
    sprite->set_picture(name);
    sprite->show();
    sprite->set_per_eye(true);
    sprite->set_shown_to(shown_to);
}

// In place of the one before. @ 0x004D70E4
void CLowerScreenMenu::show_story_picture(int32_t picture) {
    drop_picture(picture - 1);
    CSprite* const sprites[3] = {m_picture_left.get(), m_picture_right.get(), m_picture_center.get()};
    for (int32_t i = 0; i < 3; ++i) {
        const PicturePart& part = kPictureParts[i];
        show_picture_part(sprites[i], sheet_name(picture, part), String(("Intro" + std::string(part.in_name) + std::to_string(picture + 1)).c_str()), i);
    }
}

// @ 0x004C91B8
void CLowerScreenMenu::enter_story() {
    choose_menu_music(true, false, false);
    enable(false, m_top, m_bottom, m_middle, m_fade);
    enable(true, m_circle, m_intro);
    set_alpha(m_intro.get(), 0);
    enable(true, m_intro_text);
    enable(false, m_text_indicator, m_intro_indicator);
    enable(true, m_top_gallery, m_complete_images, m_top_fade);
    paint(m_top_fade.get(), {0, 0, 0, 1});
    m_accept.turn_off(true);
    m_back.turn_off(true);
    g_menus->set_focus(m_composition.get(), false);
    m_page = 0;
    m_page_part = kBegins;
    m_state_seconds = 0;
    m_letters_typed = 0;
    m_indicator_seconds = 0;
}

// @ 0x004C76E4
void CLowerScreenMenu::leave_story() {
    drop_picture(m_page - 1);
    enable(false, m_top_gallery);
    g_menus->set_focus(m_composition.get(), false);
}

// The sign that A leads on comes and goes three times in two seconds. The original does the same to m_text_indicator when it is asked
// to, for other states. @ 0x004CA3A8
void CLowerScreenMenu::step_story_indicator(float seconds) {
    m_indicator_seconds += seconds;
    set_alpha(m_intro_indicator.get(), interpolate(0.25f, 1, ease(1.0f - back_and_forth(m_indicator_seconds * 3.0f))));
}

// Inline in 0x004CA968 and 0x004D15B8.
void CLowerScreenMenu::end_typing() {
    if (m_is_typing_heard) stop_typing_sound();
    m_is_typing_heard = false;
    if (CLabel* const text = m_intro_text.get()) text->set_glyphs_shown(text->m_glyphs);
    m_page_part = kRests;
    m_state_seconds = 0;
    enable(true, m_intro_indicator);
}

// The first page has the upper screen black; from the second on, its black comes and goes with the text.
void CLowerScreenMenu::fade_story(float shown, float black) {
    if (m_page != 0) set_alpha(m_top_fade.get(), black);
    set_alpha(m_intro.get(), shown);
}

// @ 0x004CA968
void CLowerScreenMenu::step_story(float seconds) {
    step_story_indicator(seconds);
    m_back.step(seconds);
    m_accept.step(seconds);
    m_state_seconds += seconds;
    CLabel* const text = m_intro_text.get();
    switch (m_page_part) {
        case kBegins: m_page_part = kIsMade; break;
        case kIsMade:
            if (m_page != 0) show_story_picture(m_page - 1);
            enable(false, m_intro_indicator);
            if (text) {
                text->set_text(String(("#GUI_CUTSCENE_OPENING_" + std::to_string(m_page + 1)).c_str()));   // of 0x007960E4
                text->show_now(true);
                text->set_glyphs_shown(0);
                const float height = text->first_page_size().y;   // below the text, halfway to the label's end
                if (CDisplayObject* const indicator = m_intro_indicator.get())
                    place(indicator, {indicator->m_own.place_of_edge(Edge::kOrigin, Edge::kOrigin).x, height + (text->m_own.m_size.y - height) * 0.5f});
            }
            m_letters_typed = 0;
            m_page_part = kComes;
            break;
        case kComes:
            if (crt::gt_or_nan(m_state_seconds, kFadeSeconds)) {
                fade_story(1, 0);
                m_page_part = kTypes;
                m_state_seconds -= kFadeSeconds;
            } else {
                fade_story(m_state_seconds * 2.0f, 1.0f - m_state_seconds * 2.0f);
            }
            break;
        case kTypes: {
            m_letters_typed += seconds * kLettersASecond;
            const int32_t letters = crt::to_s32(std::floor(m_letters_typed));
            if (!text || letters >= text->m_glyphs) {
                end_typing();
                break;
            }
            if (!m_is_typing_heard) m_is_typing_heard = start_typing_sound();
            text->set_glyphs_shown(letters);
            break;
        }
        case kGoes:
            if (crt::gt_or_nan(m_state_seconds, kFadeSeconds)) {
                fade_story(0, 1);
                m_page_part = kBegins;
                m_state_seconds -= kFadeSeconds;
                ++m_page;
            } else {
                fade_story(1.0f - m_state_seconds * 2.0f, m_state_seconds * 2.0f);
            }
            break;
        default: break;
    }
}

// On to the game: the text and its picture go, then the menu's circle, and the logo's background comes. @ 0x004DBE48
void CLowerScreenMenu::change_story_and_game(float seconds) {
    m_change_seconds += seconds;
    const bool is_over = crt::ge_or_nan(m_change_seconds, kLeaveSeconds);
    if (is_over) m_change_seconds = kLeaveSeconds;
    step_story(seconds);
    constexpr float kThird = 0.333333f;
    const float left = 1.0f - m_change_seconds * 1.5f;
    const bool is_early = crt::ge_or_nan(left, kThird);
    const float shown = is_early ? (left - kThird) * 1.5f : 0.0f, background = is_early ? 1.0f : left * 3.0f;
    set_alpha(m_circle.get(), shown);
    set_alpha(m_intro.get(), shown);
    set_alpha(m_top_fade.get(), 1.0f - shown);
    enable(true, m_background_logo);
    set_alpha(m_background_logo.get(), 1.0f - background);
    if (is_over) end_change();
}

// The rest of the page, then the next one, and from the last on to the game. @ 0x004D15B8
void CLowerScreenMenu::accept_story() {
    if (m_page_part == kTypes) return end_typing();
    if (m_page_part != kRests) return;
    if (m_page == kLastPage) {
        go_to_state(34, true, false);
    } else {
        m_page_part = kGoes;
        m_state_seconds = 0;
    }
    play_menu_sound("gui/hud_text.wav");   // of 0x00755A58
}

}  // namespace msr::game
