// The game itself, without a window, in a level that has an area with music: Samus is held in it, and the music asked for is the area's; out of it that is over. Then she is held at the
// placed sound farthest from there, which is asked for as the ear comes near, and ends as it goes. The dump is MSR_DUMP's; saves go into a folder made for this.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>

#include "app/run_game.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/area_components.h"
#include "game/world/entity_lists.h"
#include "game/world/movement.h"
#include "game/world/placed_sound.h"
#include "game/world/scenario.h"
#include "game/world/start_point.h"
#include "platform/fs/storages.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kHold = 90, kSteps = kPut + 5 * kHold;
int right = 0, wrong = 0;
std::string wrong_ones;

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
    if (!good) wrong_ones += "WRONG: " + what + "\n";
}

float far_apart(const Vector3& a, const Vector3& b) { return std::hypot(a.x - b.x, a.y - b.y); }
bool is_heard(const Vector3& at) {
    for (const AreaSound& each : g_area_loops)
        if (far_apart(each.m_at, at) < 1) return true;
    return false;
}

void next(uint32_t step, CEntity& samus) {
    static Vector3 start, music, sound;
    static int placed = 0, areas = 0, with_music = 0;
    static const CAreaMusicComponent* area = nullptr;
    if (step == 0) {
        start = samus.place.place();
        start.x -= 600;                                              // beside the elevator that she came by: put on its platform, she would ride it, and the camera with it
        for (const EntityHandle& handle : static_cast<const Scenario*>(game_entities().m_scenario)->m_actors) {
            if (!handle.get()) continue;
            for (const CEntity* const each = handle.get(); const CComponent* const part : each->parts) {
                const Vector3 at = each->place.place();
                if (const auto* const its = dynamic_cast<const CAreaMusicComponent*>(part)) ++with_music, area = its, music = at;
                if (dynamic_cast<const CAreaSoundComponent*>(part)) ++areas;
                if (!dynamic_cast<const CPositionalSoundComponent*>(part)) continue;
                if (!placed++ || far_apart(at, start) > far_apart(sound, start)) sound = at;
            }
        }
        std::printf("  %d placed sounds, %d areas with a sound, %d with music\n", placed, areas, with_music);
        check(placed && areas && with_music == 1, "the level's sounds and areas are there");
    }
    if (!area) return;
    const uint32_t part = step / kHold, since = step % kHold;
    samus.put_at(part == 1 ? music : part == 3 ? sound : start);
    dynamic_cast<CMovementComponent*>(samus.way(Way::kMovement))->set_speed({0, 0, 0});
    if (since != kHold - 1) return;
    std::printf("  the ear at %.0f, %.0f, %.0f, the music \"%s\", %zu sounds that repeat\n", double(g_ear.x), double(g_ear.y), double(g_ear.z), g_area_music.m_preset.c_str(), g_area_loops.size());
    const bool none = !*g_area_music.m_preset.c_str();
    if (part == 0) check(none, "outside no area has music"), check(!is_heard(sound), "the farthest sound isn't heard");
    if (part == 1) check(!none && std::string(g_area_music.m_preset.c_str()) == area->m_preset.c_str() && g_area_music.m_change == area->m_enter_change, "in it its music is asked for, with its change");
    if (part == 2) check(none, "out of it that is over");
    if (part == 3) check(is_heard(sound), "at the farthest sound it is heard");
    if (part == 4) check(!is_heard(sound), "away from it no longer");
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s050_area5"), String("ST_FromArea04"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;       // the game would restart first
    }
    if (CEntity* const samus = frame >= kPut ? game_entities().m_player.get() : nullptr) next(frame - kPut, *samus);
}

}  // namespace

// The run asks this one each step what is pressed; here it looks instead.
msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput&) { at_step(frame); }

int main() {
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-sounds-in-play-" + std::to_string(std::random_device()()));
    std::filesystem::create_directories(folder);
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        build_classes();
        if (!files->sets_read || !load_tunables(files->devices)) return std::fprintf(stderr, "the dump's files can't be read\n"), 1;
        PcInput input{ControlSettings{}};
        MadeUpInput looks{{}};
        run_game(kSteps, input, *files, nullptr, &looks);
    }
    std::filesystem::remove_all(folder);
    constexpr int kChecks = 8;
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != kChecks || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == kChecks && !wrong ? 0 : 1;
}
