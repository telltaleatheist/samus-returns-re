// The game itself, without a window, until a level's actors are in play and have stepped: the title's room as the game asks for it, or, with a level's and a
// scenario's name, that level without a player, which nothing in the game asks for yet. With a sub-area's number too, that one is entered then;
// with "player" Samus is asked for too, it says what is made of her, and unloads her;
// with "stopped" the loading is told to stop before it begins, as a script can, and there is no level.
// It prints what is in play; what isn't ported is named by the game on stderr. The dump is MSR_DUMP's; saves go into a folder that is made for this.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "app/run_game.h"
#include "game/camera/animated_camera.h"
#include "game/camera/camera_component.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/camera_animation.h"
#include "game/menus/main_menu_calls.h"
#include "game/reflection/class.h"
#include "game/script/report.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/actor_actions.h"
#include "game/world/animation_component.h"
#include "game/world/entity_lists.h"
#include "game/world/level_loading_steps.h"
#include "game/world/level_shapes.h"
#include "game/world/scenario.h"
#include "game/world/sub_areas.h"
#include "platform/fs/storages.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kEnter = 200, kLook = 280, kFrames = 400;
std::string level, scenario;
int sub_area = -1;
bool stopped = false, with_player = false, begun = false, passed = false;
float then = 0;

struct Counts { unsigned made = 0, in_play = 0, stepped = 0, parts = 0, parts_on_time = 0; };

Counts count() {
    Counts is;
    const EntityLists& lists = game_entities();
    if (!lists.m_scenario) return is;
    for (const EntityHandle& handle : lists.m_scenario->m_actors) {
        CEntity* const actor = handle.get();
        if (!actor) continue;
        ++is.made;
        if (actor->group != lists.m_scenario) continue;
        ++is.in_play;
        const auto& stepped = lists.m_stepped.m_entities;
        is.stepped += std::find(stepped.begin(), stepped.end(), actor) != stepped.end();
        for (const CComponent* const part : actor->parts) ++is.parts, is.parts_on_time += part->stepped_at > then;
    }
    return is;
}

// The parts that do nothing yet, of the actors in play: how many of each of the commonest.
void say_unported() {
    std::map<std::string, unsigned> of;
    const EntityLists& lists = game_entities();
    if (!lists.m_scenario) return;
    for (const EntityHandle& handle : lists.m_scenario->m_actors) {
        const CEntity* const actor = handle.get();
        if (!actor || actor->group != lists.m_scenario) continue;
        for (const CComponent* const part : actor->parts)
            if (dynamic_cast<const UnportedComponent*>(part)) ++of[part->settings ? part->settings->name.c_str() : "no name"];
    }
    std::vector<std::pair<unsigned, std::string>> most;
    for (const auto& [name, times] : of) most.emplace_back(times, name);
    std::sort(most.rbegin(), most.rend());
    std::printf("parts not ported yet:");
    for (size_t i = 0; i < most.size() && i < 8; ++i) std::printf(" %s %u", most[i].second.c_str(), most[i].first);
    std::printf("\n");
}

// Of the three players: who is there, on, in play, and who plays; how many of the parts do something.
bool say_players() {
    const EntityLists& lists = game_entities();
    int right = 0;
    for (const EntityHandle* const handle : {&lists.m_first_player, &lists.m_second_player, &lists.m_third_player}) {
        const CEntity* const one = handle->get();
        if (!one) return std::printf("a player is missing\n"), false;
        const bool plays = one == lists.m_player.get(), first = handle == &lists.m_first_player;
        const auto ported = std::count_if(one->parts.begin(), one->parts.end(), [](const CComponent* part) { return !dynamic_cast<const UnportedComponent*>(part); });
        std::printf("%s: %u parts, %d of them ported, %s, %s, %s, %u steps\n", one->name.c_str(), one->parts.size(), int(ported), one->on ? "on" : "off",
                    one->group ? "in the level" : "not in it", plays ? "plays" : "doesn't play", one->steps_taken);
        right += plays == first && one->on == first && one->group == lists.m_scenario && (one->steps_taken > 0) == first;
    }
    return right == 3;
}

