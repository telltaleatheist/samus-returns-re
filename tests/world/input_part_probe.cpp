// Samus's input part on the requests of tests/world/input_part.py, which has the original's side. stdin: a command to a line, numbers as their bits;
// stdout: after each what the part holds, what her actions' hearers were told, and what her movement was.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/engine/game_object.h"
#include "game/input/input_queue.h"
#include "game/lua/lua_api.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "no_actions.h"
#include "game/world/ball_movement.h"
#include "game/world/entity.h"
#include "game/world/input_component.h"
#include "game/world/player_life.h"
#include "game/world/samus_movement.h"

using namespace msr;
using namespace msr::game;

namespace {
bool action_ignores = false;

struct Movement : CSamusMovement {
    void stop(bool starts_action) override { ++(starts_action ? stopped_too : stopped); }
    int stopped = 0, stopped_too = 0;
};

struct Samus {
    CEntity entity;
    Movement movement;
    CInputComponent input;
    CPlayerLifeComponent life;                       // just hit: her input part has nothing to do with that
    PlayerActionListener hearers[3];
    Samus() {
        entity.ways[static_cast<size_t>(Way::kInput)] = &input;
        entity.ways[static_cast<size_t>(Way::kPlayerMovement)] = &movement;
        entity.on = true, entity.waits_for_group = false;
        entity.ways[static_cast<size_t>(Way::kLife)] = entity.ways[static_cast<size_t>(Way::kPlayerLife)] = &life;
        life.m_not_hurt_for = 1;
        input.entity = movement.entity = life.entity = &entity;
    }
};

void say(uint32_t value) { std::printf(" %x", value); }
void say(float value) { std::printf(" %08x", std::bit_cast<uint32_t>(value)); }

void show(const Samus& her) {
    const CInputComponent& its = her.input;
    const StickNow stick = its.stick();
    std::printf("part");
    say(its.m_pressed), say(its.m_held), say(its.m_released), say(stick.x), say(stick.y), say(stick.length);
    say(uint32_t{its.m_ignored.actions}), say(uint32_t{its.m_ignored.to_right}), say(uint32_t{its.m_ignored.to_left}), say(its.m_ignored_seconds);
    say(its.m_deaf_seconds), say(uint32_t{its.m_ignores_all}), say(uint32_t{its.is_input_ignored()}), say(uint32_t{its.m_blocked});
    const auto& all = g_input_queue->m_listeners;
    say(its.m_listener.m_count), say(static_cast<uint32_t>(its.m_listener.m_deaf_steps)), say(uint32_t(std::count(all.begin(), all.end(), &its.m_listener)));
    lua_getglobal(lua::g_state, "called");
    std::printf(" calls%s\nmovement", lua_tostring(lua::g_state, -1));
    lua_pop(lua::g_state, 1);
    if (luaL_dostring(lua::g_state, "called = ''")) std::abort();
    const CSamusMovement& m = her.movement;
    for (const float value : {m.way.x, m.way.y, m.way.z, m.how_much, m.real_speed.x, m.real_speed.y, m.real_speed.z, m.m220, m.m_stick_x, m.m_stick_y}) say(value);
    std::printf(" %d %d %d safe for", m.may_run, her.movement.stopped, her.movement.stopped_too), say(her.life.m_not_hurt_for), std::printf("\n");
    for (const PlayerActionListener& hearer : her.hearers) {
        std::printf("hearer");
        for (const PlayerActionMessage& each : hearer.m_messages) {
            say(uint32_t{bit_of(each.action)}), say(static_cast<uint32_t>(each.event)), say(each.time), say(uint32_t{each.is_blocked}), say(each.delta);
            say(uint32_t{each.m10}), say(each.value);
        }
        std::printf("\n");
    }
}
}  // namespace

// In place of the action at play: only what it says of the input is asked here.
bool msr::game::action_has(const CEntity&, const char* tag) { return action_ignores && std::string(tag) == "Ignore Input"; }

// A player goes with its parts, the first one first. Its movement asks it for the input part, so one that has gone before isn't called: here that one
// still lives, to be looked at.
template <typename Its>
bool goes_after_its_input() {
    bool right = true;
    for (const bool input_is_gone : {false, true}) {
        CEntity player;
        CInputComponent input;
        input.entity = &player;
        player.ways[static_cast<size_t>(Way::kInput)] = &input;
        {
            Its movement;
            movement.entity = &player;
            movement.prepare();
            right = right && input.m_hearers.size() == 1;
            if (input_is_gone) player.ways[static_cast<size_t>(Way::kInput)] = nullptr;
        }
        right = right && input.m_hearers.size() == (input_is_gone ? 1u : 0u);
    }
    CEntity whole;                                   // for a sanitizer to look at
    whole.add(std::make_unique<CInputComponent>());
    whole.add(std::make_unique<Its>());
    whole.ways[static_cast<size_t>(Way::kInput)] = whole.parts[0];
    whole.prepare_parts();
    return right;
}

