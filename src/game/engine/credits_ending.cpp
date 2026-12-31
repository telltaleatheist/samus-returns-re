// The end of the credits: Samus runs in, the time she took comes letter by letter, and a picture shows her as she earned it, which is kept for the gallery. docs/game-object.md, "CREDITS".
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/engine/fades.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/input/input_devices.h"
#include "game/menus/label.h"
#include "game/menus/menu_manager.h"
#include "game/menus/menu_parts.h"
#include "game/menus/sprite.h"
#include "game/menus/stage.h"
#include "game/script/arguments.h"
#include "game/sound/game_music.h"
#include "game/tunables/world_tunables.h"
#include "game/world/actor_actions.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/samus_model.h"

namespace msr::game {

namespace {

using crt::canonical;

constexpr int32_t kTextOrder = -24500;
constexpr const char kBody[] = "FullBody";                       // @ 0x00708354

const StringId& runs_in() { static const StringId its("creditsruninit"); return its; }   // @ 0x0075F9C8
const StringId& runs() { static const StringId its("creditsrun"); return its; }          // @ 0x0075F9CC
const StringId& runs_off() { static const StringId its("creditsrunend"); return its; }   // @ 0x0075F9D0

CLabel* make_label(const char* name, const char* text, const char* font, const Vector2& size, const Vector2& at, bool centered, const Vector3& color) {
    auto* const made = new CLabel;
    start_widget(*made, StringId(name), nullptr);
    made->set_enabled(true);
    if (text) made->set_text(String(text));
    made->set_stage(kStageUp);
    made->set_visible(false);
    made->set_autosize(false);
    made->set_align(1);
    made->set_font(String(font));
    made->set_size(size);
    made->set_position(at, Edge::kOrigin, Edge::kOrigin);
    made->set_centered(centered);
    made->set_color({color.x, color.y, color.z, 1});
    made->set_order(kTextOrder, false);
    g_menus->m_root->add(*made);
    return made;
}

void set_alpha(CLabel& label, float alpha) {
    Color its = label.m_own.m_color;
    its.a = alpha;
    label.set_color(its);
}

CAnimationComponent* actions_of(const CEntity& entity) { return dynamic_cast<CAnimationComponent*>(entity.way(Way::kAnimation)); }

// The camera that goes with an action, out of the file of its name. @ 0x00261B14
void play_camera(const StringId& name, const char* folder) {
    CCameraComponent* const part = game_camera(game_entities());
    if (!part) return;
    const std::string file = std::string("actors/characters/") + folder + "/cameras/" + name.c_str() + ".bccam";
    script::Properties options;
    for (const char* const no : {"ManuallyControlled", "ExitWantsToForceEntitiesInFOV"}) options.set(StringId(no), false);
    for (const char* const none : {"ExitInterpTime", "InitInterpTime"}) options.set(StringId(none), 0.0f);
    for (const char* const yes : {"RawChange", "ExitInterpStoringValues", "LoopAnim", "ReplaceCurrentCameraAnimation", "ResetInterpOnPossess"}) options.set(StringId(yes), true);
    options.set(StringId("AnimID"), std::string(name.c_str()));
    options.set(StringId("AnimationPath"), file);
    options.set(StringId("Duration"), -1.0f);
    options.set(StringId("IniFrame"), int32_t{0});
    part->play_file(options, StringId(file.c_str()));
}

}  // namespace

// In 0x00263B24
void CreditsMode::make_ending_widgets() {
    const CTunableCredits& settings = CTunableCredits::s_tunable;
    m_clear_time = make_label("CLEAR_TIME", "#GUI_ENDING_CLEAR_TIME", "digital_big", {0.6f, 0.6f}, {0, 0}, true, settings.title_color);
    m_time_text = make_label("TIME", nullptr, "digital_big", {0.6f, 0.8f}, {0, 0}, true, settings.subtitle_color);
    m_see_you = make_label("SEE_YOU_TIME", "#GUI_ENDING_NEXT_MISSION", "digital_hefty", {0.6f, 1}, {0, 0.5f}, false, settings.entry_color);
}

// The time she took and the mode decide which picture it is, unless one was asked for by its number. In 0x00263218
void CreditsMode::choose_picture() {
    m_picture_step = 0;
    m_scenes.m_alone = nullptr;
    m_goes_to_picture = false;
    if (m_time < 0) m_time = g_game->m_time_played;
    if (m_picture != kNoPicture) {
        m_shows_time = false;
        m_see_you->set_position({0, 0}, Edge::kOrigin, Edge::kOrigin);
        m_see_you->set_centered(true);
        m_see_you->set_size({m_see_you->m_own.m_size.x, 1});
        return take_picture_apart();
    }
    const auto floor = [](float x) { return std::floor(canonical(x)); };   // 0x001FE6B8
    const float hours = floor(m_time * 0x1.234568p-12f), in_hours = hours * 60;
    const float minutes = floor((m_time - in_hours * 60) * 0x1.111112p-6f);
    const float seconds = floor(m_time - minutes * 60 - in_hours * 60);
    char text[64];
    std::snprintf(text, sizeof text, "%.0f:%02.0f:%02.0f", double(hours), double(minutes), double(seconds));
    m_time_text->set_text(String(text));

    const CTunableCredits& settings = CTunableCredits::s_tunable;
    m_as_hard = g_game->m_hard || m_hard_asked;
    m_as_fusion = g_game->m_fusion || m_fusion_asked;
    m_as_zero = settings.zero_suit_time >= m_time;
    m_without_helmet = settings.no_shield_suit_time >= m_time;
    m_picture = picture_number();

    static const StringId kUnlocked("SuitsUnlocked");
    const uint32_t kSettings = StringId("SETTINGS").hash();      // @ 0x00708CF4
    uint32_t unlocked = 0;
    g_game->m_profile_board.get_bits(kSettings, kUnlocked, &unlocked);
    if (const uint32_t bit = m_picture & 0xFF; bit < 32) unlocked |= 1u << bit;   // none in both modes at once, which no game is
    g_game->m_profile_board.set_bits(kSettings, kUnlocked, unlocked);
    m_shows_time = true;
}

// Three for each mode: in her suit, without the helmet, in the Zero Suit. @ 0x005A4018
uint16_t CreditsMode::picture_number() const {
    if (m_as_hard && m_as_fusion) return kNoPicture;
    return static_cast<uint16_t>((m_as_hard ? 3 : m_as_fusion ? 6 : 0) + (m_as_zero ? 2 : m_without_helmet ? 1 : 0));
}

// @ 0x00262C88
void CreditsMode::take_picture_apart() {
    if (m_picture >= 9) return;
    m_as_hard = m_picture / 3 == 1, m_as_fusion = m_picture / 3 == 2;
    m_without_helmet = m_picture % 3 == 1, m_as_zero = m_picture % 3 == 2;
}

// Samus as she earned it, in place of the one who ran. @ 0x00260AC4
void CreditsMode::show_reward() {
    static const StringId kTree("system/animtrees/base.bmsat"), kHelmet("C01_BodyHelmet_Ch"), kHead("C01_Head_Ch");
    const StringId name((std::string("reward") + (m_as_fusion ? "fusion" : m_as_hard ? "hard" : "normal") + (m_as_zero ? "03" : m_without_helmet ? "02" : "01")).c_str());
    if (m_scenes.m_alone) m_scenes.m_alone->show(false);
    CEntity* const samus = m_scenes.m_alone = m_scenes.made(StringId(m_as_zero ? kZeroSamus : kRewardSamus));
    if (!samus) return;                              // FIX (A): the original writes through null
    samus->show(true);
    if (auto* const looks = dynamic_cast<CMultiModelUpdaterComponent*>(samus->way(Way::kModelUpdater))) {
        if (m_as_zero) {
            looks->use_model(m_as_hard ? "JustinBailey" : m_as_fusion ? "Fusion" : "Zero");
        } else {
            looks->use_model(m_as_hard ? "Justin" : m_as_fusion ? "Fusion" : "Gravity");
            looks->show_part(m_without_helmet ? kHelmet : kHead, false);
            looks->show_part(m_without_helmet ? kHead : kHelmet, true);
        }
    }
    if (CAnimationComponent* const plays = actions_of(*samus)) {
        plays->use_tree(kTree);
        plays->play(StringId((std::string(name.c_str()) + "init").c_str()), 0, 1);
    }
    play_camera(name, "samusrewards");
}

// Left out: that the byte at 0x0075F9B1 keeps it from the picture, which nothing was seen to set. @ 0x0025EA80
void CreditsMode::step_picture(float delta) {
    if (!m_shows_picture) return;
    const ScreenFade& fade = g_game->m_first_fade;
    const CTunableCredits& settings = CTunableCredits::s_tunable;
    const int32_t last = m_scenes.count() - 1;
    if (m_goes_to_picture) {
        if (!fade.m_is_out || fade.m_fade_in_waits || fade.m_rectangle->m_is_fading) return;
        if (m_scene != last) m_scenes.put_up(m_scene = last);
        constexpr float kNone[3] = {0, 0, 0};
        g_game->m_first_fade.fade_in(0.015f, settings.diorama_fade_in_time, 0.25f, kNone);
        m_goes_to_picture = false;
        m_names_are_over = true;
        return m_cover->set_color({0, 0, 0, 0});
    }
    if (m_scene != last || m_cover_goes || !m_names_are_over || fade.m_rectangle->m_is_fading) return;
    if (!m_scenes.m_alone && !m_scenes.m_shown.empty()) m_scenes.m_alone = m_scenes.m_shown[0];
    CEntity* const samus = m_scenes.m_alone;
    if (!samus) return;                              // FIX (A): here and below the original reads through null
    samus->step(game_entities(), delta);
    CAnimationComponent* const plays = actions_of(*samus);
    const Action* const action = plays ? plays->action_in(kBody) : nullptr;
    if (!action) return;
    const StringId name = action->name;
    // FIX (A): the original wants more than its end, which our even steps never reach in an action of whole steps that repeats. docs/fixes.md
    const bool is_over = plays->seconds_in(kBody) + delta >= action->seconds;
    const auto goes_on_to = [plays](const StringId& next, float seconds) {
        plays->play(next, seconds, 1);
        play_camera(next, "samuscredits");
    };

    switch (m_picture_step) {
        case 0:
            play_music("k_matad_result", sound::kNormal, 0);
            goes_on_to(runs_in(), -1);
            ++m_picture_step;
            m_picture_seconds = 0;
            m_letters = 0;
            m_clear_time->show_now(true);
            m_clear_time->set_glyphs_shown(0);
            m_clear_time->set_visible(m_shows_time);
            break;
        case 1: {
            if (name == runs_in()) {
                if (is_over) goes_on_to(runs(), 0);
                break;
            }
            if (name != runs()) break;
            m_picture_seconds += delta;
            const bool all = m_clear_time->m_glyphs < m_letters;
            if (!all && settings.time_between_letters < m_picture_seconds) {
                m_picture_seconds = 0;
                m_clear_time->set_glyphs_shown(++m_letters);
            }
            if (!is_over || !all || !(m_picture_seconds > settings.time_to_fade)) break;
            m_time_text->set_visible(true);
            set_alpha(*m_time_text, 0);
            m_time_text->show_now(true);
            m_time_text->set_visible(m_shows_picture);
            goes_on_to(runs_off(), 0);
            m_picture_seconds = 0;
            ++m_picture_step;
            break;
        }
        case 2: {
            m_picture_seconds += delta;
            // The larger of the two, so it is there at once: docs/discoveries.md
            const float part = m_picture_seconds / settings.fade_time;
            set_alpha(*m_time_text, part > 1 ? part : 1);
            if (!is_over || !(m_picture_seconds > settings.fade_time) || !(m_picture_seconds > settings.wait_time_to_fall)) break;
            show_reward();
            ++m_picture_step;
            break;
        }
        case 3: {
            if (!is_over) break;
            std::string next = name.c_str();
            if (const size_t at = next.find("init"); at != std::string::npos) next.replace(at, 4, "loop");
            plays->play(StringId(next.c_str()), 0, 1);
            ++m_picture_step;
            m_picture_seconds = 0;
            break;
        }
        case 4:
            m_picture_seconds += delta;
            if (!(m_picture_seconds > settings.time_to_press_start_to_skip)) break;
            m_see_you->set_visible(true);
            m_see_you->set_color({1, 1, 1, 0});
            m_picture_seconds = 0;
            ++m_picture_step;
            break;
        case 5: {
            const float alpha = m_see_you->m_own.m_color.a + delta * 0.5f;
            set_alpha(*m_see_you, alpha > 1 ? alpha : 1);        // as above
            if (g_input_devices && g_input_devices->m_pad.was_pressed(kInputAny)) {
                m_shows_picture = false;
                end();
            }
            break;
        }
        default: break;
    }
}

}  // namespace msr::game
