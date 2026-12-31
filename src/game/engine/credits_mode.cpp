// The mode CREDITS: the names of those who made the game, from below to above, white on black. docs/game-object.md, "CREDITS".
// The small scenes behind them: credits_scenes.cpp. Samus at their end: credits_ending.cpp.
#include <string>

#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/camera/metroid_camera.h"
#include "game/engine/fades.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/flat_items.h"
#include "game/menus/label.h"
#include "game/menus/main_menu.h"
#include "game/menus/menu_manager.h"
#include "game/menus/menu_parts.h"
#include "game/menus/stage.h"
#include "game/menus/widget_requests.h"
#include "game/script/script_host.h"
#include "game/sound/game_music.h"
#include "game/text/texts.h"
#include "game/tunables/world_tunables.h"
#include "game/world/level_loading_steps.h"

namespace msr::game {

namespace {

constexpr Color kBlack{0, 0, 0, 1}, kSurelyBlack{0, 0, 0, 2};
constexpr Color kGround{0.34f, 0.57f, 0.84f, 1};     // @ 0x00795E04
constexpr Color kLogo{0, 0.5f, 0.66f, 1};            // @ 0x00795DF4
constexpr float kPixel = 1.0f / 240;                // of the upper screen's 240
constexpr Vector2 kShadow{0, 1.0f / 120};           // @ 0x0075FA04
constexpr int32_t kTextOrder = -24500;
constexpr uint32_t kMusicImportance = sound::kNormal;

using Line = CreditsMode::Line;
using text::Texts;

// Whether something of it can still be seen above the upper edge. @ 0x003300E0
bool is_seen(const Line& line) {
    if (!line.m_text) return false;
    const Placement& own = line.m_text->m_own;
    return -(own.m_size.y * own.m_scale.y) < own.place_of_edge(Edge::kOrigin, Edge::kOrigin).y;
}

float height_of(const Line& line) { return line.m_text->m_own.m_size.y; }
// What is left free above a name, and what the one before it leaves free below itself.
float room_above(const Texts::CreditsLine& its) { return its.title ? 37.0f / 240 : its.subtitle ? 16.0f / 120 : 1.0f / 30; }
float room_below(const Line* line) { return !line ? 0 : line->m_title ? 16.0f / 120 : line->m_subtitle ? 1.0f / 30 : 0; }

void show(const Line& line, bool shown) {
    if (line.m_text) line.m_text->set_visible(shown);
    if (line.m_shadow) line.m_shadow->set_visible(shown);
}

// @ 0x0025E95C
void color(const Line& line) {
    if (!line.m_text) return;
    const CTunableCredits& settings = CTunableCredits::s_tunable;
    const Vector3& its = line.m_title ? settings.title_color : line.m_subtitle ? settings.subtitle_color : settings.entry_color;
    line.m_text->set_color({its.x, its.y, its.z, 1});
    line.m_shadow->set_color(kBlack);
}

// The two companies are named as the language has it, each in a line of its own, in the middle as the line with the copyright is. Theirs at 0x006F1A28 and 0x006F1A7C.
constexpr const char16_t *kCompanies = u"Nintendo and Mercury Steam Entertainment", *kCompaniesInFrench = u"Nintendo et Mercury Steam Entertainment";

// Puts one of the names into a line whose upper edge is at `down`. @ 0x001D03C4
void fill(Line& line, const Texts::CreditsLine& its, float down, float stop) {
    line.m_after_end = its.after_end, line.m_stop = stop, line.m_title = its.title, line.m_subtitle = its.subtitle;
    if (!line.m_text) return;
    CLabel &text = *line.m_text, &shadow = *line.m_shadow;
    const auto has = [&its](const char16_t* what) { return its.text.find(what) != std::u16string::npos; };
    const bool in_middle = has(kCompanies) || has(kCompaniesInFrench) || has(u"\u00A9");
    const std::u16string shown = its.after_end ? std::u16string() : its.text;
    const String font(its.title ? "digital_big" : "digital_hefty");
    text.set_font(font), shadow.set_font(font);
    text.set_position({its.title || its.subtitle ? 0.05f : 0.1f, down}, Edge::kNear, Edge::kOrigin);
    text.set_align(0);
    text.set_text(shown);
    text.set_visible(!its.after_end);
    if (in_middle) {
        // The original shows it instead of the other when the language is "eu_french" (0x005AC0AC), which this version calls "us_french".
        if (has(kCompaniesInFrench)) text.set_visible(false);
        text.set_position({0, down}, Edge::kMiddle, Edge::kOrigin);
        text.set_size({1, text.m_own.m_size.y});
        text.set_align(1);
    }
    const Vector2 corner = text.m_own.place_of_edge(Edge::kNear, Edge::kOrigin);
    shadow.set_position({corner.x + kShadow.x, corner.y + kShadow.y}, Edge::kNear, Edge::kOrigin);
    shadow.set_align(0);
    shadow.set_size(text.m_own.m_size);
    shadow.set_text(shown);
    shadow.set_visible(text.m_own.m_visible);
    if (in_middle) shadow.set_align(1);
    text.set_autosize(true);
    text.step(0);
}

void put_at(const Line& line, const Vector2& corner) {
    line.m_text->set_position(corner, Edge::kOrigin, Edge::kOrigin);
    if (!line.m_shadow) return;
    const Vector2 now = line.m_text->m_own.place_of_edge(Edge::kOrigin, Edge::kOrigin);
    line.m_shadow->set_position({now.x + kShadow.x, now.y + kShadow.y}, Edge::kOrigin, Edge::kOrigin);
}

CLabel* make_text(const std::string& name, int32_t order) {
    auto* const made = new CLabel;
    start_widget(*made, StringId(name.c_str()), nullptr);
    g_menus->m_root->add(*made);
    made->set_stage(kStageUp);
    made->set_position({0, -1}, Edge::kOrigin, Edge::kOrigin);
    made->set_order(order, false);
    return made;
}

CSprite* make_lower_picture(const char* name, const char* picture, const Vector2& at, const Vector2& size, const Color& its) {
    CSprite* const made = make_sprite(StringId(name), String(picture));
    if (!made) return nullptr;                       // FIX (A): the original sets a picture that no sheet has through null
    made->set_stage(kStageDown);
    made->set_position(at, Edge::kOrigin, Edge::kOrigin);
    made->set_autosize(false);
    made->set_size(size);
    made->set_enabled(true);
    made->set_focusable(false);
    made->set_focus_number(-1);
    made->set_color(its);
    made->set_second_color(false);
    g_menus->m_root->add(*made);
    return made;
}

template <class T>
void drop(T*& widget) {
    if (widget) delete_widget(*widget);
    widget = nullptr;
}

const Texts::CreditsLine* name_at(size_t number) {
    const auto& all = text::g_texts->credits();
    return number < all.size() ? &all[number] : nullptr;
}

void go_dark() {
    constexpr float kNone[3] = {0, 0, 0};
    g_game->m_first_fade.fade_out(1.5f, 0.25f, kNone, true);
}

}  // namespace

void CreditsMode::v44() { mount_suits_for_credits(); }

void CreditsMode::make_widgets() {
    m_seconds_left = -1;
    m_is_over = m_has_music = false;
    m_seconds = 0;
    m_end_was_told = false;
    auto* const cover = new CSprite;
    start_widget(*cover, StringId("BACKGROUND"), nullptr);
    m_cover = cover;
    cover->set_picture(String("WhiteSquare"));
    cover->set_stage(kStageUp);
    cover->set_autosize(false);
    cover->set_color(kBlack);
    cover->m_beside = Beside::kItself;
    g_menus->m_root->add(*cover);
    for (size_t i = 0; i < kLines; ++i) {
        const std::string number = std::to_string(i);
        m_lines[i] = Line();
        m_lines[i].m_shadow = make_text("Header_Outline_" + number, kTextOrder + 1);
        m_lines[i].m_text = make_text("Header_" + number, kTextOrder);
    }
    m_next = 0;
    m_last = nullptr;
    float down = 1;
    for (Line& line : m_lines) {                     // each is out of the picture, as none has been put into it
        const Texts::CreditsLine* const its = name_at(m_next);
        if (!its || down >= 2) break;
        if (m_last) down = (height_of(*m_last) + down) + (room_above(*its) + room_below(m_last));
        fill(line, *its, down, -1);
        color(line);
        ++m_next;
        m_last = &line;
    }
    make_ending_widgets();
    g_menus->bring_up_to_date(false);
}

void CreditsMode::make_lower_screen() {
    m_background = make_lower_picture("Background_Lower", "Background", {0, 0}, {1, 1}, kGround);
    m_logo = make_lower_picture("Logo_Lower", "Circle_Logo", {0.2375f, 0.15f}, {0.52498f, 0.69994f}, kLogo);
    if (m_logo) m_logo->set_blending(CSprite::Blending::kAdditive);
    auto* const skip = new CLabel;
    start_widget(*skip, StringId("PressStartToSkip"), nullptr);
    m_skip_text = ObjectRef(skip);
    skip->set_stage(kStageDown);
    skip->set_position({0.0625f, 0.375f}, Edge::kOrigin, Edge::kOrigin);
    skip->set_autosize(false);
    skip->set_size({0.875f, 0.25f});
    skip->set_enabled(false);
    skip->set_focusable(false);
    skip->set_focus_number(-1);
    skip->set_color({0.8f, 0.9f, 1, 0});
    skip->set_font(String("digital_big"));
    skip->set_text(String("#GUI_PRESS_START_TO_SKIP"));
    skip->set_align(1);
    skip->set_centered(true);
    g_menus->m_root->add(*skip);
}

void CreditsMode::drop_widgets() {
    for (Line& line : m_lines) {
        drop(line.m_text), drop(line.m_shadow);
        line = Line();
    }
    m_last = nullptr;
    drop(m_cover), drop(m_background), drop(m_logo);
    drop(m_clear_time), drop(m_time_text), drop(m_see_you);
    if (auto* const skip = static_cast<CDisplayObject*>(m_skip_text.get())) delete_widget(*skip);
    m_skip_text = ObjectRef();
}

// The next name takes the first line that is out of the picture, and its place below the lowest. After the last name the last line itself goes.
void CreditsMode::put_next_line() {
    const Texts::CreditsLine* const its = name_at(m_next);
    if (!its) {
        if (m_last) show(*m_last, false);
        return;
    }
    for (Line& line : m_lines) {
        if (is_seen(line)) continue;
        if (!m_last) return;
        m_last->m_text->step(0);
        const float height = height_of(*m_last);
        const float down = m_last->m_text->m_own.place_of_edge(Edge::kOrigin, Edge::kOrigin).y + height + (room_above(*its) + room_below(m_last));
        const float stop = its->after_end && m_last->m_stop != -1.0f ? m_last->m_stop + 1.0f / 30 + height : -1.0f;
        fill(line, *its, down, stop);
        color(line);
        ++m_next;
        m_last = &line;
        return;
    }
}

// A pixel up in every step of the game, however long it took.
void CreditsMode::step_lines() {
    bool one_is_free = false;
    const auto ends = [this] { return !m_end_was_told && m_seconds_left == -1; };
    const auto names_end = [this] {
        m_names_are_over = true;
        if (m_shows_picture) return;
        m_end_was_told = true;
        end();
    };
    for (Line& line : m_lines) {
        if (m_names_are_over) {
            show(line, false);
        } else if (is_seen(line)) {
            const Vector2 corner = line.m_text->m_own.place_of_edge(Edge::kOrigin, Edge::kOrigin);
            put_at(line, {corner.x, corner.y - kPixel});
            const Vector2 now = line.m_text->m_own.place_of_edge(Edge::kOrigin, Edge::kOrigin);
            if (line.m_stop != -1.0f && now.y < line.m_stop) {
                put_at(line, {now.x, -1});
                if (ends()) names_end();
            }
            line.m_text->step(0);
            if (line.m_shadow) line.m_shadow->step(0);
            if (is_seen(line) || m_seconds_left != -1) continue;
            show(line, false);
            one_is_free = true;
        } else if (line.m_after_end) {
            if (ends()) names_end();
        } else if (m_seconds_left == -1) {
            show(line, false);
            one_is_free = true;
        }
    }
    if (one_is_free) put_next_line();
}

void CreditsMode::end() {
    if (m_seconds_left >= 0 || m_is_over || m_shows_picture) return;
    m_seconds_left = mDD ? 2 : 0.5f;
    if (!mDD) return stop_music(sound::kAllMusic, sound::kThenNext, 0.5f);
    stop_music(sound::kAllMusic, sound::kStopClears | sound::kNorWaiting, 1.5f);
    go_dark();
}

void CreditsMode::go_on() {
    if (!mDD) {
        if (auto* const title = static_cast<MainMenuMode*>(g_game->find_mode(String("MAINMENU")))) title->credits_are_over();
        return;
    }
    if (m_is_over) return;
    m_is_over = true;
    if (m_level_before.empty() || m_scenario_before.empty()) return g_game->ask_for_mode(String("MAINMENU"));
    g_game->ask_for_scenario(String(m_level_before.c_str()), String(m_scenario_before.c_str()), String(""), StringId(), 1, String(""), String(""));
    g_game->ask_for_mode(String("INGAME"));
}

void CreditsMode::on_start() {
    if (!mDD || !m_can_be_skipped || !(m_seconds > 3)) return;
    const bool is_last = m_scene == m_scenes.count() - 1;
    if (m_shows_picture && is_last) return;
    const bool goes_on = m_seconds_left < 0 && !m_is_over;
    if (m_skip_seconds > 0) {
        if (!m_shows_picture) {
            end();
        } else if (!m_goes_to_picture && !m_picture_step) {      // the names are passed over, not the picture
            m_goes_to_picture = true;
            go_dark();
            stop_music(sound::kAllMusic, sound::kStopClears, 1.5f);
        }
        m_skip_seconds = 0;
        if (m_seconds_left < 0 && !m_is_over) m_shows_skip = false;
    } else {
        m_skip_seconds = 2;
        if (goes_on && !m_goes_to_picture) m_shows_skip = true;
    }
}

void CreditsMode::step_skip_text(float delta) {
    auto* const text = static_cast<CDisplayObject*>(m_skip_text.get());
    if (!text) return;
    if (m_shows_skip) {
        if (!text->m_own.m_enabled) text->set_enabled(true);
        Color its = text->m_own.m_color;
        if (its.a >= 1) return;
        its.a += delta * 2;
        text->set_color(its);
    } else if (text->m_own.m_enabled) {
        Color its = text->m_own.m_color;
        if (its.a < 0) text->set_enabled(false), its.a = 0;
        its.a -= delta * 2;
        text->set_color(its);
    }
}

// One scene after the other: the cover goes, the scene is there for its seconds, the cover comes. After the last it stays, and the names go by on black.
void CreditsMode::step_scenes(float delta) {
    constexpr float kMost = 1.1f;                    // of the cover's alpha while it goes and comes
    if (m_scene < 0) {
        constexpr float kNone[3] = {0, 0, 0};
        g_game->m_first_fade.fade_in(0.1f, 1, 0.25f, kNone);
        script::call("CurrentScenario.OnCreditsEnter");
        m_scenes.begin();
        make_lower_screen();
        m_scene = 0;
        m_cover_comes = false, m_cover_goes = true;
        m_cover_seconds = m_first_wait = 0;
        m_cover->set_color(kSurelyBlack);
        m_scenes.put_up(m_scene);
    }
    if (m_scene >= m_scenes.count()) return;
    const CTunableCredits& settings = CTunableCredits::s_tunable;
    if (m_scene == 0 && (m_first_wait += delta) < settings.first_diorama_delay) return;
    const bool is_picture = m_shows_picture && m_scene == m_scenes.count() - 1;
    if (is_picture) {                                // it waits for the names' end, and stays
        if (!m_cover_goes || !m_names_are_over) return;
    } else if (!m_cover_comes && !m_cover_goes) {
        m_scene_seconds += delta;
        if (m_scene_seconds < m_scenes.seconds_of(m_scene)) return;
        m_scene_seconds = m_cover_seconds = 0;
        m_cover_comes = true;
        return;
    }
    const bool comes = m_cover_comes && !is_picture;
    const float whole = comes ? settings.diorama_fade_out_time : settings.diorama_fade_in_time;
    const float from = comes ? 0 : is_picture ? 1 : kMost, to = comes ? kMost : 0;
    m_cover_seconds += delta;
    if (m_cover_seconds < whole) {
        const float part = m_cover_seconds / whole;
        return m_cover->set_color({0, 0, 0, part >= 1 ? to : part < 0 ? from : (1.0f - part) * from + to * part});
    }
    m_cover->set_color(comes ? kSurelyBlack : Color{0, 0, 0, 0});
    m_cover->show();
    m_cover->step(delta);
    m_cover_seconds = 0;
    m_cover_goes = comes;
    if (comes) m_scenes.put_up(++m_scene), m_cover_comes = false;
}

void CreditsMode::step(float delta) {
    if (scenario_is_loading()) return;
    if (!m_has_stepped) {
        m_has_stepped = true;
        if (CCameraComponent* const camera = game_camera(game_entities())) camera->take_away(CMetroidCameraCtrl::s_class);   // 0x00262964
    }
    m_seconds += delta;
    if (m_skip_seconds >= 0) {
        m_skip_seconds -= delta;
        if (m_skip_seconds < 0) m_skip_seconds = -1, m_shows_skip = false;
    }
    step_skip_text(delta);
    if (m_seconds_left > 0) {
        m_seconds_left -= delta;
        if (m_seconds_left <= 0) go_on();
    }
    if (mDD) {
        step_lines();
        step_scenes(delta);
        step_picture(delta);
    } else if (!m_cover_comes) {
        step_lines();
    }
    if (!mDD && m_cover_comes) {                     // over the main menu, before the names begin
        m_cover_seconds += delta;
        const float whole = CTunableCredits::s_tunable.diorama_fade_out_time;
        if (m_cover_seconds < whole) {
            const float part = m_cover_seconds / whole;
            m_cover->set_color({0, 0, 0, part >= 1 ? 1 : part < 0 ? 0 : part});
        } else {
            m_cover->set_color(kSurelyBlack);
            m_cover_seconds = 0;
            m_cover_comes = false;
        }
    }
    script::make_delayed_calls(delta, is_paused());
    if (!m_has_music && m_seconds > 0.25f) {
        m_has_music = true;
        play_music("credits", kMusicImportance, 0);
    }
    if (!mDD) return;
    if (!m_picture_step) return m_scenes.step(m_scene, delta, !m_shows_picture || m_scene != m_scenes.count() - 1);
    if (CCameraComponent* const camera = game_camera(game_entities())) camera->step(delta);
}

void CreditsMode::enter(const String& previous) {
    GameMode::enter(previous);
    text::g_texts->load("system/localization/mse_english.txt", true);
    m_names_are_over = m_shows_skip = false;
    m_cover = m_background = m_logo = nullptr;
    m_hears_stick = false, m_hears_back = true;
    m_skip_seconds = -1;
    m_scene = -1;
    m_scene_seconds = -1;                            // so the first scene is there for a second more
    m_cover_comes = m_has_stepped = false;
    make_widgets();
    choose_picture();
    if (!mDD) {                                      // the cover is black from the start, so nothing of it comes
        m_cover_comes = false, m_cover_goes = true;
        m_cover_seconds = 0;
        return;
    }
    stop_music(sound::kAllMusic, sound::kStopClears | sound::kNorWaiting, 0.3f);
    drop_all_players();
    // The title's goes with its mode in the original, in ours only as the next one is loaded.
    const bool has_level = level_is_there() && !(previous == "MAINMENU");
    m_level_before = has_level ? g_game->m_level : StringId();
    m_scenario_before = has_level ? g_game->m_scenario : StringId();
    // Left out: that nothing of the level is drawn until the first step (0x005916C8). No level of ours takes a step to load.
    g_game->ask_for_scenario(String("c50_gui"), String("s020_credits"), String(""), StringId(), 1, String(""), String(""));
}

void CreditsMode::leave(const String&) {
    m_time = -1;
    m_hard_asked = m_fusion_asked = false;
    m_picture = kNoPicture;
    drop_widgets();
    m_scenes.hide();
    if (!mDD) return;
    m_scenes.drop_actors();
    add_and_delete_entities();
    sweep_packs();
    script::call("CurrentScenario.OnCreditsExit");
    m_scenes.m_scenes.clear();
}

}  // namespace msr::game
