// The game itself, without a window, in Area 2, with two Super Missiles given to her. A block that only they break: a missile takes the scenery off it, no more, and a Super Missile breaks it for
// good. A door with their shield: a missile bounces off, a Super Missile breaks it. With the last one gone the missiles are the ones readied. The dump is MSR_DUMP's; saves go into a folder made for this.
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>

#include "app/run_game.h"
#include "game/combat/guns.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/blocks.h"
#include "game/world/entity_lists.h"
#include "game/world/gun_component.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading.h"
#include "game/world/scenario.h"
#include "game/world/start_point.h"
#include "platform/fs/storages.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kBlock = kPut, kDoor = kBlock + 280, kAgain = kDoor + 280, kThere = kAgain + 100, kSteps = kThere + 60;
int right = 0, wrong = 0;
std::string wrong_ones;

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
    if (!good) wrong_ones += "WRONG: " + what + "\n";
}

// What a player's button does: pressed, held, released.
void press(CEntity& samus, uint64_t key, uint32_t since, uint32_t last = 2) {
    if (auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput)); input && since <= last)
        input->m_listener.take({key, since == 0 ? InputEvent::kPressed : since == last ? InputEvent::kReleased : InputEvent::kHeld, 0.0f, 1.0f});
}

constexpr uint32_t kStands = 30, kSettles = 60, kPart = 100;
constexpr Vector3 kBeforeBlock{-13600, -2050, 0}, kBeforeDoor{-11900, 6650, 0};
const char *const kShield = "LE_Shield_Door012", *const kLeft = "ITEM_WEAPON_SUPER_MISSILE_CURRENT", *const kMissiles = "ITEM_WEAPON_MISSILE_CURRENT";

CGunComponent& guns_of(const CEntity& samus) { return *static_cast<CGunComponent*>(samus.way(Way::kGun)); }
CInventoryComponent& items_of(const CEntity& samus) { return *static_cast<CInventoryComponent*>(samus.way(Way::kInventory)); }
bool is_chosen(const CEntity& samus, const char* name) { return guns_of(samus).m_second->m_name == StringId(name); }

// Who was put into the level under this name, or null once it is gone.
CEntity* one_called(const char* name) {
    const auto* const level = static_cast<const Scenario*>(game_entities().m_scenario);
    if (level)
        for (const EntityHandle& each : level->m_actors)
            if (each.get() && each.get()->name == StringId(name) && !each.get()->is_going) return each.get();
    return nullptr;
}

const Block* the_block() {
    for (const auto& group : g_level_blocks->m_groups)
        for (const Block& each : group->m_blocks)
            if (each.m_kind == BlockKind::kSuperMissile) return &each;
    return nullptr;
}

// She stands there and aims to the right, or a little up. The first shot is a missile, the second one a Super Missile, for which the button for the next gun is pressed while R is held.
void shoots(uint32_t step, CEntity& samus, const Vector3& from, bool up) {
    if (step == 0 || step == kStands) return samus.put_at(ground_under(samus, from)), samus.place.take_angles({0, 1.5707964f, 0});   // twice: into another sub-area she runs a little way
    if (step < kSettles || step >= kSettles + 2 * kPart) return;
    const uint32_t since = (step - kSettles) % kPart;
    press(samus, kInputR, since, 40);
    if (up && since < 40)
        for (const auto& [key, value] : {std::pair{kInputL, 1.0f}, {kInputStickX, 0.95f}, {kInputStickXFull, 0.95f}, {kInputStickY, 0.31f}, {kInputStickYFull, 0.31f}})
            static_cast<CInputComponent*>(samus.way(Way::kInput))->m_listener.take({key, since == 0 ? InputEvent::kPressed : InputEvent::kHeld, 0.0f, value});
    if (step >= kSettles + kPart) press(samus, kInputR3, since - 5);
    press(samus, kInputY, since - 15);
}

void at_block(uint32_t step, CEntity& samus) {
    const Block* const block = the_block();
    static float missiles = 0;
    if (step == kSettles - 1) {
        missiles = items_of(samus).amount(StringId(kMissiles));
        check(block && block->m_group->m_on && block->m_state == BlockState::kCovered, "a block that only Super Missiles break is there, behind scenery");
    }
    if (step == kSettles + kPart - 1) {
        check(items_of(samus).amount(StringId(kMissiles)) == missiles - 1 && block->m_state == BlockState::kStanding, "a missile takes the scenery off it, and it holds");
        check(is_chosen(samus, "Missile"), "the missiles are the ones readied");
    }
    if (step == kSettles + kPart + 14) check(is_chosen(samus, "SuperMissile") && guns_of(samus).uses_second(), "with the button for the next gun the Super Missiles are");
    if (step == kSettles + 2 * kPart - 1) {
        check(items_of(samus).amount(StringId(kLeft)) == 1 && items_of(samus).amount(StringId(kMissiles)) == missiles - 1, "one of the two is fired, and no missile");
        check(block->m_state == BlockState::kBroken, "and it breaks the block");
        guns_of(samus).select_second(StringId("Missile"));
    }
}

void at_door(uint32_t step, CEntity& samus) {
    if (step == kSettles - 1) check(one_called(kShield) && one_called("Door012"), "a door has a shield for Super Missiles");
    if (step == kSettles + kPart - 1) {
        const CEntity* const shield = one_called(kShield);
        check(shield && shield->seconds_left < 0, "a missile does it no harm");
    }
    if (step == kSettles + 2 * kPart - 1) {
        check(!one_called(kShield) && one_called("Door012"), "a Super Missile breaks it, and the door is there without it");
        check(items_of(samus).amount(StringId(kLeft)) == 0 && is_chosen(samus, "Missile"), "that was the last one, and the missiles are the ones readied again");
    }
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    const auto asks = [&game] { game.ask_for_scenario(String("c10_samus"), String("s020_area2"), String("StartPoint0"), StringId("samus"), 0, String(""), String("")); };
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        game.ask_for_mode(String("INGAME"));
        asks();
        game.m_skip_recovery_once = true;       // the game would restart first
    }
    if (frame == kAgain) keep_level_blocks(g_game->m_board, section_of_level()), asks();   // as an elevator does
    CEntity* const samus = frame >= kPut ? game_entities().m_player.get() : nullptr;
    if (!samus) return;
    if (frame == kPut) {
        for (const char* const each : {"ITEM_WEAPON_SUPER_MISSILE_MAX", kLeft}) items_of(*samus).set(StringId(each), 2);
        if (CEntity* const flier = one_called("Gullugg_012")) flier->turn(false);   // it would fly into her
    }
    if (frame < kDoor) shoots(frame - kBlock, *samus, kBeforeBlock, true), at_block(frame - kBlock, *samus);
    else if (frame < kAgain) shoots(frame - kDoor, *samus, kBeforeDoor, false), at_door(frame - kDoor, *samus);
    if (frame == kThere) samus->put_at(ground_under(*samus, kBeforeDoor));
    if (frame == kSteps - 2) check(!one_called(kShield) && one_called("Door012") && the_block()->m_state == BlockState::kBroken, "as the level is entered again both are still gone");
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
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-super-missiles-" + std::to_string(std::random_device()()));
    std::filesystem::remove_all(folder);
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
    constexpr int kChecks = 12;
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != kChecks || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == kChecks && !wrong ? 0 : 1;
}
