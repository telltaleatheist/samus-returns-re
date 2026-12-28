// The game itself, without a window: Samus goes by the Teleport Station of the first level. While it is the only one that she knows it can't be used. Once she knows that of Area 1 it asks, and at yes the whole map shows
// where she can go, chosen by the made-up gamepad's buttons, while the game stands still. By B she stays. By A she rides, comes out of the other one, and a checkpoint is kept there. The pool above it is drained first. She rides back, and what she broke for good is still broken.
#include "used_in_play.h"

#include "game/engine/game_clock.h"
#include "game/world/blocks.h"
#include "game/world/cutscene.h"
#include "game/world/hazardous_pool.h"
#include "game/world/teleporter_component.h"
#include "platform/system/close_request.h"
#include "upgrades/map_view.h"

// The clock goes on as soon as the game waits.
static uint64_t now_ns = 0;
extern "C" uint64_t SDLCALL msr_test_ticks() { return now_ns; }
extern "C" void SDLCALL msr_test_delay(uint64_t ns) { now_ns += ns; }

namespace {

struct Station {
    const char *platform, *usable, *start, *level;
};
constexpr Station kUpper{"LE_Platform_Teleporter_00_01", "LE_Teleporter_00_01", "ST_Teleporter_00_01", "s000_surface"}, kLower{"LE_Platform_Teleporter_01_01", "LE_Teleporter_01_01", "ST_Teleporter_01_01", "s010_area1"};
constexpr const char* kThird = "LE_Teleporter_02_02";
constexpr float kEnergy = 57;

CTeleporterUsableComponent* usable_of(const Station& which) {
    const CEntity* const its = one_called(which.usable);
    return its ? dynamic_cast<CTeleporterUsableComponent*>(its->part(StringId("USABLE"))) : nullptr;
}
bool is_in(const Station& which) { return which.level == std::string(g_game->m_scenario.c_str()) && !g_game->m_scenario_is_loading && usable_of(which); }
const StationChoice& choice() { return g_map_view->choice(); }
bool asks() { return menu().m_message.m_is_open && !menu().m_message.m_is_moving && !menu().m_is_changing; }
bool is_free() { return menu().m_state == CIngameMenu::kPlay && !menu().m_is_changing && !dynamic_cast<CInputComponent*>(who().way(Way::kInput))->is_input_ignored(); }
void turn_stick(int way) {
    SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTX, Sint16(way * 32000));
    SDL_UpdateJoysticks();
}

// From beside it into its middle, until it has asked.
bool walks_into(uint32_t since, const Station& which) {
    static uint32_t asked = 0;
    const Vector3 its = one_called(which.usable)->place.place();
    if (!since) {                                    // beside it, but not in the pit that is around the lower one
        asked = 0;
        const auto ground = [&its](float beside) { return ground_under(who(), {its.x + beside, its.y + 200, 0}).y; };
        for (const float beside : {350.0f, -350.0f, 220.0f, -220.0f, 190.0f, -190.0f, 160.0f, -160.0f}) {
            if (std::fabs(ground(beside) - ground(0)) > 60) continue;
            std::printf("  she is put %.0f beside it\n", double(beside));
            put({its.x + beside, its.y + 200, 0}, beside > 0 ? -1 : 1);
            break;
        }
    }
    if (since > 60 && !menu().m_message.m_is_open && std::fabs(at().x - its.x) > 30) push(at().x < its.x ? 1 : -1, 0);
    if (asks() && !asked) asked = since;
    return asked && since > asked + 20;
}
// Yes, until the map is there to choose on.
bool says_yes(uint32_t since) {
    press_a(!choice().is_open() && since % 8 == 0 && asks());
    return choice().is_open();
}

Block* block_for_good(int which) {
    for (const auto& group : g_level_blocks->m_groups)
        for (Block& block : group->m_blocks)
            if ((block.m_kind == BlockKind::kSuperMissile || block.m_kind == BlockKind::kPowerBomb) && !which--) return &block;
    return nullptr;
}

