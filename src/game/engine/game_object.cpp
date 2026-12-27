#include "game/engine/game_object.h"

#include <bit>
#include <cmath>
#include <utility>

#include "crt/arm_float.h"
#include "game/camera/camera_presets.h"
#include "game/engine/frame_steps.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_steps.h"
#include "game/input/input_devices.h"
#include "game/input/input_queue.h"
#include "game/script/script_host.h"
#include "game/world/level_loading.h"
#include "game/script/slow_motion_end.h"

namespace msr::game {

using crt::canonical;

GameObject* g_game = nullptr;
std::vector<GameMode*> GameObject::s_modes;
std::vector<std::pair<StringId, StringId>> GameObject::s_blackboard_sections;

namespace {

constexpr float kNearly = 0x1.0624dep-10f;   // 0.001, at 0x0010CA68
constexpr uint32_t kGameInputs = 0x00B010FF;

int32_t bits(float x) { return std::bit_cast<int32_t>(x); }

}  // namespace

GameObject::GameObject() {
    m_input.m_inputs = kGameInputs;
    m_input.m_hears_when_paused = true;
    m_input.m_deaf_steps = 1;
}

GameObject::~GameObject() {
    close_menus();
    drop_entities();
    drop_effects();
    drop_camera_presets();
    for (GameMode* mode : s_modes)
        delete mode;
    s_modes.clear();
    s_blackboard_sections.clear();
    delete m_slow_end_values;
    delete m_transition_fade;
}

// A scenario given twice is there twice.
void GameObject::add_blackboard_section(const StringId& scenario, const StringId& section) {
    s_blackboard_sections.emplace_back(scenario, section);
}

StringId GameObject::blackboard_section_of(const StringId& scenario) {
    for (const auto& [name, section] : s_blackboard_sections)
        if (name == scenario) return section;
    return scenario;
}

void GameObject::add_mode(GameMode* mode) { s_modes.push_back(mode); }

// The classes (0x0011E3E0) and the balance file (0x00133C60), which the original reads here after the language's texts, are
// read by the program before, because it stops when they can't be.
void GameObject::start() {
    read_language_texts();
    read_item_drops();
    load_item_drop_models();
    m_speed_easing.start(m_speed, m_speed, 0.0f, StringId());
    const float black[3] = {};
    m_first_fade.fade_out(0.0f, 0.25f, black, true);
    m_transition_fade = new TransitionFade;

    const auto add = [this](GameMode* mode) {
        add_mode(mode);
        mode->set_up();
    };
    add(new IngameMode);
    add(new MainMenuMode);
    add(new IngameMenuMode);
    add(new MapMenuMode);
    add(new CutsceneMode);
    add(new CreditsMode);
    add_mode(new IntroLogosMode);   // these two without their set-up, as in the original
    add_mode(new RecoveryMode);
    add(new LoadingMode);

    script::load_start_up_scripts(*script::g_script_host);
    g_input_queue->listen(&m_input);
    give_renderer_its_callbacks();
}

void GameObject::end() {
    end_cutscenes();
    g_input_queue->stop_listening(&m_input, true);
    end_item_drops();
}

GameMode* GameObject::find_mode(const String& name) const {
    for (GameMode* mode : s_modes)
        if (mode->m_name == name.c_str())
            return mode;
    return nullptr;
}

void GameObject::ask_for_mode(const String& name) {
    m_mode_asked_for = name;
    m_mode_is_asked_for = true;
    m_unload = 0;
    m_unload_packs = 2;
}

void GameObject::take_back_mode_request() {
    if (!m_mode_is_asked_for)
        return;
    m_mode_is_asked_for = false;
    m_mode_asked_for.set("");
    m_unload = 0;
    m_unload_packs = 2;
}

void GameObject::change_mode() {
    if (!m_mode_is_asked_for)
        return;
    const String next = m_mode_asked_for;
    GameMode* const mode = find_mode(next);
    if (mode) {
        if (m_mode) {
            m_previous_mode = m_mode->m_name;
            m_mode->leave(next);
        }
        tell_player_mode_changed(m_previous_mode, next);
    }
    m_mode_is_asked_for = false;
    m_mode_asked_for.set("");
    if (!mode)
        return;
    m_mode = mode;
    mode->enter(m_previous_mode);
    script::call("guicallbacks.OnGameModeChanged", {m_previous_mode.c_str(), m_mode->m_name.c_str()});
}

void GameObject::set_free_camera_stops_time(bool stops) {
    m_free_camera_stops_time = stops;
    if (m_mode && m_mode->is_paused() != stops)
        m_mode->toggle_pause();
}

void GameObject::ease_speed(float speed, float seconds) {
    m_speed_easing.start(m_speed, speed, seconds, StringId());
    if (seconds == 0.0f)
        m_speed = speed;
    end_slow_motion();
}

void GameObject::set_speed_for(float speed, float seconds) {
    m_speed_easing.start(m_speed, speed, 0.0f, StringId());
    m_speed = speed;
    if (seconds > 0.0f)
        m_slow_seconds_left = seconds;
    else
        end_slow_motion();
}

void GameObject::ease_speed_for(float speed, float seconds, const StringId& curve) {
    m_speed_easing.start(m_speed, speed, seconds, curve);
    end_slow_motion();
    m_slow_seconds_left = seconds;
}

void GameObject::call_at_slow_motion_end(const char* function, const char* kinds, script::SlowMotionValues* values) {
    m_slow_end_function.set(function);
    m_slow_end_kinds.set(kinds);
    delete std::exchange(m_slow_end_values, values);
}

void GameObject::end_slow_motion() {
    m_slow_seconds_left = 0.0f;
    if (!*m_slow_end_function.c_str())
        return;
    const String function = m_slow_end_function;   // the function may ask for slow motion, and for one at its end
    m_slow_end_function.set("");
    const String kinds = m_slow_end_kinds;
    m_slow_end_kinds.set("");
    const script::SlowMotionValues* const values = std::exchange(m_slow_end_values, nullptr);
    script::call_slow_motion_end(function, kinds, values);
    delete values;
}

void GameObject::keep_speed() {
    m_kept_speed = m_speed;
    tell_renderer_speed_is_kept();
    m_speed = 1.0f;
}

void GameObject::give_back_speed() { m_speed = m_kept_speed; }

// Left out: four questions about the D-pad at its end (0x00116144), whose answers nothing uses.
void GameObject::take_input() {
    bool start = false, back = false;
    float x = 0.0f, y = 0.0f;
    for (uint32_t i = 0; i < m_input.m_count; ++i) {
        const InputMessage& message = m_input.m_messages[i];
        const bool pressed = message.m_event == InputEvent::kPressed;
        if (message.m_input == g_input_devices->m_pad.m_back)
            back = back || pressed;
        else if (message.m_input == kInputStart)
            start = start || pressed;
        else if (message.m_input == kInputStickX)
            x = message.m_value;
        else if (message.m_input == kInputStickY)
            y = message.m_value;
    }
    m_input.m_count = 0;
    if (m_free_camera_stops_time && m_mode && !m_mode->is_paused())
        m_mode->toggle_pause();
    if (!m_mode)
        return;
    if (start) {
        if (m_mode->m_hears_start)
            m_mode->on_start();
    } else if (back && m_mode->m_hears_back) {
        m_mode->on_back();
    }
    if (m_mode->m_hears_stick)
        m_mode->on_stick(x, y);
}

// Left out: calls that only make sure an object exists, a read of the scenario that nothing uses (0x0010CD44), and an
// empty function at the very end (0x001206F8).
void GameObject::step(float delta) {
    if (m_free_camera_stops_time)
        delta = m_free_camera_step;
    if (m_menu_fades_sound && !m_sound_is_paused) {
        const float volume = sound_volume(kSoundGroup0);
        if (volume - kNearly <= 0.0f && volume + kNearly >= 0.0f) {
            m_sound_is_paused = true;
            pause_sounds(true);
            pause_sound_group(kSoundGroup5);
            set_sound_volume(kSoundGroup0, 1.0f, 0.0f);
        }
    }
    if (cutscene_is_loading()) {
        step_cutscenes(delta);
        change_mode();
        return;
    }
    if (m_scenario_is_loading)
        return;

    load_cutscenes_asked_for();
    tell_renderer_of_pause(is_paused());
    take_input();

    const float blur = cutscene_is_playing() ? 0.0f : 1.0f;
    if (bits(delta) >= 0x3F800000)   // 1 or more
        m_motion_blur = blur;
    else if (crt::ge_or_nan(delta, 0.0f))
        m_motion_blur = canonical((1.0f - delta) * m_motion_blur + blur * delta);
    if (bits(std::fabs(canonical(m_motion_blur - blur))) < bits(kNearly))
        m_motion_blur = blur;
    set_motion_blur(m_motion_blur);

    if (is_paused()) {
        if (m_mode && m_mode->steps_while_paused())
            m_mode->step(delta);
        if (free_camera_has_controls())
            step_free_camera(delta);
        else if (!menus_hide_pause_text())
            draw_pause_text();
        step_menus(delta);
        m_second_fade.step(delta);
    } else {
        m_game_time = canonical(m_game_time + delta);
        step_blocks(delta);
        step_1255F8(delta);
        step_1211E8(delta);
        // The new speed counts from the next frame, through the clock: `delta` stays as it is.
        m_speed = m_speed_easing.step(g_clock->elapsed_seconds());
        if (m_slow_seconds_left > 0.0f) {
            m_slow_seconds_left = canonical(m_slow_seconds_left - g_clock->elapsed_seconds());
            if (m_slow_seconds_left <= 0.0f) {
                m_speed_easing.start(m_speed, 1.0f, m_ease_back_seconds, StringId());
                m_ease_back_seconds = 0.0f;
                end_slow_motion();
            }
        }
        if (m_mode)
            m_mode->step(delta);
        step_menus(delta);
        m_first_fade.step(delta);
        m_second_fade.step(delta);
        m_menu_fade.step(delta);
        if (m_transition_fade)
            m_transition_fade->step(delta);
    }

    step_effects();
    change_mode();
    step_cutscenes(delta);
    step_sound_manager(delta);
    if (!loading_screen_is_active())
        step_sound_player(delta);
    if (!take_scenario_request())
        return;
    add_and_delete_entities();
    step_save_thread(delta);
    finish_save_or_load();
}

bool GameObject::take_scenario_request() {
    if (!m_request.m_asked || !m_mode ||
        !(m_mode->m_name == "INGAME" || m_mode->m_name == "MAINMENU" || m_mode->m_name == "CREDITS"))
        return true;
    turn_off_player_input();
    if (!m_skip_recovery_once && !m_request.m59 && !m_request.m70 && !scenario_needs_no_restart(m_request.m_scenario)) {
        show_loading_screen(true);
        script::call("guicallbacks.OnLoadScenarioRequest",
                     {m_request.m_level.c_str(), m_request.m_scenario.c_str(), m_request.m_player_name.c_str(), false});
        ask_for_mode(String("RECOVERY"));
        return false;
    }
    m_skip_recovery_once = false;
    load_scenario(m_request);
    return true;
}

float game_speed() { return g_game->m_speed; }
bool scenario_is_loading() { return g_game->m_scenario_is_loading; }
void step_game(float delta) { g_game->step(delta); }
bool game_is_paused() { return g_game->is_paused(); }
bool free_camera_stops_time() { return g_game->m_free_camera_stops_time; }
bool pause_lets_drawing_move() { return g_game->m_mode->steps_while_paused(); }

}  // namespace msr::game
