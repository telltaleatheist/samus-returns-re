// The game itself, without a window: what is heard as Samus readies her missiles and puts them away, and as the ball does with its Power Bombs. Each sound is asked for once, in the step that
// reads the button: with missiles and with none left, as she comes back from the ball, as a scene begins while she holds the button, and in another level. Nothing of it is asked for as a level begins.
#include "used_in_play.h"

#include "game/sound/game_sounds.h"
#include "game/world/cutscene.h"
#include "game/world/gun_component.h"

namespace {

struct Asked {
    uint32_t step;                                   // since a button went up or down, or the scene was asked for
    std::string file;
    float volume;
};
std::vector<Asked> asked;
uint32_t now = 0, from = 0;

void hold(const char* control, bool down) {
    const size_t which = size_t(std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& each) { return std::string(control) == each.name; }) - kControls.begin());
    const int source = gamepad_source(ControlSettings{}.buttons[which][0]);
    if (source < SDL_GAMEPAD_BUTTON_COUNT) SDL_SetJoystickVirtualButton(pad, source, down);
    else SDL_SetJoystickVirtualAxis(pad, source == kLeftTrigger ? SDL_GAMEPAD_AXIS_LEFT_TRIGGER : SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, down ? SDL_JOYSTICK_AXIS_MAX : SDL_JOYSTICK_AXIS_MIN);
    SDL_UpdateJoysticks();
    from = now;
}

// What was asked for since the last look: "open 0.2 @0" and the like.
std::string heard() {
    std::string all;
    for (const Asked& each : asked) {
        char text[40];
        std::snprintf(text, sizeof text, "%s%s %g @%u", all.empty() ? "" : ", ", each.file.c_str(), double(each.volume), each.step);
        all += text;
    }
    asked.clear();
    return all;
}
bool is_heard(const char* wanted, const std::string& what) {
    const std::string its = heard();
    check(its == wanted, what + ": " + (its.empty() ? "nothing" : its));
    return true;
}
bool uses_second() { return static_cast<const CGunComponent*>(who().way(Way::kGun))->uses_second(); }
bool is_ball() { return game_entities().m_player.get() == game_entities().m_second_player.get(); }
bool is_in(const char* level) { return std::string(level) == g_game->m_scenario.c_str() && !g_game->m_scenario_is_loading; }

// A button goes down or up, and after half a second all that was asked for is there.
template <bool kDown> bool r(uint32_t since, const char* wanted, const char* what) {
    if (since == 0) hold("r", kDown);
    if (since < 15) return false;
    check(uses_second() == kDown, std::string(what) + (kDown ? " she uses them" : " she doesn't use them"));
    return is_heard(wanted, what);
}

const std::vector<Part> kParts = {
    {"the surface", 900, [](uint32_t since) {
        if (since == 0) start_action(who(), "relax", kOnlyAfter);   // the level's script has her wait as one who uses the ship
        if (since < 10 || g_cutscenes.plays() || menu().m_state != CIngameMenu::kPlay || who().is_going) return false;
        return since > 60 && is_heard("", "as the game begins");
    }},
    {"R", 30, [](uint32_t since) { return r<true>(since, "open 0.2 @0", "R held,"); }},
    {"R held on", 90, [](uint32_t since) { return since > 60 && is_heard("", "and as she holds it"); }},
    {"R let go", 30, [](uint32_t since) { return r<false>(since, "close 0.2 @0", "R let go,"); }},
    {"none left", 30, [](uint32_t since) {
        if (since == 0) script::call("Game.SetItemAmount", {"samus", "ITEM_WEAPON_MISSILE_CURRENT", 0.0f});
        return r<true>(since, "open 0.2 @0", "with no missile left,");
    }},
    {"none left, let go", 30, [](uint32_t since) { return r<false>(since, "close 0.2 @0", "and let go,"); }},
    {"the ball", 60, [](uint32_t since) {
        if (since == 0)
            for (const char* const each : {"ITEM_MORPH_BALL", "ITEM_WEAPON_BOMB", "ITEM_WEAPON_POWER_BOMB", "ITEM_WEAPON_POWER_BOMB_MAX", "ITEM_WEAPON_POWER_BOMB_CURRENT"})
                static_cast<CInventoryComponent*>(who().way(Way::kInventory))->set(StringId(each), 3);
        if (since == 2 || since == 5) hold("ball", since == 2);
        return since > 45 && (check(is_ball(), "she is the ball"), is_heard("", "as she becomes the ball"));
    }},
    {"R as the ball", 30, [](uint32_t since) { return r<true>(since, "select_bombs 0.3 @0", "R as the ball,"); }},
    {"R let go as the ball", 30, [](uint32_t since) { return r<false>(since, "select_bombs 0.3 @0", "and let go,"); }},
    {"Samus again", 60, [](uint32_t since) {
        if (since == 2 || since == 5) hold("ball", since == 2);
        return since > 45 && (check(!is_ball(), "she is Samus again"), is_heard("close 0.2 @1", "her own gun tells of it only now"));
    }},
    {"R held for the scene", 60, [](uint32_t since) {
        if (since == 0) put({9782.9f, -3930.2f, 0});
        return since > 30 && r<true>(since - 31, "open 0.2 @0", "R held,");
    }},
    {"a scene", 900, [](uint32_t since) {
        if (since == 0) from = now, check(script::call("CurrentScenario.LaunchFirstTimeChozoStatuePresentation") && g_cutscenes.plays(), "a scene begins");
        if (since == 1) hold("r", true), from = now - 1;
        return since > 30 && !g_cutscenes.plays();
    }},
    {"after the scene", 60, [](uint32_t since) { return since > 40 && is_heard("close 0.2 @394, open 0.2 @396", "as it ends, with R still held, her gun is put away and readied again"); }},
    {"let go of", 30, [](uint32_t since) { return r<false>(since, "close 0.2 @0", "let go,"); }},
    {"another level", 900, [](uint32_t since) {
        if (!since) g_game->ask_for_scenario(String("c10_samus"), String("s010_area1"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        if (since < 120 || !is_in("s010_area1") || g_cutscenes.plays() || menu().m_state != CIngameMenu::kPlay) return false;
        return is_heard("", "after another level was loaded");
    }},
    {"R there", 30, [](uint32_t since) { return r<true>(since, "open 0.2 @0", "R held there,"); }},
};
const std::vector<Part>& parts() { return kParts; }
void each_step() { ++now; }

}  // namespace

int main() {
    on_sound_asked = [](const sound::Effect& what, const Vector3*, float, float) {
        const std::string file = what.file.c_str();
        for (const auto& [name, called] : {std::pair{"weapons/open_weapon_0", "open"}, {"weapons/close_weapon_0", "close"}, {"weapons/select_bombs", "select_bombs"}})
            if (file.starts_with(name)) asked.push_back({now - from, called, what.volume});
    };
    return play("missiles-heard", 4000, 28);
}