bool rides(uint32_t since, const Station& from, const Station& to) {
    static uint32_t there = 0;
    if (!since) there = 0;
    press_a(since < 4);
    if (since == 60) save(std::string("teleporter_") + from.level + "_leaves"), save("teleporter_leaves");
    if (!is_in(to)) return false;
    if (!there) there = since;
    if (since < there + 2) return false;
    const CEntity* const its = one_called(to.usable);
    std::printf("  the other level is there after %u steps; she is at %.0f %.0f, the station at %.0f %.0f\n", since, double(at().x), double(at().y), double(its->place.place().x), double(its->place.place().y));
    check(std::fabs(at().x - its->place.place().x) < 60 && usable_of(to)->state() == CUsableComponent::kLeaves, "she comes out of the station there");
    check(life().m_life == kEnergy, "with the energy that she had");
    return true;
}
bool arrives(uint32_t since, const Station& where) {
    if (since == 40) save(std::string("teleporter_") + where.level + "_arrives");
    if (usable_of(where)->state() != CUsableComponent::kIdle || !is_free()) return false;
    check(usable_of(where)->was_found() && usable_of(where)->may_be_used(), "it lets her go after " + std::to_string(since) + " steps, and can be used again");
    check(kept_start() == where.start, "a checkpoint is kept there: " + kept_start());
    check(g_minimap->m_shown && g_minimap->m_shown->m_data.has(g_game->m_scenario) && g_minimap->m_last_column >= 0, "the map is the level's, and she is on it");
    return true;
}

float time_before = 0;