int main() {
    CInputComponent::s_class.build();              // makes the functions that are called by name
    crt::set_game_float_mode();
    lua::g_state = lua::new_state();
    if (luaL_dostring(lua::g_state, "called = '' guicallbacks = {OnInputEnabledChanged = function(on) called = called .. (on == true and '1' or on == false and '0' or '?') end}")) return 1;
    g_input_queue = new InputQueue;
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    auto* const fade = static_cast<FadeRectangle*>(std::calloc(1, sizeof(FadeRectangle)));
    g_game->m_first_fade.m_rectangle = fade;
    if (!goes_after_its_input<CSamusMovement>() || !goes_after_its_input<CMorphBallMovement>()) {
        return std::fprintf(stderr, "a movement calls an input part that has gone, or stays with one that hasn't\n"), 1;
    }
    std::unique_ptr<Samus> her;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        const auto number = [&words] {
            uint64_t value = 0;
            words >> value;
            return value;
        };
        const auto real = [&number] { return std::bit_cast<float>(static_cast<uint32_t>(number())); };
        const auto ignored = [&number] {
            CInputComponent::Ignored it;
            it.actions = static_cast<uint16_t>(number()), it.to_right = number(), it.to_left = number();
            return it;
        };
        if (what == "layouts") {
            for (const ButtonLayout* const layout : {&kDigitalLayout, &kAnalogLayout}) {
                std::printf("%s%s", layout->name, layout == &layout_in_use() ? " in use" : "");
                for (const ButtonLayout::Row& row : layout->rows) say(uint32_t{bit_of(row.action)}), say(row.inputs);
                std::printf("\n");
            }
            std::printf(".\n");
            std::fflush(stdout);
            continue;
        }
        if (what == "new") {
            her.reset();
            her = std::make_unique<Samus>();
        } else if (what == "movement") {
            Movement& m = her->movement;
            for (float* const each : {&m.way.x, &m.way.y, &m.way.z, &m.how_much, &m.real_speed.x, &m.real_speed.y, &m.real_speed.z, &m.m220, &m.m_stick_x, &m.m_stick_y}) *each = 2;
            m.may_run = false;
        } else if (what == "message") {
            InputMessage message;
            message.m_input = number(), message.m_event = static_cast<InputEvent>(number()), message.m_time = real(), message.m_value = real();
            her->input.m_listener.m_messages[her->input.m_listener.m_count++] = message;
            continue;
        } else if (what == "step") {
            her->input.step(real());
        } else if (what == "tag") {
            action_ignores = number();
            continue;
        } else if (what == "in_play") {
            her->input.is_enabled = number(), her->entity.on = number(), her->entity.waits_for_group = number();
            continue;
        } else if (what == "turned_on") {
            her->input.turned_on();
        } else if (what == "turned_off") {
            her->input.turned_off();
        } else if (what == "plays") {
            her->input.begins_to_play(nullptr);
        } else if (what == "level") {
            her->input.level_changed();
        } else if (what == "hear_nothing") {
            her->input.hear_nothing();
        } else if (what == "hear_again") {
            fade->m_is_fading = number();
            her->input.hear_again();
        } else if (what == "IgnoreInput" || what == "IgnoreInputFor") {
            MemoryStream given;
            std::string byte;
            while (words >> byte) {
                const auto value = static_cast<uint8_t>(std::stoul(byte, nullptr, 16));
                given.write(&value, 1);
            }
            call_function(her->input, StringId(what.c_str()), given);
        } else if (what == "ignore_for") {
            const float seconds = real();
            const auto its = ignored();
            her->input.ignore_for(seconds, its, number());
        } else if (what == "ignore") {
            const auto its = ignored();
            her->input.ignore(its, number());
        } else if (what == "ignore_nothing") {
            her->input.ignore_nothing();
        } else if (what == "add") {
            PlayerActionListener& hearer = her->hearers[number()];
            hearer.m_most = static_cast<uint32_t>(number());
            hearer.m_part = number() ? &her->movement : nullptr;
            std::printf("%d\n", her->input.add(hearer));
        } else if (what == "remove") {
            her->input.remove(her->hearers[number()]);
        } else if (what == "take_out") {
            her->hearers[number()].m_messages.clear();
        } else if (what == "movement_on") {
            her->movement.is_enabled = number();
            continue;
        } else {
            return 1;
        }
        show(*her);
        std::printf(".\n");
        std::fflush(stdout);
    }
    return 0;
}
