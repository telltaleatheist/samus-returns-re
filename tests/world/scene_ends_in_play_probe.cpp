// The game itself, without a window: cutscenes of the first level, most of which ours passes over. After each Samus, and the creature that an actor stands for, are where the actors end.
// Where that is was worked out from the files alone, by the last frame's animation and the model's joints, without the game's code.
#include "used_in_play.h"
#include "new_item_page.h"

#include "game/math/matrix.h"
#include "game/world/cutscene.h"
#include "game/world/spawn_point.h"

namespace { uint64_t now_ns = 0; }                   // one step after another, without a wait
extern "C" uint64_t msr_test_ticks() { return now_ns; }
extern "C" void msr_test_delay(uint64_t ns) { now_ns += ns; }

namespace {

struct Scene {
    const char *name, *file, *last;                  // its first take, and its last
    float x, y;                                      // of Samus's middle joint at the end
    const char* other = nullptr;                     // whom else an actor stands for; the creature that it made, if it is a spawn point
    float other_x = 0, other_y = 0;
    int other_begins = 0;                            // the frame in which that one begins what it does then
    const char* trigger = nullptr;                   // where it begins by itself
};
#define TAKE(cutscene, number) "cutscenes/" cutscene "/takes/" number "/" cutscene number ".bmscu"
constexpr Scene kScenes[] = {
    {"the lesson about the melee counter", TAKE("meleetuto", "01"), TAKE("meleetuto", "03"), 1568.8f, 1187, "Gullugg_002", 1410.4f, 1251.7f, 4},
    {"the first Chozo statue", TAKE("firstchozostatue", "01"), TAKE("firstchozostatue", "01"), 9782.8f, -3990.2f},
    {"the statue after it", TAKE("introspenergystatue", "01"), TAKE("introspenergystatue", "01"), 1022.5f, -5090.3f},
    {"the first larva", TAKE("intrometroidlarvasurface", "01"), TAKE("intrometroidlarvasurface", "01"), -1200.3f, -5689.5f},
    {"the first Alpha", TAKE("introalpha", "01"), TAKE("introalpha", "03"), -3281.9f, -10191.5f, "SP_Alpha_001", -2703, -9883.7f, 0, "TG_Intro_Alpha"},
    {"the Scan Pulse", TAKE("scaningpulse", "01"), TAKE("scaningpulse", "01"), -867.7f, -5090.3f, "LE_SpecialEnergy_Statue", -100, -5200},
};

// Where the middle of its body is in that frame of what it does now.
Vector3 joint_of(const CEntity& one, int frame) {
    const CAnimationComponent* const plays = animation_of(one);
    const Action* const action = plays ? plays->action_in("FullBody") : nullptr;
    Matrix joint = scale_matrix(1, 1, 1);
    if (!action || !plays->joint_in(float(frame) / 30, action, StringId("C01_Master_SKN"), &joint)) return one.place.place();
    return {joint.rows[0][3], joint.rows[1][3], joint.rows[2][3]};
}
CEntity* meant(const char* name) {
    CEntity* const its = one_called(name);
    const auto* const makes = its ? dynamic_cast<const CSpawnPointComponent*>(its->part(StringId("SPAWNPOINT"))) : nullptr;
    return makes ? makes->m_last.get() : its;
}
bool was_played(const char* take) {
    bool kept = false;
    return g_game->m_board.get(StringId("PlayedCutscenes").hash(), StringId(take), &kept) && kept;
}
bool is_near(const CEntity* one, float x, float y, int frame, float most, const std::string& what) {
    if (!one) return check(false, what + ": it is there"), false;
    const Vector3 joint = joint_of(*one, frame);
    std::printf("  %s: its middle is at %.1f %.1f, and should be at %.1f %.1f; it does %s\n", what.c_str(), double(joint.x), double(joint.y), double(x), double(y), actions_of(*one).c_str());
    return std::hypot(joint.x - x, joint.y - y) < most;
}

template <size_t kWhich> bool scene(uint32_t since) {
    constexpr Scene its = kScenes[kWhich];
    static uint32_t over = 0;
    const std::string name = its.name;
    if (!since && its.trigger) put(one_called(its.trigger)->place.place());
    else if (!since) put({its.x + (its.x > 0 ? -150.0f : 150.0f), its.y + 60, 0});
    static bool begun = false;
    const bool page = is_on_new_page(menu()), message = menu().m_message.m_is_open || page;   // that the scene before left
    if (!begun) SDL_SetJoystickVirtualButton(pad, SDL_GAMEPAD_BUTTON_EAST, message && !page && since % 8 < 4), SDL_SetJoystickVirtualButton(pad, SDL_GAMEPAD_BUTTON_SOUTH, new_page_is_read(menu()) && since % 8 < 4), SDL_UpdateJoysticks();
    if (!begun && since >= 90 && !message && !its.trigger && !was_played(its.last)) begun = true, script::call("Game.LaunchCutscene", {its.file}), g_cutscenes.step(1.0f / 30);   // before whoever it leaves moves on
    if (kWhich == 0) SDL_SetJoystickVirtualButton(pad, SDL_GAMEPAD_BUTTON_NORTH, g_cutscenes.plays() && since % 8 < 4), SDL_UpdateJoysticks();   // the lesson waits for a blow
    if (!over) {
        if (!was_played(its.last)) return false;
        over = since;
        check(is_near(&who(), its.x, its.y, 0, 1, name + ", Samus"), name + ": she stands where it ends");
        // The actor may lean to a side, and the other is only turned about its height: the lesson's Gullugg is 24 away by that, and flies 48 in the step in which the scene ends.
        if (its.other) check(is_near(meant(its.other), its.other_x, its.other_y, its.other_begins, kWhich == 0 ? 75 : 30, name + ", " + its.other), name + ": so does the other");
        check(static_cast<const CModelUpdaterComponent*>(who().way(Way::kModelUpdater))->m_visible && !g_cutscenes.plays(), name + ": she is seen, and no cutscene plays");
        return false;
    }
    if (since < over + 40) return false;
    std::printf("  40 steps later she is at %.1f %.1f, does %s\n", double(at().x), double(at().y), actions_of(who()).c_str());
    return true;
}
const std::vector<Part> kParts = {{"lesson", 500, scene<0>}, {"statue", 700, scene<1>}, {"energy", 700, scene<2>}, {"alpha", 800, scene<4>}, {"pulse", 300, scene<5>}, {"larva", 1700, scene<3>}};
const std::vector<Part>& parts() { return kParts; }
void each_step() {}

}  // namespace

int main() { return play("scene-ends-in-play", 3900, 1 + 6 * 2 + 3); }
