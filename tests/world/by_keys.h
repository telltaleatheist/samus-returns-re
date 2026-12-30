// Samus in a fight that runs in the game itself, with the keys of the keyboard that a test presses for her, and the parts that such a test has.
#pragma once
#include "alpha_in_play.h"

#include <map>
#include <span>
#include <utility>

#include "game/world/player_movement.h"

namespace {

CEntity& her() { return *game_entities().m_player.get(); }
[[maybe_unused]] Vector3 here() { return her().place.place(); }
[[maybe_unused]] float energy() { return life_of(her())->life(); }
[[maybe_unused]] CPlayerMovement& movement() { return dynamic_cast<CPlayerMovement&>(*her().way(Way::kMovement)); }
[[maybe_unused]] bool is_ball() { return &her() == game_entities().m_second_player.get(); }
[[maybe_unused]] bool is_ignored() { return dynamic_cast<const CInputComponent*>(her().way(Way::kInput))->is_input_ignored(); }

// The keys as the game has them from the start: these are down in this step, and all the others up.
constexpr SDL_Scancode kUp = SDL_SCANCODE_W, kDown = SDL_SCANCODE_S, kLeft = SDL_SCANCODE_A, kRight = SDL_SCANCODE_D, kFreely = SDL_SCANCODE_Q, kMissiles = SDL_SCANCODE_E, kFires = SDL_SCANCODE_J, kJumps = SDL_SCANCODE_K, kStrikes = SDL_SCANCODE_I,
                       kSwitchesBeam = SDL_SCANCODE_F, kSupers = SDL_SCANCODE_O, kBall = SDL_SCANCODE_U;
[[maybe_unused]] void press(const std::vector<SDL_Scancode>& keys) {
    static std::map<SDL_Scancode, bool> is_down;
    for (const SDL_Scancode each : {kUp, kDown, kLeft, kRight, kFreely, kMissiles, kFires, kJumps, kStrikes, kSwitchesBeam, kSupers, kBall}) {
        const bool down = std::find(keys.begin(), keys.end(), each) != keys.end();
        if (std::exchange(is_down[each], down) == down) continue;
        SDL_Event event{};
        event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        event.key.scancode = each, event.key.down = down;
        keyboard->handle_event(event);
    }
}

// What she holds to aim from where she stands, in the one of eight directions that is nearest to that place; and whether it lies in it.
[[maybe_unused]] std::vector<SDL_Scancode> aims_at(const Vector3& at, bool* is_in_line) {
    const float angle = std::atan2(at.y - here().y - 20, at.x - here().x) * 180 / 3.14159265f;
    const int way = int(std::lround(angle / 45));
    std::vector<SDL_Scancode> keys{kFreely};
    if (std::abs(way) < 2) keys.push_back(kRight);
    if (std::abs(way) > 2) keys.push_back(kLeft);
    if (way > 0 && way < 4) keys.push_back(kUp);
    *is_in_line = std::fabs(angle - float(45 * way)) < 8;
    return keys;
}

// One after another; each is over when it says so.
struct Part {
    const char* name;
    uint32_t most;                                   // steps
    bool (*step)(uint32_t since);
};

extern const std::span<const Part> parts;             // the test's own

}  // namespace
