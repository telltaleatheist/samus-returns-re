// The game itself, without a window, in Area 3: how Samus meets the Diggernaut for the first time. She pulls a plate off the wall with the Grapple Beam, and the machine breaks through beside it. The cutscene is begun by the level's
// script, is seen whole, and its last frame says where she stands. The room's music goes on until she leaves by the way that was behind the rock. Then, with the level loaded again, the rock and the plate
// are gone; and the scene, begun once more, is skipped with START, in the middle of its last part, and leaves her on the floor where it ends. Where that is was worked out from the files alone. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "watched_scene.h"

#include <set>

#include "game/sound/game_sounds.h"

struct msr::sound::StreamPlayerLook {
    static std::set<std::string> open(const StreamPlayer& of) {
        std::set<std::string> all;
        for (const auto& each : of.m_streams)
            if (of.goes(each) && *each.name.c_str()) all.insert(each.name.c_str());
        return all;
    }
};

namespace {

constexpr const char *kLevel = "s033_area3b", *kPlate = "LE_GrappleDest_002", *kRock = "LE_ManicMinerDemolish", *kMachine = "LE_ManicMiner";
constexpr const char* kScene = "cutscenes/intromanicminerbotarea3/takes/01/intromanicminerbotarea301.bmscu";

void hold(const char* control, bool down) {
    const size_t which = size_t(std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& each) { return std::string(control) == each.name; }) - kControls.begin());
    press(gamepad_source(ControlSettings{}.buttons[which][0]), down);
}
bool is_off(const char* name) {
    const CEntity* const its = one_called(name);
    return !its || !its->on;
}
bool both_off() { return is_off(kRock) && is_off(kMachine); }
std::string music() {
    std::string all;
    for (const std::string& each : sound::StreamPlayerLook::open(g_sounds->streams()))
        if (each.starts_with("streams/music/")) all += (all.empty() ? "" : " ") + each;
    return all;
}
bool is_there(uint32_t since) {
    if (!since) g_game->ask_for_scenario(String("c10_samus"), String(kLevel), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
    return since >= 60 && !g_game->m_scenario_is_loading && std::string(kLevel) == g_game->m_scenario.c_str() && one_called("Door011");
}

std::string before;                                  // the room's music

bool level(uint32_t since) {
    if (!is_there(since)) return false;
    script::call("Game.SetItemAmount", {"Samus", "ITEM_WEAPON_GRAPPLE_BEAM", 1.0f});
    put({1700, 700, 0});
    return true;
}

bool pulls(uint32_t since) {
    static Watch scene;
    if (since == 100) before = music(), save("before"), check(one_called(kPlate)->on && one_called(kRock)->on && one_called(kMachine)->on, "the plate, the rock and what is in it are there");
    if (since == 100) hold("l", true);
    if (since > 101 && !scene.began) push(since < 180 ? 1.0f : -1.0f, 0);
    if (since == 140) hold("y", true);
    if (since == 175) save("holds");
    if (!scene.began) {
        if (!g_cutscenes.plays()) return false;
        scene.began = since;
        check(since > 180 && std::string(kScene) == g_cutscenes.take().m_name.c_str() && is_off(kPlate) && both_off(), "as the plate comes off the cutscene begins, and the level's own rock and machine are gone");
    }
    if (g_cutscenes.plays()) {
        scene.look(since);
        if ((since - scene.began) % 20 == 0) save("scene_" + std::to_string(1000 + since - scene.began));
        return false;
    }
    scene.take_ends(since);
    hold("y", false), hold("l", false);
    check(scene.is("the scene", {530}, {"01 demolish 0-530", "01 manicminerbot 0-530", "01 samus 75-530"}), "it is seen whole: the rock, the machine, and Samus from frame 75 on");
    check(stands_at(2196.2f, 709.7f), "she stands where it ends");
    return true;
}

bool leaves(uint32_t since) {
    static std::string after;
    if (since == 100) save("after"), after = music(), std::printf("  music: before %s, after %s\n", before.c_str(), after.c_str());
    if (since == 100) check(!before.empty() && after == before && !camera_plays(), "the level's camera has her again, and the room's music goes on");
    if (since > 100) push(1, 0);
    if (since % 100 == 0) save("walks_" + std::to_string(1000 + since));
    press(gamepad_source(ControlSettings{}.buttons[3][0]), since > 100 && since % 16 < 8);
    if (at().x < 4300) return false;
    static uint32_t out = 0;
    if (!out) out = since;
    if (since < out + 200) return push(0, 0), false;
    press(gamepad_source(ControlSettings{}.buttons[3][0]), false);
    return check(music() != after && !music().empty(), "she walks to the right through where the rock was and out by the door, and the music is another"), true;
}

bool comes_again(uint32_t since) {
    static bool away = false;
    static uint32_t back = 0;
    if (!away) {
        if (!since) g_game->ask_for_scenario(String("c10_samus"), String("s030_area3"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        if (since < 60 || g_game->m_scenario_is_loading || std::string("s030_area3") != g_game->m_scenario.c_str()) return false;
        away = true, back = since;
    }
    if (!is_there(since - back)) return false;
    put({1700, 700, 0});
    return true;
}

bool skipped(uint32_t since) {
    static uint32_t over = 0;
    if (since == 100) save("again"), check(is_off(kPlate) && both_off(), "with the level loaded again the plate and the rock are still gone");
    if (since == 101) script::call("CurrentScenario.LaunchMinerBotDemolishCutscene");
    press(SDL_GAMEPAD_BUTTON_START, since == 160 || since == 161 || since == 180 || since == 181);
    if (since > 105 && !over && !g_cutscenes.plays()) over = since;
    if (!over || since < over + 60) return false;
    std::printf("  skipped after %u, at %.1f %.1f\n", over - 101, double(at().x), double(at().y));
    save("skipped");
    return check(over > 180 && over < 260 && stands_at(2196.2f, 709.7f) && !camera_plays() && !g_game->m_first_fade.m_is_out, "seen once it can be skipped, and leaves her on the floor at the same place"), true;
}

const std::vector<Part> kParts = {{"to Area 3", 900, level}, {"pulls", 1000, pulls}, {"leaves", 900, leaves}, {"comes again", 1800, comes_again}, {"skipped", 500, skipped}};
const std::vector<Part>& parts() { return kParts; }
void each_step() { life().set_life(life().most(), false); }

}  // namespace

int main() { return play("digger-seen", 5000, 1 + 2 + 2 + 2 + 2); }
