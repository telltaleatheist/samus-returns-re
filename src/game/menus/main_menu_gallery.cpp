// The main menu's gallery, state 26, and the images of it that are won in the areas, state 30. The rest of it is in main_menu_gallery_extras.cpp. docs/menus.md, "The gallery".
#include "crt/arm_float.h"
#include "game/base/string.h"
#include "game/engine/game_object.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/scene.h"
#include "game/math/interpolate.h"
#include "game/menus/main_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/main_menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/menus/sprite_sheet.h"

namespace msr::game {

namespace {

constexpr float kChangeSeconds = 0.25f, kFadeSeconds = 0.125f, kBetweenQuarters = 0.5f;
constexpr float kAcross = 0.20625f, kApart = 0.158333f;
constexpr int32_t kGallery = 26, kImages = 30;       // states; those after the images are what the amiibo open
constexpr int32_t kAll = 9, kLast = 10;              // the image for all areas together, and the one behind it
constexpr int8_t kWhole = 4;

// What m_gallery_part counts through.
enum GalleryPart : int32_t { kRests, kUncovers, kIsHidden, kIsMade, kCovers, kOpens, kCompletes, kBecomesLast, kLastComes };

// The three parts of a whole image: the left eye's, the right eye's, and what both see. The original has their names in tables at
// 0x00796620, 0x007967D8 and 0x00796990 (the sheets) and at 0x007966FC, 0x007968B4 and 0x00796A6C (the pictures).
struct ImagePart {
    const char *in_file, *in_name;
};
constexpr ImagePart kParts[3] = {{"left", "Left"}, {"right", "Right"}, {"center", "Center"}};

String sheet_name(int32_t image, const char* part, const char* color = "") {
    const std::string number = std::to_string(image + 1);
    return String(("gui/textures/chozogallery" + std::string(3 - number.size(), '0') + number + color + "texture" + part + ".bctex").c_str());
}

String quarters_sheet(int32_t image) { return sheet_name(image, "blue"); }   // of 0x00796B48

void drop_sheet(const String& name) { sprite_sheets().remove_sheet(name, true); }

// For step_completion(): times from 0 to 1, for the flare with its size, or how much of it is seen. @ 0x004DF0FC
constexpr float kFlareSizes[] = {0.25f, 0.28f, 0.13333333f, 0.33333334f, 0.48f, 0.39166668f, 0.41666666f, 0.73f, 0.65f, 0.5f, 1.03f, 0.9083333f,
                                 0.5833333f, 1.38f, 1.2f, 0.6666667f, 0.755f, 0.7f, 0.75f, 0.38f, 0.24166667f, 0.8333333f, 0.13f, 0.11666667f};
constexpr float kFlareGoes[] = {0.5833333f, 1, 0.6666667f, 0.67f, 0.75f, 0.34f, 0.8333333f, 0.12f};
constexpr float kFlashAt = 0.75f, kBarsAt = 0.41666666f, kBarsSpeed = 2.5f;
constexpr float kBarsDown[16] = {0.041666668f, 0.075f, 0.11666667f, 0.14166667f, 0.23333333f, 0.3f, 0.35f, 0.4f,
                                 0.5416667f, 0.7f, 0.75f, 0.8f, 0.85833335f, 0.8833333f, 0.9166667f, 0.9583333f};   // @ 0x006C6944

// For step_last_image(), how much is seen of the image in red and of the black before it. A step may still ask once it is over: the
// original then reads what follows, which is the size of the last image in its texture. @ 0x004E070C
constexpr float kRedAndBlack[] = {0, 0, 0, 0.14285715f, 0, 0, 0.2857143f, 1, 0, 0.33333334f, 1, 0, 0.47619048f, 0, 0, 0.9047619f, 0, 0, 1, 0, 1,
                                  0, 0.8203125f, 1};
constexpr int32_t kRedAndBlackPoints = 7;
constexpr float kLastImageSpeed = 0.05f;
constexpr PixelBox kLastImageBox{43, 0, 420, 256};

}  // namespace

// From two to four buttons, by what the amiibo opened: only the images of the areas are always there. @ 0x004AE440
void CLowerScreenMenu::enter_gallery() {
    const FileSummary& file = *m_chosen_slot->m_file;
    show_bars("#GUI_GALLERY_TITLE", true);    // of 0x00707A98
    set_alpha(m_middle.get(), 0);
    enable(false, m_label, m_slot_label);
    struct Part {
        const char* text;                     // of 0x00707A68, 0x00707AB4, 0x00707A70, 0x00707AF4
        bool is_there, is_new;
    };
    const Part parts[4] = {{"#GUI_CHOZO_STORY", true, new_gallery_image(file) >= 0},
                           {"#GUI_METROID_II_ART", file.m_metroid_2_unlocked, !file.m_metroid_2_seen},
                           {"#GUI_CONCEPT_ART", file.m_concept_art_unlocked, !file.m_concept_art_seen},
                           {"#GUI_MUSIC", file.m_music_unlocked, !file.m_music_seen}};
    constexpr float kFirstDown[4] = {0.3f, 0.2f, 0.1375f, 0.058333f};
    float down = kFirstDown[size_t(parts[1].is_there + parts[2].is_there + parts[3].is_there)];
    for (size_t i = 0; i < 4; ++i) {
        BigMenuButton& button = m_big_buttons[i];
        enable(parts[i].is_there, button);
        if (!parts[i].is_there) continue;
        if (button.m_label) button.m_label->set_text(String(parts[i].text));
        if (parts[i].is_new) put_badge(button, true);
        place_big_button(button, {kAcross, down});
        down += kApart;
    }
    for (const FileSlot& slot : m_slots)
        if (slot.m_container) slot.m_container->set_enabled(false);
    enable(false, m_slot, m_huge_middle, m_huge_bottom, m_gallery);
    m_accept.turn_off(true);
    m_back.turn_off(true);
    const size_t chosen = m_state_before > kImages && m_state_before <= kImages + 3 ? size_t(m_state_before - kImages) : 0;
    go_to_big_button(m_big_buttons[chosen], true, false, false);
    g_menus->set_focus(m_composition.get(), false);
}

// @ 0x004AD01C
void CLowerScreenMenu::leave_gallery() {
    reset_big_buttons();
    put_badge(m_big_buttons[0], false);
    g_menus->set_focus(m_composition.get(), false);
}

// From and to an image. @ 0x004C8EE4
void CLowerScreenMenu::open_gallery(float seconds) {
    m_change_seconds += seconds;
    const bool is_over = crt::ge_or_nan(m_change_seconds, kChangeSeconds);
    if (is_over) m_change_seconds = kChangeSeconds;
    const float shown = m_is_leaving ? 1.0f - m_change_seconds * 4.0f : m_change_seconds * 4.0f;
    step_file_options(seconds);
    move_bars(shown);
    enable(true, m_top_fade);
    set_alpha(m_top_fade.get(), 1.0f - shown);
    if (is_over) end_change();
}

// From and to the file's options. @ 0x004CA6E4
void CLowerScreenMenu::change_gallery(float seconds) {
    m_change_seconds += seconds;
    const bool is_over = crt::ge_or_nan(m_change_seconds, kChangeSeconds);
    if (is_over) m_change_seconds = kChangeSeconds;
    if (m_is_leaving) step_file_options(seconds);
    move_bars(m_is_leaving ? 1.0f - m_change_seconds * 4.0f : m_change_seconds * 4.0f, 0.09375f);
    if (is_over) end_change();
}

// The original has the four buttons' functions written out in it. @ 0x004C0B68
void CLowerScreenMenu::accept_in_gallery() {
    m_accept.press(false);
    for (uint32_t i = 0; i < m_big_buttons.size(); ++i)
        if (m_chosen_big_button == &m_big_buttons[i]) return press_in_gallery(i);
}

// @ 0x004D7EC0, 0x004D7F50, 0x004D7FE4, 0x004D8078
void CLowerScreenMenu::press_in_gallery(uint32_t number) {
    const int32_t next = kImages + int32_t(number);
    if (!can_go_to(next, true, false)) return;
    play_menu_sound(kAcceptSound);
    go_to_big_button(m_big_buttons[number], false, true, false);
    go_to_state(next, true, false);
}

bool CLowerScreenMenu::has_quarters_to_open() const {
    const FileSummary& file = *m_chosen_slot->m_file;
    return file.m_quarters_seen[m_image] < file.m_quarters_won[m_image];
}

void CLowerScreenMenu::go_on_in_gallery(int32_t part) {
    m_gallery_part = part;
    m_state_seconds = 0;
}

// Begins with the first one that has a new quarter. @ 0x004C1740
void CLowerScreenMenu::enter_images() {
    show_gallery_world(false);                // what the images' background covers
    show_top_and_bottom("#GUI_CHOZO_STORY_TITLE", false);   // of 0x00707A6C
    enable(true, m_gallery, m_top_gallery);
    const FileSummary& file = *m_chosen_slot->m_file;
    m_gallery_part = kUncovers;
    m_image = new_gallery_image(file);
    make_gallery_busy(true, true);
    if (m_image < 0) {
        m_image = 0;
        m_gallery_part = kRests;
        make_gallery_busy(false, true);
    }
    m_image_before = -1;
    m_image_count = file.m_quarters_won[kLast] == kWhole && file.m_quarters_seen[kLast] == kWhole ? 11 : 10;
    m_goes_to_image = false;
    show_image();
    show_image_number();
    quiet_menu_surroundings(true);
    play_menu_tune("m_prologue99");
    g_menus->set_focus(m_composition.get(), false);
}

// @ 0x004BFD98
void CLowerScreenMenu::leave_images() {
    for (const ImagePart& part : kParts) drop_sheet(sheet_name(m_image, part.in_file));
    show_gallery_world(true);
    enable(false, m_top_gallery);
    quiet_menu_surroundings(false);
    play_menu_tune("m_select99");
    g_menus->set_focus(m_composition.get(), false);
}

// @ 0x004D4AF8
void CLowerScreenMenu::change_images(float seconds) {
    m_change_seconds += seconds;
    const bool is_over = crt::ge_or_nan(m_change_seconds, kChangeSeconds);
    if (is_over) m_change_seconds = kChangeSeconds;
    const float shown = m_is_leaving ? 1.0f - m_change_seconds * 4.0f : m_change_seconds * 4.0f;
    move_top_and_bottom(shown);
    place(m_gallery.get(), {interpolate(0.09375f, 0, shown), 0.125f});
    set_alpha(m_gallery.get(), shown);
    enable(true, m_top_fade);
    set_alpha(m_top_fade.get(), 1.0f - shown);
    if (is_over) end_change();
}

void show_gallery_world(bool shown) {
    if (g_frame_drawing && g_frame_drawing->m_scene) g_frame_drawing->m_scene->m_passes[kPassWorld]->m_draws = shown;
}

// Not before the image is there. @ 0x004C7594
void CLowerScreenMenu::go_back_from_images() {
    if (m_gallery_is_busy) return;
    if (m_gallery_part != kRests) {
        m_kept_input = kKeptBack;
        return;
    }
    go_back_from_options(kGallery);
    m_kept_input = kKeptNone;
}

// Its buttons go dark while quarters open, and come back but for an arrow with nothing behind it. By the right arrow, that one flashes.
void CLowerScreenMenu::make_gallery_busy(bool busy, bool at_once, bool by_right) {
    if (m_gallery_is_busy == busy) return;
    m_gallery_is_busy = busy;
    if (!busy) {
        m_back.turn_off(at_once);
        if (m_image != 0 || m_state != kImages) m_gallery_left.turn_off(at_once);
        if (m_image != m_image_count - 1 || m_state != kImages) m_gallery_right.turn_off(at_once);
        return;
    }
    m_back.turn_on(at_once);
    m_gallery_left.turn_on(at_once);
    if (!by_right) return m_gallery_right.turn_on(at_once);
    play_menu_sound("gui/hud_up.wav");        // of 0x00755A54
    m_gallery_right.press(true);
}

// One that isn't whole shows its quarters, and of those that aren't won only a padlock. The sheet of the one before with what both eyes see
// stays: the original drops this one's instead.
void CLowerScreenMenu::show_image() {
    if (m_image_before >= 0 && m_image_before <= kLast) {
        drop_sheet(sheet_name(m_image_before, kParts[0].in_file));
        drop_sheet(sheet_name(m_image_before, kParts[1].in_file));
        if (m_image_before < kLast) drop_sheet(quarters_sheet(m_image_before));
        drop_sheet(sheet_name(m_image, kParts[2].in_file));
    }
    const FileSummary& file = *m_chosen_slot->m_file;
    const int32_t won = file.m_quarters_won[m_image], seen = file.m_quarters_seen[m_image];
    if (seen >= kWhole || m_image == kLast) return show_whole_image(m_image);
    if (won >= kWhole) {
        show_whole_image(m_image);
        if (m_image == kAll) {                // in red, for step_last_image()
            CSprite* const sprites[3] = {m_transition_left.get(), m_transition_right.get(), m_transition_center.get()};
            for (int32_t i = 0; i < 3; ++i)   // of 0x00795F54 and 0x00795F90
                show_picture_part(sprites[i], sheet_name(kAll, kParts[i].in_file, "red"), String(("ChozoStoryRed" + std::string(kParts[i].in_name)).c_str()), i);
            enable(false, m_transition_left, m_transition_right, m_transition_center);
        }
    }
    show_quarters(won, seen);
}

void CLowerScreenMenu::show_quarters(int32_t won, int32_t seen) {
    enable(false, m_complete_images);
    enable(true, m_incomplete_images);
    constexpr int32_t kAcrossApart = 191, kDownApart = 110;
    const String sheet = quarters_sheet(m_image);
    if (!sprite_sheets().sheet(sheet)) sprite_sheets().add_sheet(sheet, 512, 256);
    for (int32_t i = 0; i < int32_t(m_quarters.size()); ++i) {
        GalleryQuarter& quarter = m_quarters[size_t(i)];
        paint(quarter.m_lock.get(), {1, 1, 1, 1});
        paint(quarter.m_image.get(), {1, 1, 1, 1});
        if (i < won) {
            const String name(("ChozoStoryBlue" + std::to_string(m_image + 1) + std::to_string(i)).c_str());   // of 0x00796C10
            NamedValues values;
            set_picture_box(values, {i % 2 * kAcrossApart, i / 2 * kDownApart, 192, 111});
            sprite_sheets().add_item(sheet, name, values);
            if (CSprite* const image = quarter.m_image.get()) image->set_picture(name), image->show();
        }
        quarter.set_state(i < won && i < seen ? 2 : 1);
    }
}

void CLowerScreenMenu::show_whole_image(int32_t image) {
    enable(false, m_incomplete_images);
    enable(true, m_complete_images);
    CSprite* const sprites[3] = {m_picture_left.get(), m_picture_right.get(), m_picture_center.get()};
    for (int32_t i = 0; i < 3; ++i) {
        const String name(("ChozoStory" + std::string(kParts[i].in_name) + std::to_string(image + 1)).c_str());
        show_picture_part(sprites[i], sheet_name(image, kParts[i].in_file), name, i, image == kLast ? kLastImageBox : PixelBox{});
        if (sprites[i]) sprites[i]->set_smooth(image == kLast);   // that one gets larger
    }
    if (image == kLast && sprites[0]) m_last_image.m_picture_size = {sprites[0]->m_frame.width, sprites[0]->m_frame.height};
}

// Its number among them, and the arrow that led there. The last one has none while it comes.
void CLowerScreenMenu::show_image_number() {
    if (!(m_state == kImages && m_gallery_is_busy) && m_image_before != -1) press_gallery_arrow();
    const bool is_coming = m_state == kImages && m_image == kLast && m_chosen_slot->m_file->m_quarters_seen[kLast] == 0;
    enable(is_coming, m_gallery_extra_text);
    if (CLabel* const text = m_gallery_text.get())
        text->set_text(String(is_coming ? "     / 10" : (std::to_string(m_image + 1) + " / " + std::to_string(m_image_count)).c_str()));
}

// From the last one around to the first it goes to the right, too, though the number gets smaller; and the other way around.
void CLowerScreenMenu::press_gallery_arrow() {
    const bool at_end = m_state == kImages && (m_image == 0 || m_image == m_image_count - 1);
    const int32_t way = m_image - m_image_before;
    if (way == 0) return;
    if (way == -1 || way > 1) {
        play_menu_sound("gui/hud_down.wav");  // of 0x00755A50
        m_gallery_left.press(at_end);
        m_gallery_right.turn_off(false);
        return;
    }
    play_menu_sound("gui/hud_up.wav");        // of 0x00755A54
    m_gallery_right.press(way == 1 && at_end);
    if (way < -1 && at_end) m_gallery_left.turn_on(false);
    else m_gallery_left.turn_off(false);
}

void CLowerScreenMenu::fade_images(float black) {
    CSprite* const fade = m_top_fade.get();
    if (!fade) return;
    const Color& now = fade->m_own.m_color;
    fade->set_color({m159 ? black : 0, now.g, now.b, black});
}

void CLowerScreenMenu::mark_as_seen(int32_t quarters) {
    m_chosen_slot->m_file->m_quarters_seen[m_image] = int8_t(quarters);
    g_game->set_in_profile(name_of_quarters_seen(m_image), quarters);
    g_game->save_profile();
}

// The black is gone: what was pressed meanwhile is done, or the new quarters open.
void CLowerScreenMenu::after_image_came() {
    m159 = false;
    fade_images(0);
    const bool opens = has_quarters_to_open();
    const int32_t kept = m_kept_input;
    m_kept_input = kKeptNone;
    if (kept == kKeptRight || kept == kKeptLeft) {
        go_on_in_gallery(kCovers);
        show_image_number();
        if (opens) return;
    } else if (opens) {
        make_gallery_busy(true, false);
        go_on_in_gallery(kOpens);
        m_goes_to_image = false;
        m_quarters_open.play("gui/hud_unlockchozoloop.wav", 1);   // of 0x00755A64
        return;
    } else {
        m_gallery_part = kRests;
        m_goes_to_image = false;
        if (kept == kKeptBack) go_back_from_images();
    }
    make_gallery_busy(false, false);
}

// One after the other, half a second apart. Each counts as seen once it is open, also in the file.
void CLowerScreenMenu::open_quarters(float seconds) {
    m_kept_input = kKeptNone;
    const FileSummary& file = *m_chosen_slot->m_file;
    const int32_t won = file.m_quarters_won[m_image], seen = file.m_quarters_seen[m_image];
    if (seen >= won) {
        m_quarters_open.stop();
        if (seen == kWhole) m_state_seconds = 1;
        m_gallery_part = seen == kWhole ? kCompletes : kRests;
        return;
    }
    const auto step_one = [&](GalleryQuarter& quarter) {
        if (!quarter.step_opening(seconds)) return;
        quarter.set_state(2);
        mark_as_seen(m_image == kLast ? kWhole : file.m_quarters_seen[m_image] + 1);
    };
    for (GalleryQuarter& quarter : m_quarters)
        if (quarter.m_opening.m_runs) step_one(quarter);
    if (m_state_seconds > 0) {
        m_state_seconds -= seconds;
        return;
    }
    for (int32_t i = seen; i < won; ++i) {
        if (m_quarters[size_t(i)].m_opening.m_runs) continue;
        step_one(m_quarters[size_t(i)]);
        break;
    }
    m_state_seconds = kBetweenQuarters;
}

// @ 0x004C46D4
void CLowerScreenMenu::step_images(float seconds) {
    m_gallery_left.step(seconds);
    m_gallery_right.step(seconds);
    m_back.step(seconds);
    FileSummary& file = *m_chosen_slot->m_file;
    switch (m_gallery_part) {
        case kRests:
            if (m_goes_to_image) {
                go_on_in_gallery(kCovers);
                show_image_number();
            } else if (m_gallery_is_busy) {
                make_gallery_busy(false, false);
            }
            break;
        case kUncovers:
            m_state_seconds += seconds;
            if (m_state_seconds > kFadeSeconds) after_image_came();
            else fade_images(1.0f - m_state_seconds * 8.0f);
            break;
        case kIsHidden: m_gallery_part = kIsMade; break;
        case kIsMade:
            show_image();
            go_on_in_gallery(kUncovers);
            break;
        case kCovers:
            enable(true, m_top_fade);
            paint(m_top_fade.get(), {0, 0, 0, 0});
            m_state_seconds += seconds;
            if (m_state_seconds > kFadeSeconds) m_gallery_part = kIsHidden;
            fade_images(m_state_seconds > kFadeSeconds ? 1.0f : m_state_seconds * 8.0f);
            break;
        case kOpens: open_quarters(seconds); break;
        case kCompletes:
            if (m_state_seconds > 0) {
                m_state_seconds -= seconds;
            } else if (step_completion(seconds)) {
                const bool leads_on = m_image == kAll && file.m_quarters_seen[kAll] == kWhole && file.m_quarters_seen[kLast] == 0;
                m_gallery_part = leads_on ? kBecomesLast : kRests;
                if (leads_on) m_state_seconds = 2;
            }
            break;
        case kBecomesLast:
            if (m_state_seconds > 0) {
                m_state_seconds -= seconds;
                break;
            }
            make_gallery_busy(true, false);
            m_image = kLast;
            m_goes_to_image = false;
            go_on_in_gallery(kLastComes);
            break;
        case kLastComes:
            if (!step_last_image(seconds)) break;
            file.m_quarters_won[kLast] = kWhole;
            mark_as_seen(kWhole);
            m_state_seconds = 0;
            make_gallery_busy(false, false);
            go_to_state(kGallery, false, false);
            break;
    }
}

void CLowerScreenMenu::begin_completion() {
    play_menu_sound("gui/hud_unlockchozo02.wav");   // of 0x00755A6C
    m_completion.m_runs = true;
    m_completion.m_time = 0;
    enable(true, m_complete_images);
    CSprite* const sprites[3] = {m_picture_left.get(), m_picture_right.get(), m_picture_center.get()};
    for (int32_t i = 0; i < 3; ++i) {
        CSprite* const sprite = sprites[i];
        if (!sprite) continue;
        sprite->set_enabled(true);
        sprite->show();
        sprite->set_per_eye(true);
        sprite->set_shown_to(i);
        sprite->set_color({1, 1, 1, 0});
    }
    enable(true, m_unlock);
    enable(false, m_unlock_flare);
    m_completion.m_flare_size.begin(kFlareSizes);
    m_completion.m_flare_goes.begin(kFlareGoes);
    if (CSprite* const flare = m_unlock_flare.get()) flare->set_scale({kFlareSizes[1], kFlareSizes[2]});
    set_alpha(m_unlock_flare.get(), 1);
    m_completion.m_has_flashed = false;
    enable(false, m_top_fade);
    paint(m_top_fade.get(), {1, 1, 1, 1});
    m_completion.m_bars_open = true;
    for (size_t i = 0; i < m_bars_left.size(); ++i) {
        place(m_bars_left[i].get(), {0.5f, kBarsDown[i]});
        place(m_bars_right[i].get(), {0.2625f, kBarsDown[i]});
    }
}

// A flare grows and goes, bars open to both sides, and in a flash the image is there without its frames. Whether it is over.
bool CLowerScreenMenu::step_completion(float seconds) {
    ImageCompletion& now = m_completion;
    if (!now.m_runs) {
        begin_completion();
        return false;
    }
    const float before = now.m_time, twice = seconds * 2.0f;
    now.m_time = before + twice;
    // What begins on the way gets only what is over it.
    const auto since = [&](float begins) { return begins <= before ? twice : now.m_time - begins; };
    CSprite* const flare = m_unlock_flare.get();
    if (now.m_flare_size.m_runs && kFlareSizes[0] <= now.m_time) {
        enable(true, m_unlock_flare);
        if (flare) flare->set_scale(now.m_flare_size.step(flare->m_own.m_scale, since(kFlareSizes[0]), kFlareSizes, 8));
    }
    if (now.m_flare_goes.m_runs && kFlareGoes[0] <= now.m_time) {   // from here 0x004D0D60
        enable(true, m_unlock_flare);
        if (flare) set_alpha(flare, now.m_flare_goes.step(flare->m_own.m_color.a, since(kFlareGoes[0]), kFlareGoes, 4));
        if (!now.m_flare_goes.m_runs) enable(false, m_unlock_flare);
    }
    if (kFlashAt <= now.m_time) {
        enable(!now.m_has_flashed, m_top_fade);
        if (now.m_has_flashed)
            for (CSprite* const sprite : {m_picture_left.get(), m_picture_right.get(), m_picture_center.get()}) paint(sprite, {1, 1, 1, 1});
        now.m_has_flashed = true;
    }
    if (kBarsAt <= now.m_time && now.m_bars_open) {
        enable(true, m_unlock_bars);
        const float way = kBarsSpeed * seconds;
        const auto move = [](CSprite* bar, float by) {   // in 0x004DE244
            if (!bar) return;
            const Vector2 at = bar->m_own.place_of_edge(Edge::kOrigin, Edge::kOrigin);
            place(bar, {at.x + by, at.y});
        };
        for (size_t i = 0; i < m_bars_left.size(); ++i) move(m_bars_left[i].get(), -way), move(m_bars_right[i].get(), way);
        const CSprite* const first = m_bars_right[0].get();
        if (!first || first->m_own.place_of_edge(Edge::kOrigin, Edge::kOrigin).x > 1) {
            enable(false, m_unlock_bars);
            now.m_bars_open = false;
        }
    }
    if (now.m_time < 1) return false;
    paint(m_top_fade.get(), {0, 0, 0, 1});
    enable(false, m_top_fade, m_unlock);
    now.m_runs = false;
    return true;
}

void CLowerScreenMenu::begin_last_image() {
    m_last_image.m_runs = true;
    m_last_image.m_time = 0;
    m_last_image.m_red_and_black.begin(kRedAndBlack);
    enable(true, m_top_fade);
    paint(m_top_fade.get(), {1, 0, 0, 0});
    enable(true, m_transition_left, m_transition_right, m_transition_center);
    for (CSprite* const sprite : {m_transition_left.get(), m_transition_right.get(), m_transition_center.get()}) paint(sprite, {1, 1, 1, 0});
}

// It fills the screen at first, and draws back until all of it is seen: the screen shows more of its texture around the middle.
void CLowerScreenMenu::widen_last_image() {
    const float from = kRedAndBlack[3 * 3], to = kRedAndBlack[6 * 3];
    const float share = interpolate(1, 0.85f, (m_last_image.m_time - from) / (to - from));
    CSprite* const sprites[3] = {m_picture_left.get(), m_picture_right.get(), m_picture_center.get()};
    if (!sprites[0]) return;
    const SpriteFrame before = sprites[0]->m_frame;
    SpriteFrame now = before;
    now.width = m_last_image.m_picture_size.x * share;
    now.height = m_last_image.m_picture_size.y * share;
    now.u = 0.5f - now.width * (0.5f - before.u) / before.width;
    now.v = 0.5f - now.height * (0.5f - before.v) / before.height;
    for (CSprite* const sprite : sprites) {
        if (!sprite) continue;
        now.angle = sprite->m_frame.angle;
        sprite->m_frame = now;
        sprite->picture_changed(CSprite::kFrameChanged);
    }
}

// The tenth turns red, then all goes black, and out of the red comes the last one, to its own music, for twenty seconds in all.
bool CLowerScreenMenu::step_last_image(float seconds) {
    LastImage& now = m_last_image;
    if (!now.m_runs) {
        begin_last_image();
        return false;
    }
    now.m_time += seconds * kLastImageSpeed;
    if (now.m_time > 1) now.m_time = 1;
    const auto color_of = [](const CSprite* sprite) { return sprite ? sprite->m_own.m_color : Color{}; };
    Color black = color_of(m_top_fade.get()), red = color_of(m_transition_left.get());
    const int32_t before = now.m_red_and_black.m_point;
    const Vector2 seen = now.m_red_and_black.step({red.a, black.a}, seconds * kLastImageSpeed, kRedAndBlack, kRedAndBlackPoints);
    const int32_t point = now.m_red_and_black.m_point;
    red.a = seen.x;
    if (before < 1 && point >= 1) {
        end_menu_music(1.8f);
        play_menu_sound("gui/hud_unlockchozoall.wav");   // of 0x00755A70
    }
    if (before < 2 && point >= 2) {
        play_last_image_tune();
        show_image();                         // for this step the black stays as it was
    } else if (before < 4 && point >= 4) {
        show_image_number();
        black.r = black.a = 0;
    } else {
        black.a = seen.y;
    }
    paint(m_top_fade.get(), black);
    if (point >= 5) {
        enable(true, m_fade);
        paint(m_fade.get(), black);
    }
    if (point < 4)
        for (CSprite* const sprite : {m_transition_left.get(), m_transition_right.get(), m_transition_center.get()}) paint(sprite, red);
    if (point >= 3) widen_last_image();
    if (now.m_time < 1) return false;
    now.m_runs = false;
    paint(m_top_fade.get(), {0, 0, 0, 1});
    enable(false, m_top_gallery);
    for (CSprite* const sprite : {m_picture_left.get(), m_picture_right.get(), m_picture_center.get()}) {
        if (sprite) sprite->set_scale({1, 1});
        place(sprite, {0, 0});
    }
    return true;
}

}  // namespace msr::game