// The title: seen as its file says, Samus, her ship and the planet in the action that a script gives them, the baby not there.
bool title_is_right(const CAnimatedCameraCtrl* mover) {
    const std::string file = mover ? mover->m_file.c_str() : "";
    const float factor = mover ? mover->m_enter_factor : 0;             // the menu gives 10; the room's own script plays the same file with 4
    std::printf("  seen through %s, factor %g\n", file.c_str(), double(factor));
    bool right = file == kOutsideCamera.file && factor == kOutsideCamera.into_factor;
    for (const char* const name : {"LE_Samus", "LE_Ship", "LE_Planet"}) {
        const CEntity* const one = game_entities().find(StringId(name));
        const CAnimationComponent* const part = one ? animation_of(*one) : nullptr;
        const Action* action = nullptr;
        for (const CAnimatedNode* const node : part && part->m_tree ? part->m_tree->m_animated : std::vector<CAnimatedNode*>{})
            if (node->m_runs && node->m_playing.m28) action = node->m_playing.m28;
        std::printf("  %s: %s\n", name, action ? action->name.c_str() : "no action");
        right = right && action && one->on;
    }
    const CEntity* const baby = game_entities().find(StringId("LE_Baby"));
    std::printf("  LE_Baby is %s\n", baby && baby->on ? "there" : "not there");
    return right && baby && !baby->on;
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (!level.empty() && frame == kAsk) {
        if (with_player) begun = script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame");   // without it she has no energy, and dies
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String(level.c_str()), String(scenario.c_str()), String(with_player ? "StartPoint0" : ""), StringId(with_player ? "samus" : ""), 0, String(""), String(""));
        game.m_skip_recovery_once = true;       // the game would restart first
        game.m1378 = stopped;
    }
    if (sub_area >= 0 && frame == kEnter && g_sub_areas->begin() + sub_area < g_sub_areas->end()) {
        const Counts is = count();
        std::printf("of no sub-area: %u of %u actors in play\n", is.in_play, is.made);
        g_sub_areas->enter(g_sub_areas->begin()[sub_area], false);
    }
    if (frame == kLook) then = game_entities().game_time();
    if (frame == kFrames - 1) {
        const Counts is = count();
        std::printf("%u of %u actors in play, %u of them in the list of those that step, %u of their %u parts stepped in the last %u frames, %u colliders in the space\n",
                    is.in_play, is.made, is.stepped, is.parts_on_time, is.parts, kFrames - 1 - kLook, g_level_shapes ? unsigned(g_level_shapes->m_space.m_colliders.size()) : 0u);
        say_unported();
        bool there = true;                      // the sub-area's packs, but for the twins, which have done their work
        if (g_sub_areas->now()) {
            uint32_t packs = 0;
            for (const StringId& pack : g_sub_areas->loaded().m_packs)
                if (std::string(pack.c_str()).find("_discardables") == std::string::npos) ++packs;
            there = packs && g_sub_areas->going().m_packs.empty() && g_sub_areas->coming().m_packs.empty();
            std::printf("the sub-area's packs: %u, and %u twins that are still used\n", packs, g_sub_areas->loaded().m_packs.size() - packs);
        }
        const CCameraComponent* const camera = game_camera(game_entities());
        const auto* const mover = camera ? dynamic_cast<const CAnimatedCameraCtrl*>(camera->first()) : nullptr;
        const bool moved = mover && mover->m_animation && mover->m_state == CAnimatedCameraCtrl::kPlaying;
        std::printf("the camera is %s\n", moved ? "moved by a file" : "not moved by a file");
        if (moved) std::printf("  %.2f of %.2f seconds\n", double(mover->m_file_time), double(mover->m_animation->m_seconds));
        passed = stopped ? !game_entities().m_scenario : level.empty() ? is.made == 4 && is.in_play == 4 && is.stepped == 4 && is.parts_on_time && moved : is.in_play > 0;
        passed = passed && there;
        if (level.empty()) passed = title_is_right(mover) && passed;
        if (with_player) {
            passed = say_players() && there && begun;
            unload_players();                   // as the end of the run does
            const EntityLists& lists = game_entities();
            const bool gone = !lists.m_first_player.get() && !lists.m_second_player.get() && !lists.m_third_player.get() && !lists.m_player.get();
            std::printf("unloaded, the players are %s\n", gone ? "gone" : "still there");
            passed = passed && gone;
        }
    }
}

}  // namespace

// The run asks this one each step what is pressed; here it looks instead.
msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput&) { at_step(frame); }

int main(int argc, char** argv) {
    if (argc > 2) level = argv[1], scenario = argv[2];
    if (argc > 3) stopped = std::string(argv[3]) == "stopped", with_player = std::string(argv[3]) == "player", sub_area = stopped || with_player ? -1 : std::atoi(argv[3]);
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-level-in-play-" + std::to_string(std::random_device()()));
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        build_classes();
        if (!files->sets_read || !load_tunables(files->devices)) return std::fprintf(stderr, "the dump's files can't be read\n"), 1;
        std::set<std::string> said;
        script::on_report = [&said](const script::Report& report) {
            if (said.insert(report.name).second) std::fprintf(stderr, "Of the scripts, kind %d: %s %s\n", report.kind, report.name.c_str(), report.detail.c_str());
        };
        PcInput input{ControlSettings{}};
        MadeUpInput looks{{}};
        run_game(kFrames, input, *files, nullptr, &looks);
        script::on_report = {};
    }
    std::filesystem::remove_all(folder);
    return passed ? 0 : 1;
}
