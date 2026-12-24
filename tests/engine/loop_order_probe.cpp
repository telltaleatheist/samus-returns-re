// Our main loop and frame, with every function they call that isn't ported replaced by one that writes down the call and
// gives the answer the test asked for. Run by tests/engine/loop_order.py, which has the original's side.
//   stdin: a case to a line, "frame" or "loop" or "home" and its numbers; stdout: a line for each call, then "end".
#include <bit>
#include <cinttypes>
#include <cstdio>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/engine/frame.h"
#include "game/engine/frame_counts.h"
#include "game/engine/frame_steps.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/engine/main_loop.h"
#include "game/engine/system_steps.h"
#include "game/input/input_devices.h"
#include "game/input/prompt.h"
#include "game/lua/script_garbage.h"
#include "platform/clock/system_tick.h"
#include "platform/system/close_request.h"

using namespace msr;
using namespace msr::game;

namespace {

std::map<std::string, std::string> answers;   // a digit for each time the question is asked
std::map<std::string, size_t> asked;
float speed = 1.0f;
bool in_loop = false;

uint32_t bits(float x) { return std::bit_cast<uint32_t>(x); }

void called(const char* name, std::initializer_list<uint32_t> arguments = {}) {
    std::printf("%s", name);
    for (const uint32_t a : arguments)
        std::printf(" %08" PRIX32, a);
    if (in_loop) {
        const MainLoop& l = g_main_loop;
        std::printf(" | %d%d%d%d%d%d %08" PRIX32, l.m_exit, l.m_sleeping, l.m_in_home_menu, l.m_home_allowed, l.m_home_allowed_next,
                    l.m_show_home_refused, bits(g_clock->m_next_delta));
    } else {
        std::printf(" | %" PRIu32 " %" PRIu32, g_step_count, g_frame_counts.m_frames);
    }
    std::printf("\n");
}

// Out of answers, the game is asked to close, and everything else is no.
bool answer(const std::string& name) {
    const std::string& given = answers[name];
    const size_t at = asked[name]++;
    return at < given.size() ? given[at] != '0' : name == "close";
}

}  // namespace

namespace msr {
bool close_requested() { called("close?"); return answer("close"); }
void request_close() {}
}  // namespace msr

namespace msr::game {
void zero_layer_vector(unsigned layer) { called("zero_layer_vector", {layer}); }
float game_speed() { return speed; }
void step_sub_areas(float d) { called("step_sub_areas", {bits(d)}); }
void step_lighting(float d) { called("step_lighting", {bits(d)}); }
bool scenario_is_loading() { called("scenario_is_loading"); return answer("loading"); }
void step_prompt(float) { called("step_prompt"); }
void step_input(float d) { called("step_input", {bits(d)}); }
void begin_scene(bool playing) { called("begin_scene", {playing}); }
void drop_unused_resources(bool now) { called("drop_unused_resources", {now}); }
void step_game(float d) { called("step_game", {bits(d)}); }
bool player_position(Vector3* p) { called("player_position"); *p = {1.5f, -2.25f, 1e-3f}; return answer("player"); }
void set_layer_player_position(unsigned layer, const Vector3& p) { called("set_layer_player_position", {layer, bits(p.x), bits(p.y), bits(p.z)}); }
bool loading_screen_is_active() { called("loading_screen_is_active"); return answer("screen"); }
void collect_script_garbage() { called("collect_script_garbage"); }
void gate_menu_input(float) { called("gate_menu_input"); }
bool cutscene_is_loading() { return answer("held"); }
bool game_is_paused() { called("game_is_paused"); return answer("paused"); }
bool free_camera_stops_time() { return answer("free"); }
bool pause_lets_drawing_move() { called("pause_lets_drawing_move"); return answer("moves"); }
void prepare_drawing(float d) { called("prepare_drawing", {bits(d)}); }
void draw_scene() { called("draw_scene"); }
void present() { called("present"); }

bool sleep_is_asked() { called("sleep_is_asked"); return answer("sleep"); }
void answer_sleep() { called("answer_sleep"); }
void wait_for_wake() { called("wait_for_wake"); }
bool home_is_pressed() { called("home_is_pressed"); return answer("home"); }
void open_home_menu() { called("open_home_menu"); }
void forget_home_press() { called("forget_home_press"); }
bool jump_is_asked() { called("jump_is_asked"); return answer("jump"); }
void jump() { called("jump"); }
void allow_sleep() { called("allow_sleep"); }
void forbid_sleep() { called("forbid_sleep"); }
bool gpu_commands_are_running() { called("gpu_commands_are_running"); return answer("gpu"); }
void finish_gpu_commands() { called("finish_gpu_commands"); }
void wait_for_both_screens() { called("wait_for_both_screens"); }
void show_home_refused() { called("show_home_refused"); }
void wait_for_save() { called("wait_for_save"); }
void stop_player() { called("stop_player"); }
void close_graphics() { called("close_graphics"); }
void leave_to_system() { called("leave_to_system"); }
}  // namespace msr::game

int main() {
    crt::set_game_float_mode();
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string kind, pair;
        words >> kind;
        answers.clear();
        asked.clear();
        while (words >> pair)
            answers[pair.substr(0, pair.find('='))] = pair.substr(pair.find('=') + 1);
        GameClock clock;
        g_clock = &clock;
        g_step_count = 0;
        g_frame_counts = {};
        in_loop = kind != "frame";
        g_main_loop = {};
        const std::string& s = answers["state"];   // the first six bytes
        if (in_loop) {
            g_main_loop.m_exit = s[0] == '1';
            g_main_loop.m_sleeping = s[1] == '1';
            g_main_loop.m_in_home_menu = s[2] == '1';
            g_main_loop.m_home_allowed = s[3] == '1';
            g_main_loop.m_home_allowed_next = s[4] == '1';
            g_main_loop.m_show_home_refused = s[5] == '1';
            if (answers["callbacks"] == "1") {
                set_before_sleep(wait_for_save);
                set_home_refused(show_home_refused);
            }
        }
        if (kind == "frame") {
            speed = std::bit_cast<float>(static_cast<uint32_t>(std::stoul(answers["speed"], nullptr, 16)));
            called(run_frame() ? "returned 1" : "returned 0");
        } else if (kind == "loop") {
            run_main_loop([] { called("frame"); return true; }, nullptr);
            called("returned");
        } else if (kind == "home") {
            called(answer_home_press(answers["asked"] == "1", static_cast<uint32_t>(std::stoul(answers["kind"]))) ? "returned 1" : "returned 0");
        } else if (kind == "allow") {
            allow_home(answers["allowed"] == "1", answers["show"] == "1");
            called("returned");
        }
        std::printf("end\n");
        std::fflush(stdout);
    }
}