const std::vector<Part> kParts = {
    {"the pool drains", 300, [](uint32_t since) {
        auto* const pool = dynamic_cast<CHazarousPoolComponent*>(one_called("LE_HazarousPool")->part(StringId("HAZAROUSPOOL")));
        if (!since) {                                // beside the seal, as what is far from her doesn't step
            const Vector3 seal = one_called("LE_Platform_ChozoUnlockAreaDNA")->place.place();
            put({seal.x + 400, seal.y + 200, 0});
        }
        if (since == 60) pool->drain();              // by then the rooms around it are in play
        return pool->m_is_drained;
    }},
    {"the seal's cutscene", 60, [](uint32_t since) {
        const auto* const seal = dynamic_cast<const CUsableComponent*>(one_called("LE_ChozoUnlockAreaDNA")->part(StringId("USABLE")));
        if (!since) {
            check(!seal->was_found(), "the seal isn't found yet");
            g_plays_takes = false;
            script::call("Game.LaunchCutscene", {"cutscenes/introdnastatue/takes/01/introdnastatue01.bmscu"});
        }
        if (since < 5) return false;
        check(seal->was_found(), "it is once its cutscene was passed over, where an actor says so");
        return true;
    }},
    {"it is found", 60, [](uint32_t since) {
        if (since) return since > 40;
        life().set_life(kEnergy, true);
        check(!usable_of(kUpper)->was_found() && !usable_of(kUpper)->can_be_used(), "at first she doesn't know it");
        check(script::call("Game.OnTeleportApproached", {kUpper.usable}), "a script says that she is near");
        String level("");
        check(usable_of(kUpper)->was_found() && g_game->m_board.get(teleport_locations().hash(), StringId(kUpper.usable), &level) && level == kUpper.level, "it is found, and kept with its level: " + std::string(level.c_str()));
        return false;
    }},
    {"it can't be used", 200, [](uint32_t since) {
        walks_into(since, kUpper);
        if (menu().m_message.m_is_open) check(false, "as the only one it doesn't ask");
        if (since < 120) return false;
        check(std::fabs(at().x - one_called(kUpper.usable)->place.place().x) < 60 && usable_of(kUpper)->state() == CUsableComponent::kIdle && is_free(), "she stands in it, and as the only one it does nothing");
        return true;
    }},
    {"it asks", 400, [](uint32_t since) {
        if (!since) {                                // as she knows once she was in that level
            g_game->m_board.set(teleport_locations().hash(), StringId(kLower.usable), String(kLower.level));
            g_game->m_board.set(teleport_locations().hash(), StringId(kThird), String("s020_area2"));
            usable_of(kUpper)->player_is_reset(g_game->m_board);
            g_level_blocks->set_state(*block_for_good(0), BlockState::kBroken, false);
        }
        if (!walks_into(since, kUpper)) return false;
        check(menu().m_message.m_yes_function == "Usable.OnDialogAccepted", "with another one it asks");
        save("teleporter_asks");
        return true;
    }},
    {"yes", 200, [](uint32_t since) {
        if (!says_yes(since)) return false;
        check(choice().stations().size() == 2 && choice().chosen().name == kLower.usable && choice().chosen().level == kLower.level, "the whole map is there with the station of Area 1, one of two");
        check(g_minimap->m_shown->m_data.has(StringId(kLower.level)) && g_minimap->m_last_column < 0, "it is the map of Area 1, and she isn't on it");
        time_before = g_clock->m_total;
        return true;
    }},
    {"the stick", 60, [](uint32_t since) {
        turn_stick(since > 10 && since < 15 ? 1 : since > 25 && since < 30 ? -1 : 0);
        if (since == 5) save("teleporter_choice");
        if (since == 20) check(choice().chosen().name == kThird && g_minimap->m_shown->m_data.has(StringId("s020_area2")), "the stick goes to the next, on the map of its area"), save("teleporter_choice_next");
        if (since < 35) return false;
        check(choice().is_open() && choice().chosen().name == kLower.usable && g_clock->m_total == time_before, "and back again, while the game stands still");
        return true;
    }},
    {"back", 300, [](uint32_t since) {
        press_b(since < 4);
        if (since == 10) check(!choice().is_open() && g_minimap->m_shown->m_data.has(StringId(kUpper.level)) && g_minimap->m_last_column >= 0, "at B the map is hers again");
        if (since < 20 || !is_free() || usable_of(kUpper)->state() != CUsableComponent::kIdle) return false;
        check(is_in(kUpper), "and she stays, free after " + std::to_string(since) + " steps");
        return true;
    }},
    {"it asks again", 400, [](uint32_t since) { return walks_into(since, kUpper); }},
    {"yes again", 200, says_yes},
    {"it is let go", 10, [](uint32_t since) { return press_a(false), since > 6; }},
    {"she rides", 900, [](uint32_t since) { return rides(since, kUpper, kLower); }},
    {"she arrives", 500, [](uint32_t since) {
        press_a(false);
        if (!since) check(block_for_good(0) && block_for_good(0)->m_state != BlockState::kBroken, "the blocks of that level are whole");
        return arrives(since, kLower);
    }},
    {"it asks below", 400, [](uint32_t since) { return walks_into(since, kLower); }},
    {"yes below", 200, [](uint32_t since) {
        if (!says_yes(since)) return false;
        check(choice().stations().size() == 2 && choice().chosen().name == kUpper.usable && g_minimap->m_shown->m_data.has(StringId(kUpper.level)), "there the first level's station can be chosen");
        return true;
    }},
    {"it is let go below", 10, [](uint32_t since) { return press_a(false), since > 6; }},
    {"she rides back", 900, [](uint32_t since) { return rides(since, kLower, kUpper); }},
    {"she is back", 500, [](uint32_t since) {
        press_a(false);
        if (!since) {
            const Block *const one = block_for_good(0), *const other = block_for_good(1);
            check(one && other && one->m_state == BlockState::kBroken && other->m_state != BlockState::kBroken, "the block that was broken is, and the next one isn't");
        }
        return arrives(since, kUpper);
    }},
};

void each_step() {
    if (wrong) request_close();                      // what follows would only go wrong too
}

const std::vector<Part>& parts() { return kParts; }

}  // namespace

int main() { return play("teleporter-in-play", 2700, 27); }
