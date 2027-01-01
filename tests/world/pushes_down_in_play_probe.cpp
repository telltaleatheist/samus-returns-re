// The game itself, without a window, in the first level, with the Morph Ball in Samus's bag. In a jump she shoots straight down, by the keyboard and by a gamepad as a player has them, through all that lies between them and her.
// Held down she only shoots. Let go and pushed down once more, also long after, she is the ball, as she still aims down. Not with the stick to a side.
#include <SDL3/SDL.h>

#include "game/world/aim_component.h"
#include "used_in_play.h"

namespace {

bool is_ball() { return &who() == game_entities().m_second_player.get(); }
void key(SDL_Scancode which, bool down) {
    SDL_Event event{};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = which, event.key.down = down;
    SDL_PushEvent(&event);
}
void button(SDL_GamepadButton which, bool down) { SDL_SetJoystickVirtualButton(pad, which, down), SDL_UpdateJoysticks(); }
// Above 0 is to the right, and down.
void lean(float x, float y) {
    SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTX, Sint16(x * 32767)), SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTY, Sint16(y * 32767));
    SDL_UpdateJoysticks();
}

bool aimed_down = false, was_ball = false, by_gamepad = false;
uint32_t became = 0;

// A jump in which `moves` has the stick; whether she was the ball in the air.
bool jumps(uint32_t since, void (*moves)(uint32_t since)) {
    if (!since) {
        aimed_down = was_ball = false, became = 0;
        put({9600, -3970, 0});
    }
    if (since == 30 || since == 50) by_gamepad ? button(SDL_GAMEPAD_BUTTON_SOUTH, since == 30) : key(SDL_SCANCODE_K, since == 30);
    if (since >= 30) moves(since - 30);
    if (since >= 34 && since < 78) by_gamepad ? button(SDL_GAMEPAD_BUTTON_WEST, since % 8 < 3) : key(SDL_SCANCODE_J, since % 8 < 3);
    const auto* const aim = dynamic_cast<const CAimComponent*>(who().way(Way::kAim));
    aimed_down = aimed_down || (!is_ball() && aim && aim->m_direction == kAimDown);
    if (is_ball() && !was_ball) was_ball = true, became = since - 30;
    if (since == 100) lean(0, 0), key(SDL_SCANCODE_S, false), key(SDL_SCANCODE_D, false);
    if (since > 110 && is_ball()) push(0, 1);       // up again, for the next one
    return since > 170;
}
void held(uint32_t since) { if (since == 3) key(SDL_SCANCODE_S, true); }
void pressed_twice(uint32_t since) {
    if (since == 3 || since == 6) key(SDL_SCANCODE_S, since == 3);
    if (since == 19) key(SDL_SCANCODE_S, true);
    if (since == 22) key(SDL_SCANCODE_S, false);
}
void pressed_to_a_side(uint32_t since) {
    if (since == 2) key(SDL_SCANCODE_D, true);
    pressed_twice(since);
}
// The stick pushed there in three steps, held for three, and back; and once more.
void leans_twice(uint32_t since, float x, float y, float second) {
    const auto far = [](uint32_t step) { return step < 3 ? float(step + 1) / 3 : step < 6 ? 1.0f : step < 8 ? float(8 - step) / 3 : 0.0f; };
    const float how = since >= 19 ? second * far(since - 19) : since >= 3 ? far(since - 3) : 0;
    lean(since < 19 ? 0 : x * how, since < 19 ? how : y * how);
}

const std::vector<Part> kParts = {
    {"she has the Morph Ball", 100, [](uint32_t since) {
        if (!since) script::call("Game.SetItemAmount", {"Samus", "ITEM_MORPH_BALL", 1.0f});
        if (since < 60) return false;
        check(has("ITEM_MORPH_BALL") == 1, "she has the Morph Ball");
        return true;
    }},
    {"S held", 200, [](uint32_t since) {
        if (!jumps(since, held)) return false;
        check(aimed_down && !was_ball, "by the keyboard, S held in a jump: she aims down and stays Samus");
        return true;
    }},
    {"S twice", 200, [](uint32_t since) {
        if (!jumps(since, pressed_twice)) return false;
        std::printf("the ball %u steps after the jump\n", became);
        check(aimed_down && was_ball && became >= 19 && became < 27, "S pressed again half a second later makes her the ball");
        return true;
    }},
    {"S with D", 200, [](uint32_t since) {
        if (!jumps(since, pressed_to_a_side)) return false;
        check(!was_ball, "not with D held too");
        return true;
    }},
    {"a stick held", 200, [](uint32_t since) {
        by_gamepad = true;
        if (!jumps(since, [](uint32_t now) { if (now >= 3) lean(0, std::min(1.0f, float(now - 2) / 3)); })) return false;
        check(aimed_down && !was_ball, "by a gamepad, its stick held down in a jump: she aims down and stays Samus");
        return true;
    }},
    {"a stick twice", 200, [](uint32_t since) {
        if (!jumps(since, [](uint32_t now) { leans_twice(now, 0, 1, 1); })) return false;
        std::printf("the ball %u steps after the jump\n", became);
        check(aimed_down && was_ball && became >= 19 && became < 27, "let go and pushed down again it makes her the ball");
        return true;
    }},
    {"a light push", 200, [](uint32_t since) {
        if (!jumps(since, [](uint32_t now) { leans_twice(now, 0, 1, 0.6f); })) return false;
        check(was_ball, "a push of little more than half the way is enough for the second");
        return true;
    }},
    {"aslant", 200, [](uint32_t since) {
        if (!jumps(since, [](uint32_t now) { leans_twice(now, 0.5f, 0.87f, 1); })) return false;
        check(!was_ball, "but not one 30 degrees to the side");
        return true;
    }},
    {"the D-pad", 200, [](uint32_t since) {
        if (!jumps(since, [](uint32_t now) { button(SDL_GAMEPAD_BUTTON_DPAD_DOWN, (now >= 3 && now < 6) || (now >= 19 && now < 22)); })) return false;
        check(!aimed_down && !was_ball, "the D-pad neither aims nor makes her the ball");
        return true;
    }},
};

const std::vector<Part>& parts() { return kParts; }
void each_step() {}
}  // namespace

int main() { return play("pushes-down-in-play", 1900, 10); }
