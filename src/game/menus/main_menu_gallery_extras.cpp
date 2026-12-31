// What an amiibo opens in the main menu's gallery: the pictures of Metroid II, state 31, the concept art, 32, and the music, 33. docs/menus.md, "The gallery".
#include <cstdio>

#include "game/base/string.h"
#include "game/engine/game_object.h"
#include "game/menus/main_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/main_menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/menus/sprite_sheet.h"

namespace msr::game {

namespace {

constexpr int32_t kGallery = 26, kMetroid2 = 31, kConceptArt = 32, kMusic = 33;   // states
constexpr float kFadeSeconds = 0.125f, kTuneFades = 0.2f;

// What m_gallery_part counts through, the first of those of the areas' images.
enum GalleryPart : int32_t { kRests, kUncovers, kIsHidden, kIsMade, kCovers };

struct Extra {
    const char *title, *seen;                // of 0x00707AB8, 0x00707A74, 0x00707AF8 and of 0x00707BBC, 0x00707BB8, 0x00707BC0
    bool FileSummary::*is_seen;
    int32_t count;
};
constexpr Extra kExtras[] = {{"#GUI_METROID_II_ART_TITLE", "GalleryMetroidIISeen", &FileSummary::m_metroid_2_seen, 37},
                             {"#GUI_CONCEPT_ART_TITLE", "GalleryConceptArtSeen", &FileSummary::m_concept_art_seen, 35},
                             {"#GUI_MUSIC_TITLE", "GalleryMusicSeen", &FileSummary::m_music_seen, 21}};
const Extra& extra_of(int32_t state) { return kExtras[state - kMetroid2]; }

constexpr const char* kTracks[] = {"m_prologue99", "m_select99", "m_allarea_a99", "m_boss_alpha_mn", "m_met2_caverns1_99", "ravacaves2", "m_boss_gamma04",
                                   "m_boss_arachnus03", "m_met2_ancient_chozo_ruins_2_99", "m_area6_basic01", "m_boss_zeta06", "k_brinstra_0714", "m_area7_8_basic01",
                                   "m_boss_omega02", "m_boss_manic_miner_bot99", "m_allarea_b99", "m_area_tension02", "m_boss_queen02", "k_crateria99", "m_boss_ridley01",
                                   "k_matad_result"};   // @ 0x00797818

// The sheet, and the picture that is all of it. The original has their names in tables at 0x00796CD8 and 0x00796FBC, 0x007972A0 and 0x0079755C.
String sheet_name(int32_t state, int32_t image) {
    char name[48];
    std::snprintf(name, sizeof name, "gui/textures/%sgallery%03d.bctex", state == kMetroid2 ? "metroid" : "art", int(image));
    return String(name);
}
String picture_name(int32_t state, int32_t image) {
    char name[32];
    if (state == kMetroid2) std::snprintf(name, sizeof name, "metroidgallery%03d", int(image));
    else std::snprintf(name, sizeof name, "ConceptArtLeft%d", int(image) + 1);
    return String(name);
}

}  // namespace

// The original has each of the three written out. @ 0x004C779C, 0x004C1BC4, 0x004AC328
void CLowerScreenMenu::enter_extras() {
    const bool is_music = m_state == kMusic;
    if (is_music) show_gallery_world(false);  // the pictures leave it as it is
    const Extra& extra = extra_of(m_state);
    show_top_and_bottom(extra.title, false);
    enable(true, m_gallery, m_top_gallery);
    enable(false, m_incomplete_images);
    if (is_music) enable(true, m_top_text), enable(false, m_complete_images);
    m_gallery_part = kRests;
    m_image_count = extra.count;
    m_image_before = -1;
    m_image = 0;
    m_goes_to_image = false;
    if (is_music) choose_menu_music(true, false, false);
    show_extra();
    show_image_number();
    if (bool& is_seen = m_chosen_slot->m_file->*extra.is_seen; !is_seen) {
        is_seen = true;
        g_game->set_in_profile(extra.seen);
        g_game->save_profile();
    }
    if (!is_music) quiet_menu_surroundings(true);
    m_gallery_left.turn_off(true);
    m_gallery_right.turn_off(true);
    m_back.turn_off(true);
    g_menus->set_focus(m_composition.get(), false);
}

// @ 0x004C5374, 0x004BFEEC
void CLowerScreenMenu::leave_extra_pictures() {
    sprite_sheets().remove_sheet(sheet_name(m_state, m_image), true);
    enable(false, m_top_gallery);
    for (CSprite* const sprite : {m_picture_left.get(), m_picture_right.get(), m_picture_center.get()})
        if (sprite) sprite->set_picture(String("WhiteSquare"));   // of 0x00707CA4
    quiet_menu_surroundings(false);
    g_menus->set_focus(m_composition.get(), false);
}

// @ 0x004A9400
void CLowerScreenMenu::leave_music() {
    show_gallery_world(true);
    enable(false, m_top_gallery, m_top_text);
    g_menus->set_focus(m_composition.get(), false);
}

// @ 0x004D41B0, 0x004CF844, 0x004CEC7C
void CLowerScreenMenu::show_extra() {
    if (m_state == kMusic) {
        play_gallery_track(kTracks[m_image], kTuneFades);
        if (CLabel* const text = m_top_text.get()) text->set_text(String(("#GUI_AMIIBO_MUSIC_GALLERY_TRACK_" + std::to_string(m_image + 1)).c_str()));
        return;
    }
    if (m_image_before >= 0 && m_image_before < m_image_count) sprite_sheets().remove_sheet(sheet_name(m_state, m_image_before), true);
    enable(true, m_complete_images);
    const String sheet = sheet_name(m_state, m_image), name = picture_name(m_state, m_image);   // from here 0x004CA258
    NamedValues values;
    set_picture_box(values, {});
    sprite_sheets().add_sheet(sheet, 512, 256);
    sprite_sheets().add_item(sheet, name, values);
    CSprite* const sprite = m_picture_left.get();
    if (!sprite) return;
    sprite->set_enabled(true);
    sprite->set_picture(name);
    sprite->show();
    sprite->set_per_eye(false);
    enable(false, m_picture_right, m_picture_center);
}

// The pictures go through black, the music's name comes and goes. @ 0x004C93E8, 0x004C4EA0, 0x004AD18C
void CLowerScreenMenu::step_extras(float seconds) {
    m_gallery_left.step(seconds);
    m_gallery_right.step(seconds);
    m_back.step(seconds);
    const auto fade = [this](float way, bool comes) {
        const bool is_music = m_state == kMusic;
        set_alpha(is_music ? static_cast<CDisplayObject*>(m_top_text.get()) : m_top_fade.get(), comes == is_music ? way : 1.0f - way);
    };
    const auto go_on = [this] {
        go_on_in_gallery(kCovers);
        show_image_number();
    };
    switch (m_gallery_part) {
        case kRests:
            if (m_goes_to_image) go_on();
            break;
        case kUncovers: {
            m_state_seconds += seconds;
            if (!(m_state_seconds > kFadeSeconds)) {
                fade(m_state_seconds * 8.0f, true);
                break;
            }
            fade(1, true);
            const int32_t kept = m_kept_input;
            if (kept == kKeptRight || kept == kKeptLeft) {
                go_on();
            } else {
                m_gallery_part = kRests;
                m_goes_to_image = false;
                if (kept == kKeptBack) go_back_from_extras();
            }
            m_kept_input = kKeptNone;
            break;
        }
        case kIsHidden: m_gallery_part = kIsMade; break;
        case kIsMade:
            show_extra();
            go_on_in_gallery(kUncovers);
            break;
        case kCovers:
            m_state_seconds += seconds;
            if (m_state_seconds > kFadeSeconds) {
                fade(1, false);
                m_gallery_part = kIsHidden;
            } else {
                fade(m_state_seconds * 8.0f, false);
            }
            break;
    }
}

// The menu's own tune comes back after the music. @ 0x004CAFC4, 0x004C7640, 0x004AEC7C
void CLowerScreenMenu::go_back_from_extras() {
    if (m_gallery_part != kRests) {
        m_kept_input = kKeptBack;
        return;
    }
    m_back.press(false);
    play_menu_sound("gui/hud_back.wav");      // of 0x00755A38
    if (m_state == kMusic) {
        end_gallery_track(kTuneFades);
        choose_menu_music(false, false);
    }
    go_to_state(kGallery, false, false);
    m_kept_input = kKeptNone;
}

}  // namespace msr::game
