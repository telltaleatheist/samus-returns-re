// The game itself, without a window, with a Gamma Metroid that Samus gets hold of: the first one of Area 2. The test has it open to her as after a blow that she struck back; the missile that begins it comes from the keyboard.
// The hold has a camera's file of its own around the Gamma, another one by a wall that it can't climb, and she has her camera back after both.
#include "gamma_in_play.h"

#include "game/camera/animated_camera.h"
#include "game/world/action_tags.h"
#include "game/world/grab_component.h"
#include "game/world/inventory_component.h"

namespace {

constexpr const char* kUsual = "actors/characters/gamma/cameras/grabsamusgamma.bccam";
constexpr const char* kByWall = "actors/characters/gamma/cameras/grabsamusgammacorner.bccam";

// The file that moves the camera, around the Gamma; "" when none does.
std::string file_around(const CEntity& whom) {
    const auto* const its = dynamic_cast<const CAnimatedCameraCtrl*>(game_camera(game_entities())->first());
    return its && !its->is_over() && its->m_around.get() == &whom ? its->m_file.c_str() : "";
}

void is_well(const Gamma& it) { life_of(her())->set_life(life_of(her())->most(), false), it.life->set_life(it.life->most(), false); }

// It is on the ground there, open to her, who stands left of it and fires a missile.
bool gets_hold(uint32_t since, float x) {
    static uint32_t open = 0;
    const Gamma it = gamma();
    if (since == 0) open = 0;
    is_well(it);
    if (grab_of(*it.own)->is_in_grab()) return press({}), true;
    const bool stands = !it.moves->is_flying() && !it.moves->in_air && !action_has(*it.own, "Landing") && it.ai->m_path.lines() != 0;
    if (!open && !stands) return it.ai->m_forced_attack = StringId("LANDING"), it.ai->m_forced_preset = 0, false;
    if (!open) {
        open = since;
        stands_at(*it.own, x, it.at().y);
        it.own->face({0, -1.5707964f, 0});
        stands_at(her(), std::max(x - 330, -5630.0f), it.at().y);   // farther on is the door
        her().face({0, 1.5707964f, 0});
    }
    if (since == open + 2) start_action(*it.own, "attacksynchrofail"), grab_of(*it.own)->be_ready_for(her());
    press(since > open + 6 && (since - open) % 8 < 4 ? std::vector{kMissiles, kFires} : std::vector{kMissiles});
    if (since == open + 60) open = 0;
    return false;
}

bool holds(uint32_t since, const char* file, const char* picture) {
    static uint32_t around = 0, other = 0;
    const Gamma it = gamma();
    press({});
    is_well(it);
    if (since == 0) around = other = 0;
    if (since == 5 || since == 20 || since == 45 || since == 70) save(std::string(picture) + "_" + std::to_string(since));
    if (grab_of(*it.own)->is_in_grab()) {
        const std::string now = file_around(*it.own);
        around += now == file, other += !now.empty() && now != file;
        return false;
    }
    if (since == 0) return false;
    std::printf("  held for %u steps, %u of them with that file, %u with another\n", since, around, other);
    check(around > 40 && around + 5 > since && other == 0, std::string("the camera goes around it by ") + file);
    return true;
}

const Part kParts[] = {
    {"the fight begins", 400, goes_to_it},
    {"she gets hold of it", 2400, [](uint32_t since) { return gets_hold(since, -4700); }},
    {"the hold", 400, [](uint32_t since) { return holds(since, kUsual, "gamma_grip"); }},
    {"after it", 200, [](uint32_t since) {
        const Gamma it = gamma();
        is_well(it);
        it.ai->m_forced_attack = StringId("LANDING"), it.ai->m_forced_preset = 0;   // so that it doesn't flee
        if (since < 60) return false;
        check(file_around(*it.own).empty(), "the camera is hers again");
        return true;
    }},
    {"she gets hold of it by a wall", 2400, [](uint32_t since) { return gets_hold(since, -5400); }},
    {"the hold by a wall", 400, [](uint32_t since) { return holds(since, kByWall, "gamma_grip_wall"); }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main() {
    static_cast<void>(&doors_are);
    return play(6500, 4);
}
