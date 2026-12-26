// The game itself, without a window, in the first level, as a new game begins it. Samus loses her last energy to spikes, plays her end, the world stands still after half a second,
// and after four she stands at the beginning again, with what the new game gave her. Then the level's script makes a checkpoint further on, and she dies once more: she is back there with
// the energy, the items and what the blackboard had then, and what came after it is gone. Both times she hears the stick again.
// It prints what is so on the way. The dump is MSR_DUMP's; saves go into a folder made for this.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>

#include "app/run_game.h"
#include "check.h"
#include "game/camera/camera_component.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/input/inputs.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/animation_component.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading.h"
#include "game/world/player_life.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"
#include "game/world/start_point.h"
#include "game/world/trigger_component.h"
#include "platform/fs/storages.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kFrames = 1100;
int right = 0, wrong = 0;
std::string wrong_ones;

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
    if (!good) wrong_ones += "WRONG: " + what + "\n";
}

std::string actions_of(const CEntity& samus) {
    std::string all;
    if (const CAnimationComponent* const its = animation_of(samus); its && its->m_tree)
        for (const CAnimatedNode* const node : its->m_tree->m_animated)
            if (node->m_runs && node->m_playing.m28) all += (all.empty() ? "" : " ") + std::string(node->m_playing.m28->name.c_str());
    return all;
}

float far(const Vector3& a, const Vector3& b) { return std::hypot(a.x - b.x, a.y - b.y); }

const StringId kBall("ITEM_MORPH_BALL"), kLife("ITEM_CURRENT_LIFE"), kMark("ProbeWasHere");

void push_stick(CEntity& samus, float x) {
    for (const uint64_t key : {kInputStickX, kInputStickXFull}) dynamic_cast<CInputComponent*>(samus.way(Way::kInput))->m_listener.take({key, InputEvent::kHeld, 0.0f, x});
}

// One death and the way back from it.
struct Death {
    const char* name;
    uint32_t died = 0, back = 0;
    Vector3 lies{0, 0, 0}, stands{0, 0, 0};
    bool moved_late = false;

    // True once she has shown that all is well again.
    bool watch(uint32_t frame, CEntity& samus, float wanted_life, bool has_ball, const char* wanted_start) {
        auto& hers = *dynamic_cast<CPlayerLifeComponent*>(samus.way(Way::kLife));
        auto& moves = *dynamic_cast<CSamusMovement*>(samus.way(Way::kSamusMovement));
        const auto& items = *dynamic_cast<const CInventoryComponent*>(samus.way(Way::kInventory));
        GameObject& game = *g_game;
        const std::string of = std::string(name) + ": ";
        const Vector3 at = samus.place.place();
        if (!died) {
            if (!hers.is_dead()) return false;
            died = frame;
            std::printf("%u: %s, she dies at %.1f %.1f, \"%s\"\n", frame, name, double(at.x), double(at.y), actions_of(samus).c_str());
            check(moves.m_moves_as == MovesAs::kDead && hers.m_cannot_be_hurt && hers.m_life == 0, of + "she has no energy, moves as the dead do, and nothing hurts her");
            check(game.m_board.has_section(section_of_level()), of + "the blackboard has a section for the level");
        }
        const uint32_t since = frame - died;
        if (since == 2) std::printf("%u: \"%s\"\n", frame, actions_of(samus).c_str()), check(actions_of(samus).find(hers.m_death_action.c_str()) != std::string::npos && !hers.m_death_action.empty(), of + "she plays her end");
        if (!back) {
            if (since == 20) lies = at;
            if (since > 20 && hers.is_dead() && far(at, lies) != 0) moved_late = true;
            if (hers.is_dead()) {
                if (since > 300) check(false, of + "she comes back"), back = frame;
                return false;
            }
            back = frame;
            std::printf("%u: %u steps later she lives, at %.1f %.1f\n", frame, since, double(at.x), double(at.y));
            check(since >= 120 && since <= 135, of + "that takes as long as the original's end");
            check(!moved_late, of + "from half a second on the world stood still");
        }
        const uint32_t after = frame - back;
        if (after == 20) {
            const CEntity* const point = game_entities().m_scenario ? game_entities().m_scenario->find(StringId(wanted_start)) : nullptr;
            std::printf("%u: at %.1f %.1f, \"%s\", energy %.1f\n", frame, double(at.x), double(at.y), actions_of(samus).c_str(), double(hers.m_life));
            check(point && far(at, point->place.place()) < 60, of + "she is at the start point of the checkpoint, " + wanted_start);
            check(samus.group == game_entities().m_scenario && samus.on && game.m_mode->m_name == "INGAME", of + "in the level, and the game goes on");
            check(moves.m_moves_as == MovesAs::kUsual && !hers.m_cannot_be_hurt && actions_of(samus).find("relax") != std::string::npos, of + "she stands and moves as usual, and can be hurt again");
            check(hers.m_life == wanted_life && items.amount(kLife) == wanted_life, of + "she has the energy that she had there");
            check(items.has(kBall) == has_ball, of + (has_ball ? "and the item that she had" : "and an item that she got later is gone"));
            stands = at;
        }
        if (after > 25 && after < 60)
            push_stick(samus, 1);
        if (after == 60) check(at.x - stands.x > 100, of + "she runs as the stick says");
        return after >= 80;
    }
} first{"first death"}, second{"second death"};

