// Our input step (src/game/input), on readings the test makes up. Run by tests/input/input_steps.py, which has the
// original's side. stdin: a command to a line; stdout: after each step, everything the game can ask of its input.
#include <bit>
#include <cinttypes>
#include <cstdio>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/engine/frame_steps.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/input/input_devices.h"
#include "game/input/input_queue.h"
#include "game/input/prompt.h"

using namespace msr;
using namespace msr::game;

namespace {

bool paused, free_camera;

struct Given : InputSource {
    bool second = false, answers = false, fresh = false, withheld = false, touch_fresh = false;
    PadSample pad;
    TouchSample touch;
    bool has_second_stick() override { return second; }
    bool second_stick_answers() override { return answers; }
    bool newest_pad(PadSample* s) override { return fresh && (*s = pad, true); }
    bool newest_pad_with_second_stick(PadSample* s) override { return fresh && (*s = pad, true); }
    bool newest_touch(TouchSample* s) override { return touch_fresh && (*s = touch, true); }
    bool is_withheld() override { return withheld; }
} given;

uint32_t bits(float x) { return std::bit_cast<uint32_t>(x); }

void show(const std::vector<std::unique_ptr<InputListener>>& listeners) {
    const PadDevice& pad = g_input_devices->m_pad;
    for (const uint64_t input : {uint64_t{kInputSecondXFull}, uint64_t{kInputSecondYFull}, uint64_t{kInputAny}, uint64_t{0}, uint64_t{3}})
        std::printf("%d%d%d %08" PRIX32 " ", pad.is_held(input), pad.was_pressed(input), pad.was_released(input), bits(pad.value(input)));
    const TouchDevice& touch = g_input_devices->m_touch;
    float x = -1.0f, y = -1.0f;
    touch.position(&x, &y);
    std::printf("touch %d %08" PRIX32 " %08" PRIX32 " %08" PRIX32 " %08" PRIX32 "\n", touch.is_touched(), bits(x), bits(y), bits(touch.m_drag_x),
                bits(touch.m_drag_y));
    std::printf("queue %" PRIu32 " buttons %" PRIX64 " %" PRIX64 "\n", g_input_queue->m_count, pad.m_accept, pad.m_back);
    for (size_t i = 0; i < listeners.size(); ++i) {
        const InputListener& l = *listeners[i];
        std::printf("listener %zu %" PRId32, i, l.m_deaf_steps);
        for (uint32_t m = 0; m < l.m_count; ++m)
            std::printf(" %" PRIX64 "/%d/%08" PRIX32 "/%08" PRIX32 "/%" PRIX32, l.m_messages[m].m_input, static_cast<int>(l.m_messages[m].m_event),
                        bits(l.m_messages[m].m_time), bits(l.m_messages[m].m_value), l.m_messages[m].m_pad);
        std::printf("\n");
    }
}

}  // namespace

namespace msr::game {
bool game_is_paused() { return paused; }
bool free_camera_stops_time() { return free_camera; }
void nothing_was_pressed() { std::printf("nothing was pressed\n"); }
}  // namespace msr::game

int main() {
    crt::set_game_float_mode();
    g_input_source = &given;
    GameClock clock;
    g_clock = &clock;
    std::unique_ptr<InputDevices> devices;
    std::unique_ptr<InputQueue> queue;
    std::vector<std::unique_ptr<InputListener>> listeners;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what;
        words >> what;
        const auto number = [&words] { int64_t n = 0; words >> n; return n; };
        if (what == "new") {
            given = {};
            given.second = number();
            const auto shape = static_cast<StickClamp::Shape>(number());
            devices = std::make_unique<InputDevices>();
            queue = std::make_unique<InputQueue>();
            g_input_devices = devices.get();
            g_input_queue = queue.get();
            devices->start();
            connect_input_queue();
            PadDevice& pad = devices->m_pad;
            for (ExtraPadReader* r : {&pad.m_extra_reader, &pad.m_extra_full_reader}) {
                r->set_shape(shape);
                r->m_second_clamp.m_shape = shape;
            }
            pad.m_reader.m_clamp.m_shape = pad.m_full_reader.m_clamp.m_shape = shape;
            listeners.clear();
            for (int i = 0; i < 3; ++i)
                listeners.push_back(std::make_unique<InputListener>());
        } else if (what == "range") {
            const int least = static_cast<int>(number()), most = static_cast<int>(number());
            devices->m_pad.m_extra_reader.set_range(least, most);
            devices->m_pad.m_reader.set_range(least, most);
        } else if (what == "listen") {
            InputListener& l = *listeners[static_cast<size_t>(number())];
            l.m_inputs = static_cast<uint32_t>(number());
            l.m_hears_when_paused = number();
            queue->listen(&l);
        } else if (what == "stop") {
            InputListener& l = *listeners[static_cast<size_t>(number())];
            queue->stop_listening(&l, number());
        } else if (what == "read") {
            listeners[static_cast<size_t>(number())]->m_count = 0;
        } else if (what == "enabled") {
            devices->set_enabled(number());
            devices->m_pad.set_enabled(number());
            queue->m_enabled = number();
            devices->m_pad.m_pad = static_cast<uint32_t>(number());
            std::printf("enabled %d\n", devices->m_pad.m_enabled);
        } else if (what == "step") {
            clock.m_total = std::bit_cast<float>(static_cast<uint32_t>(number()));
            given.answers = number(), given.fresh = number(), given.withheld = number(), paused = number(), free_camera = number();
            given.pad.held = static_cast<uint32_t>(number());
            for (int16_t* p : {&given.pad.x, &given.pad.y, &given.pad.second_x, &given.pad.second_y})
                *p = static_cast<int16_t>(number());
            given.touch_fresh = number();
            given.touch.x = static_cast<uint16_t>(number());
            given.touch.y = static_cast<uint16_t>(number());
            given.touch.down = number();
            step_input(1.0f / 30.0f);
            show(listeners);
        } else if (what == "prompt") {
            Prompt prompt;
            prompt.m_shown = number();
            prompt.m_state = static_cast<uint8_t>(number());
            if (number())
                prompt.m_answered = [](void* asker, int zero) { std::printf("answered %d %d\n", *static_cast<int*>(asker), zero); };
            int asker = 77;
            prompt.m_asker = &asker;
            g_prompt = &prompt;
            step_prompt(0.0f);
            std::printf("prompt %d %d %d\n", prompt.m_state, prompt.m_answered != nullptr, prompt.m_asker != nullptr);
        }
    }
    return 0;
}
