// The game itself, without a window, with a Gamma Metroid that Samus gets hold of: the first one of Area 2. The test has it open to her as after a blow that she struck back; the missile that begins it comes from the keyboard.
// Her abilities but one can't be used meanwhile, and the one that she had chosen is chosen again afterwards. When she dies in the hold it is not: all go off before she is let go (0x383D44, 0x383D6C).
// The hold has a camera's file of its own around the Gamma, another one by a wall that it can't climb, and she has her camera back after both.
#include "gamma_in_play.h"

#include "game/camera/animated_camera.h"
#include "game/world/ability.h"
#include "game/world/ability_component.h"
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

std::string chosen() {
    const CAbility* const its = abilities_of(her())->m_chosen;
    return its ? its->m_kind->m_name.c_str() : "";
}
std::string usable() {
    std::string all;
    for (const auto& each : abilities_of(her())->m_abilities)
        if (each->m_can_be_chosen && each->m_is_available) all += std::string(" ") + each->m_kind->m_name.c_str();
    return all;
}

void chooses_scan() {
    for (const auto& each : abilities_of(her())->m_abilities) each->unlock(true);
    abilities_of(her())->choose_if_there(StringId("ScanningPulse"));
}

bool holds(uint32_t since, const char* file, const char* picture, bool dies) {
    static uint32_t around = 0, other = 0;
    const Gamma it = gamma();
    press({});
    is_well(it);
    if (since == 0) around = other = 0;
    if (since == 5 || since == 20 || since == 45 || since == 70) save(std::string(picture) + "_" + std::to_string(since));
    static std::string has;
    if (since == 0) std::printf("  before: \"%s\", and%s\n", chosen().c_str(), usable().c_str());
    if (since == 3) {
        has = chosen();
        std::printf("  she has \"%s\", and may use:%s\n", has.c_str(), usable().c_str());
        check((has == "EnergyWave" || has == "EnergyShield") && usable() == " " + has, "meanwhile she has one ability alone, which is chosen");
    }
    if (dies && since == 60) {
        life_of(her())->die(true, false);
        std::printf("  now \"%s\", and%s\n", chosen().c_str(), usable().c_str());
        check(!grab_of(*it.own)->is_in_grab() && chosen() == has && usable().size() > 50, "she dies, the hold is over, and she keeps the ability that she had in it");
        check(around > 40 && other == 0, std::string("until then the camera went around it by ") + file);
        return true;
    }
    if (grab_of(*it.own)->is_in_grab()) {
        const std::string now = file_around(*it.own);
        around += now == file, other += !now.empty() && now != file;
        return false;
    }
    if (since == 0) return false;
    std::printf("  now \"%s\", and%s\n", chosen().c_str(), usable().c_str());
    check(chosen() == "ScanningPulse" && usable().size() > 50, "and has all of them again, and the one from before");
    std::printf("  held for %u steps, %u of them with that file, %u with another\n", since, around, other);
    check(around > 40 && around + 5 > since && other == 0, std::string("the camera goes around it by ") + file);
    return true;
}

const Part kParts[] = {
    {"the fight begins", 400, goes_to_it},
    {"she gets hold of it", 2400, [](uint32_t since) { return since ? void() : chooses_scan(), gets_hold(since, -4700); }},
    {"the hold", 400, [](uint32_t since) { return holds(since, kUsual, "gamma_grip", false); }},
    {"after it", 200, [](uint32_t since) {
        const Gamma it = gamma();
        is_well(it);
        it.ai->m_forced_attack = StringId("LANDING"), it.ai->m_forced_preset = 0;   // so that it doesn't flee
        if (since < 60) return false;
        check(file_around(*it.own).empty(), "the camera is hers again");
        return true;
    }},
    {"she gets hold of it by a wall", 2400, [](uint32_t since) { return since ? void() : chooses_scan(), gets_hold(since, -5400); }},
    {"the hold by a wall", 400, [](uint32_t since) { return holds(since, kByWall, "gamma_grip_wall", true); }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main() {
    static_cast<void>(&doors_are);
    return play(6500, 8);
}
