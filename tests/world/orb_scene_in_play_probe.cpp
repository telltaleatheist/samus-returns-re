// The game itself, without a window, in the upper west of Area 7: what the Diggernaut takes there. Samus breaks the door's shield with missiles and walks through; the level's script begins the cutscene, which is seen whole, and she stands where its
// last frame says. The sphere is gone from the map then, and she can walk on. She walks through the door again, and nothing comes; nor after a save and Continue. Then the scene is begun once more and skipped with START, in the middle of
// it. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "watched_scene.h"

#include "game/minimap/minimap.h"
#include "game/sound/game_sounds.h"

namespace {

constexpr const char *kLevel = "s070_area7", *kDoor = "Door012", *kShield = "LE_MissileShield_Door012", *kSaid = "ManicMinerBotStealOrbPlayed";
constexpr const char* kScene = "cutscenes/manicminerbotstealorb/takes/01/manicminerbotstealorb01.bmscu";
constexpr float kBefore = -8229, kY = 6900;           // on the door's left
constexpr float kEndX = -7392.5f, kEndY = 6910;      // of her C01_Master_SKN, by the last key in the file of her actor's animation

uint32_t begun = 0;                                  // how many cutscenes there were

void hold(const char* control, bool down) {
    const size_t which = size_t(std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& each) { return std::string(control) == each.name; }) - kControls.begin());
    press(gamepad_source(ControlSettings{}.buttons[which][0]), down);
}
void shoot(bool down) { hold("y", down); }
bool is_kept() {
    bool is = false;
    return g_game->m_board.get(StringId(kLevel).hash(), StringId(kSaid), &is) && is;
}
// The sign of the sphere: is it on the map?
bool is_on_map() {
    static const StringId kSphere("ITEM_FAKE_POWER_BOMB");
    for (const MinimapCell& each : g_minimap->m_shown->m_cells)
        if (each.m_square)
            for (const MinimapSign& sign : each.m_square->m_signs)
                if (sign.m_text == kSphere) return sign.m_is_shown;
    check(false, "the map has the sphere");
    return false;
}
// The three long sounds of the scene: the machine draws the sphere in, and drives away; the sand comes down.
int long_sounds() {
    int all = 0;
    for (const char* const each : {"actors/manicminer/mm_vacuum_loop.wav", "actors/manicminer/mminer_follow_loop.wav", "cutscenes/gammaintro/gamma_rumble_loop.wav"}) all += sounds_heard_of(StringId(each)) > 0;
    return all;
}
void count_scenes() {
    static bool before = false;
    const bool now = g_cutscenes.plays();
    begun += now && !before;
    before = now;
}

bool level(uint32_t since) {
    if (!since) g_game->ask_for_scenario(String("c10_samus"), String(kLevel), String("ST_DEBUG_ManicMinerAbsorbption"), StringId("samus"), 0, String(""), String(""));
    if (since < 60 || g_game->m_scenario_is_loading || std::string(kLevel) != g_game->m_scenario.c_str() || !one_called(kDoor)) return false;
    script::call("Game.CurrentMinimapVisitAndScanAllCells");
    return true;
}

bool goes_through(uint32_t since) {
    static Watch scene;
    static int most_heard = 0;
    if (since == 60) save("before"), check(!is_kept() && is_on_map() && one_called(kShield), "before it the sphere is on the map, and the door has a shield for missiles");
    hold("r", since > 60 && one_called(kShield) && !scene.began);
    if (since > 80 && !scene.began) push(1, 0), shoot(since % 16 < 8);
    if (!scene.began) {
        if (!g_cutscenes.plays()) return false;
        scene.began = since;
        shoot(false);
        check(std::string(kScene) == g_cutscenes.take().m_name.c_str() && is_kept(), "as she goes through the door the cutscene begins");
    }
    if (g_cutscenes.plays()) {
        scene.look(since);
        most_heard = std::max(most_heard, long_sounds());
        if ((since - scene.began) % 20 == 0) save("scene_" + std::to_string(1000 + since - scene.began));
        return false;
    }
    scene.take_ends(since);
    check(scene.is("the scene", {439}, {"01 samus 0-439", "01 manicminerbot 0-439", "01 sand 0-439", "01 statueorb 0-439"}), "it is seen whole: Samus, the machine, the sphere and the sand");
    check(most_heard == 3, "the machine and the sand are heard");
    check(stands_at(kEndX, kEndY), "she stands where it ends");
    return true;
}

bool goes_back(uint32_t since) {
    static float from = 0;
    if (since == 100) save("after"), from = at().x, check(!is_on_map() && !camera_plays() && !long_sounds(), "the sphere isn't on the map any more, the level's camera has her again, and nothing of the scene is heard");
    if (since > 100) push(since < 400 ? 1.0f : -1.0f, 0), shoot(since % 16 < 8);
    static float most = -1e9f;
    if (since == 399) most = at().x;
    if (since < 400 || at().x > kBefore) return false;
    shoot(false);
    return check(most > from + 300, "she can walk on, and back through the door"), true;
}

bool again(uint32_t since) {
    push(since < 300 ? 1.0f : 0.0f, 0), shoot(since < 300 && since % 16 < 8);
    if (since < 400) return false;
    return check(begun == 1 && at().x > -7700, "she goes through the door again, and nothing comes"), true;
}

bool saves(uint32_t since) {
    if (since < 60) return false;
    if (since == 60) check(g_game->save(String("AProbe"), String("[MANTAIN]"), true, {}), "the game is saved");
    if (since < 120) return false;
    return check(g_game->read_profile_file(String("profile0"), true) && g_game->go_on_from_save(), "and goes on from its files"), true;
}

bool after_continue(uint32_t since) {
    static uint32_t there = 0;
    if (since < 100 || g_game->m_scenario_is_loading) return false;
    if (!there) there = since, std::printf("  after Continue in %s at %.1f %.1f\n", g_game->m_scenario.c_str(), double(at().x), double(at().y)), put({kBefore, kY, 0});
    const uint32_t now = since - there;
    if (now > 60) push(1, 0), shoot(now % 16 < 8);
    if (now < 400) return false;
    shoot(false);
    return check(std::string(kLevel) == g_game->m_scenario.c_str() && is_kept() && begun == 1 && !is_on_map() && at().x > -7700, "after Continue she goes through the door, and nothing comes"), true;
}

bool skipped(uint32_t since) {
    static uint32_t over = 0;
    if (since == 60) script::call("CurrentScenario.LaunchManicMinerBotStealOrb");
    press(SDL_GAMEPAD_BUTTON_START, since == 220 || since == 221 || since == 240 || since == 241);
    if (since > 65 && !over && !g_cutscenes.plays()) over = since;
    if (!over || since < over + 60) return false;
    std::printf("  skipped after %u, at %.1f %.1f\n", over - 60, double(at().x), double(at().y));
    save("skipped");
    return check(over > 240 && over < 320 && stands_at(kEndX, kEndY) && !camera_plays() && !g_game->m_first_fade.m_is_out, "seen once it can be skipped, and leaves her at the same place"), true;
}

const std::vector<Part> kParts = {{"to Area 7", 900, level}, {"goes through", 1200, goes_through}, {"goes back", 1200, goes_back}, {"again", 500, again}, {"saves", 200, saves}, {"after Continue", 1500, after_continue}, {"skipped", 600, skipped}};
const std::vector<Part>& parts() { return kParts; }
void each_step() { life().set_life(life().most(), false), count_scenes(); }

}  // namespace

int main() { return play("orb-scene", 6500, 1 + 5 + 2 + 1 + 2 + 1 + 1); }