// Between two walls with spikes of the first level, with so little energy that they end her. She steers to the left ones as she falls.
void fall_into_spikes(CEntity& samus, uint32_t step) {
    push_stick(samus, -1);
    if (step) return;
    struct Open : CTriggerComponent {
        using CTriggerComponent::middle;
    };
    CEntity* const spikes = game_entities().m_scenario->find(StringId("TG_SP_Spikes_003"));
    auto* const trigger = spikes ? dynamic_cast<CTriggerComponent*>(spikes->way(Way::kTrigger)) : nullptr;
    if (!trigger) return check(false, "the spikes are there");
    dynamic_cast<CPlayerLifeComponent*>(samus.way(Way::kLife))->set_life(5, true);
    const Vector2 middle = (trigger->*(&Open::middle))();
    samus.put_at({middle.x, middle.y, samus.place.place().z});
}

// The start point that is the nearest to her but the first one.
std::string nearest_start(const CEntity& samus) {
    std::string name;
    float least = 1e30f;
    for (const EntityPointer& each : game_entities().m_scenario->m_inside)
        if (const CEntity* const one = each.get(); one && one->part(StringId("STARTPOINT")))
            if (const float away = far(one->place.place(), samus.place.place()); away < least) least = away, name = one->name.c_str();
    return name;
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    // As Init.CreateNewGameData does, less the profile. That the level is asked for here, and not by the title's menu, is this test's own way.
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        String start("");
        check(game.m_checkpoint_board.get(StringId("PLAYER").hash(), StringId("StartPoint"), &start) && start == "StartPoint0" && game.m_saved_board.has_section(StringId("PLAYER").hash()),
              "it is the first checkpoint, and the first save");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    CEntity* const samus = frame >= kPut ? game_entities().m_player.get() : nullptr;
    if (!samus || !samus->way(Way::kSamusMovement)) return;
    static uint32_t next = 0;                        // the frame of the second part
    static std::string start;
    if (frame == kPut) {
        script::call("Game.SetItemAmount", {"Samus", kBall.c_str(), 1.0f});
        game.m_board.set(section_of_level(), kMark, true);
    }
    if (!next && !first.died) fall_into_spikes(*samus, frame - kPut);
    if (!next && first.watch(frame, *samus, 99, false, "StartPoint0")) {
        next = frame;
        bool mark = false;
        check(!game.m_board.get(section_of_level(), kMark, &mark), "what the level's section got after the checkpoint is gone");
        script::call("Game.SetItemAmount", {"Samus", kBall.c_str(), 1.0f});
        game.m_board.set(section_of_level(), kMark, true);
        dynamic_cast<CPlayerLifeComponent*>(samus->way(Way::kLife))->set_life(40, true);
        const CEntity* const there = game_entities().m_scenario->find(StringId("ST_SaveStation_004"));
        if (!there) return check(false, "a save station of the level is there");
        samus->put_at(there->place.place());
        start = nearest_start(*samus);
        script::call("Game.SaveGame", {"checkpoint", "AProbe", "", true});
        String kept("");
        game.m_checkpoint_board.get(StringId("PLAYER").hash(), StringId("StartPoint"), &kept);
        std::printf("%u: a checkpoint at %s\n", frame, kept.c_str());
        check(start == kept.c_str() && start != "StartPoint0", "a checkpoint without a start point takes the nearest one");
        script::call("Game.SaveGame", {"checkpoint", "AProbe", "StartPoint0", false});
        game.m_checkpoint_board.get(StringId("PLAYER").hash(), StringId("StartPoint"), &kept);
        check(start == kept.c_str(), "one more of the same name changes nothing");
    }
    if (next && !second.died && frame >= next + 5) fall_into_spikes(*samus, frame - next - 5);
    static bool done = false;
    if (next && !done && second.watch(frame, *samus, 40, true, start.c_str())) {
        bool mark = false;
        check(game.m_board.get(section_of_level(), kMark, &mark) && mark, "what the level's section had at the checkpoint is there");
        done = true;
    }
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
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-samus-dies-" + std::to_string(std::random_device()()));
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        build_classes();
        if (!files->sets_read || !load_tunables(files->devices)) return std::fprintf(stderr, "the dump's files can't be read\n"), 1;
        PcInput input{ControlSettings{}};
        MadeUpInput looks{{}};
        run_game(kFrames, input, *files, nullptr, &looks);
    }
    std::filesystem::remove_all(folder);
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != 28 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 28 && !wrong ? 0 : 1;
}
