// The game itself, without a window: Samus rides the elevator of the first level. She walks onto it, it goes down under her and asks; at no she walks off, at yes it takes her along, the map of the world shows
// where she is and how the elevator goes, and the next level comes. There she stands on its elevator with what she had, walks off, and rides back. The pool above the elevator is drained first, and stays away. After the first ride a checkpoint was kept, and a save goes on from there. A block that was broken for good stays broken all the while.
// Its pictures: asks, ride, arrival and rides_back.
#include "used_in_play.h"

#include "game/menus/widget_event.h"
#include "game/world/blocks.h"
#include "game/world/elevator_component.h"
#include "game/world/grab_component.h"
#include "game/world/hazardous_pool.h"
#include "upgrades/one_view.h"

namespace {

struct Elevator {
    const char *platform, *usable, *start, *level;
};
constexpr Elevator kUpper{"LE_Platform_Elevator_FromArea01", "LE_Elevator_FromArea01_down", "ST_FromArea01", "s000_surface"}, kLower{"LE_Platform_Elevator_FromArea00", "LE_Elevator_FromArea00_up", "ST_FromArea00", "s010_area1"};

const CElevatorUsableComponent* usable_of(const Elevator& which) {
    const CEntity* const its = one_called(which.usable);
    return its ? dynamic_cast<const CElevatorUsableComponent*>(its->part(StringId("USABLE"))) : nullptr;
}
const CWeightActivatedPlatformSmartObjectComponent* platform_of(const Elevator& which) {
    const CEntity* const its = one_called(which.platform);
    return its ? dynamic_cast<const CWeightActivatedPlatformSmartObjectComponent*>(its->part(StringId("SMARTOBJECT"))) : nullptr;
}
bool is_in(const Elevator& which) { return which.level == std::string(g_game->m_scenario.c_str()) && !g_game->m_scenario_is_loading && usable_of(which) && platform_of(which); }

// What she has, to be the same after a ride.
constexpr const char* kItems[] = {"ITEM_WEAPON_MISSILE_MAX", "ITEM_WEAPON_MISSILE_CURRENT", "ITEM_MORPH_BALL", "ITEM_WEAPON_CHARGE_BEAM", "ITEM_WEAPON_ICE_BEAM"};
constexpr float kHas[] = {27, 13, 1, 1, 0}, kEnergy = 57;
bool has_all() {
    bool all = life().m_life == kEnergy;
    for (size_t i = 0; i < std::size(kItems); ++i) all &= has(kItems[i]) == kHas[i];
    return all;
}
bool is_seen(const CDisplayObject* part) { return part && part->m_own.m_enabled && part->m_own.m_color.a > 0; }

// From beside it onto its middle, until it has asked.
bool walks_onto(uint32_t since, const Elevator& which) {
    const float to = one_called(which.usable)->place.place().x;
    static uint32_t asked = 0;
    if (!since) asked = 0;
    if (std::fabs(at().x - to) > 40 && !menu().m_message.m_is_open) push(at().x < to ? 1 : -1, 0);
    if (menu().m_message.m_is_open && !menu().m_message.m_is_moving && !menu().m_is_changing && !asked) asked = since;
    return asked && since > asked + 20;
}

// The light on the map, and whether all of the ride's screen was there.
struct Ride {
    float light = 0;
    uint32_t steps = 0, down = 0, up = 0;
    bool was_seen = true;
} ride;
void look_at_ride() {
    const CIngameMenu& its = menu();
    const CSprite *const light = its.m_elevator_light.get(), *const elevator = its.m_elevator.get();
    if (its.m_state != CIngameMenu::kRide || its.m_is_changing || !light) return;
    const float y = light->m_own.place_of_edge(Edge::kNear, Edge::kNear).y;
    if (ride.steps++) y > ride.light ? ++ride.down : ++ride.up;
    ride.light = y;
    ride.was_seen &= is_seen(light) && is_seen(elevator) && is_seen(its.m_samus_on_map.get()) && its.m_area && its.m_area->m_base->m_own.m_enabled;
}

// Where the elevator holds her, while it does and moves: the joint of its model that she goes along with.
struct Hold {
    uint32_t steps = 0;
    float off = 0, y = 0;
} hold;

void look_at_hold(const Elevator& which) {
    const CGrabComponent* const hers = grab_of(who());
    CEntity* const its = one_called(which.usable);
    CComponent* const model = its ? its->way(Way::kModelUpdater) : nullptr;
    DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
    if (!hers || hers->m_state != CGrabComponent::State::kIsHeld || !drawn || !grab_of(*its)->is_in_grab()) return;
    Matrix joint;
    drawn->joint_place(StringId("DC_Grab"), joint);
    const float y = joint.rows[1][3];
    if (std::exchange(hold.y, y) == y) return;           // it isn't moved while it is out of view
    ++hold.steps;
    hold.off = std::max(hold.off, std::hypot(joint.rows[0][3] - at().x, joint.rows[1][3] - at().y));
}

void check_hold(uint32_t least) {
    check(hold.steps > least && hold.off < 1, "she goes along with it for " + std::to_string(hold.steps) + " steps, at most " + std::to_string(hold.off) + " away from where it holds her");
}

// From yes until she stands in the other level.
bool rides(uint32_t since, const Elevator& from, const Elevator& to, const char* picture) {
    static bool deaf = false, was_locked = false;
    static float y = 0, moved = 0;
    static uint32_t there = 0;
    if (!since) hold = {}, ride = {}, deaf = was_locked = false, y = at().y, moved = 0, there = 0;
    press_a(since < 40 && since % 8 == 0 && menu().m_message.m_is_open);
    look_at_ride();
    if (is_in(from) && usable_of(from)->state() == CUsableComponent::kIsUsed) deaf |= dynamic_cast<CInputComponent*>(who().way(Way::kInput))->is_input_ignored();
    if (is_in(from)) look_at_hold(from);
    was_locked |= is_in(from) && g_minimap->m_is_locked;
    if (is_in(from)) moved = std::max(moved, std::fabs(at().y - y));
    if (since == 60 && picture) save(picture);
    if (since == 110 && picture) save((std::string(picture) + "_moves").c_str());
    if (!is_in(to)) return false;
    if (!there) there = since, std::printf("  the other level is there after %u steps; she had moved %.0f\n", since, double(moved));
    if (since < there + 2) return false;
    check_hold(60);
    check(moved > 600, "that is far out of sight");
    check(was_locked, "the map stays where the elevator is");
    check(deaf && ride.steps > 30 && ride.was_seen, "she can't leave it, and the map of the world shows it: " + std::to_string(ride.steps) + " steps");
    check(&from == &kUpper ? ride.down > ride.up * 5 : ride.up > ride.down * 5, "the light runs the way the elevator goes: " + std::to_string(ride.down) + " steps down, " + std::to_string(ride.up) + " up");
    return true;
}

// How many squares of each map she has been in.
std::vector<size_t> seen;
std::vector<size_t> squares_seen() {
    std::vector<size_t> all;
    for (const MinimapScenario& each : g_minimap->m_maps) all.push_back(size_t(std::ranges::count_if(each.m_cells, &MinimapCell::been_there)));
    return all;
}

// As it comes to rest she can go.
bool arrives(uint32_t since, const Elevator& where, const char* picture) {
    static bool showed_map = false;
    if (!since) {
        showed_map = false;
        hold = {};
        look_at_hold(where);                             // where its model is before it moves
        hold.steps = 0, hold.off = 0;
        const CEntity* const its = one_called(where.usable);
        std::printf("  she is at %.0f %.0f, the elevator at %.0f %.0f, in state %u\n", double(at().x), double(at().y), double(its->place.place().x), double(its->place.place().y), usable_of(where)->state());
        check(std::fabs(at().x - its->place.place().x) < 30 && usable_of(where)->state() == CUsableComponent::kLeaves && platform_of(where)->state() == CWeightActivatedPlatformSmartObjectComponent::kIsDown, "she arrives on the elevator there");
        check(has_all(), "with the energy, the missiles and the items that she had");
    }
    if (since) look_at_hold(where);
    showed_map |= menu().m_state == CIngameMenu::kRide;
    if (since == 60 && picture) save(picture);
    if (usable_of(where)->state() != CUsableComponent::kIdle || menu().m_state != CIngameMenu::kPlay || menu().m_is_changing || dynamic_cast<CInputComponent*>(who().way(Way::kInput))->is_input_ignored()) return false;
    check_hold(40);
    const float above = at().y - one_called(where.usable)->place.place().y;
    check(grab_of(who())->m_state == CGrabComponent::State::kNone && above > 100 && above < 200, "it lets her go, and she stands on it, " + std::to_string(above) + " above its place");
    check(showed_map, "the map of the world is there once more, then the HUD, and she can go after " + std::to_string(since) + " steps");
    check(!g_minimap->m_is_locked && g_minimap->m_shown && g_minimap->m_shown->m_data.has(g_game->m_scenario), "the map is the new level's, and goes with her");
    check(kept_start() == where.start, "a checkpoint is kept there: " + kept_start());
    return true;
}

bool walks_off(uint32_t since, const Elevator& which, float way) {
    push(way, 0);
    const float from = one_called(which.usable)->place.place().x;
    if (std::fabs(at().x - from) < 200 || platform_of(which)->state() != CWeightActivatedPlatformSmartObjectComponent::kIsUp) return false;
    check(true, "she walks off after " + std::to_string(since) + " steps, and it comes up");
    return true;
}

// The first super missile's or power bomb's block of the level that is there, or the one after it.
Block* block_for_good(int which) {
    for (const auto& group : g_level_blocks->m_groups)
        for (Block& block : group->m_blocks)
            if ((block.m_kind == BlockKind::kSuperMissile || block.m_kind == BlockKind::kPowerBomb) && !which--) return &block;
    return nullptr;
}
void check_blocks(const char* when) {
    const Block *const one = block_for_good(0), *const other = block_for_good(1);
    check(one && other && one->m_state == BlockState::kBroken && other->m_state != BlockState::kBroken, std::string("the block that was broken is, and the next one isn't, ") + when);
}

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
    {"beside it", 60, [](uint32_t since) {
        if (since) return since > 30;
        auto* const items = static_cast<CInventoryComponent*>(who().way(Way::kInventory));
        for (size_t i = 0; i < std::size(kItems); ++i) items->set(StringId(kItems[i]), kHas[i]);
        life().set_life(kEnergy, true);
        const Vector3 there = one_called(kUpper.platform)->place.place();
        std::printf("  the elevator is at %.0f %.0f\n", double(there.x), double(there.y));
        put({there.x + 250, there.y + 100, 0}, -1);
        return false;
    }},
    {"walks onto it", 300, [](uint32_t since) {
        if (!walks_onto(since, kUpper)) return false;
        check(menu().m_state == CIngameMenu::kRide && menu().m_message.m_yes_function == "Usable.OnDialogAccepted", "it asks, and the map of the world is there");
        check(is_seen(menu().m_windows.get()) && is_seen(menu().m_message.m_window.get()) && is_seen(menu().m_middle.get()), "both can be seen");
        const CDisplayObject& corner = *menu().m_message.m_pieces[MessageWindow::kTopRight].get();
        const Vector2 question = corner.m_own.place_of_edge(Edge::kOrigin, Edge::kOrigin);
        for (const ViewRect view : {ViewRect{0, 0, 1920, 1080}, ViewRect{60, 0, 1800, 1080}, ViewRect{0, 0, 1278, 720}, ViewRect{0, 100, 1440, 1080}}) {
            const ViewRect map = g_one_view->parts(view)[0].to;
            const float right = float(view.x) + float(view.width) / 2 + (question.x + corner.m_own.m_size.x - 0.5f) * 400 / 240 * float(view.height), top = float(view.y) + question.y * float(view.height);
            check(map.x + map.width <= view.x + view.width && map.y >= view.y && (float(map.x) > right || float(map.y + map.height) < top) && map.height * 5 > view.height,
                  "the map is clear of the question in a view of " + std::to_string(view.width) + " by " + std::to_string(view.height));
        }
        save("elevator_asks");
        return true;
    }},
    {"says no", 200, [](uint32_t since) {
        press_b(since < 40 && since % 8 == 0 && menu().m_message.m_is_open);
        if (menu().m_state != CIngameMenu::kPlay || menu().m_is_changing || usable_of(kUpper)->state() != CUsableComponent::kIdle) return false;
        check(is_in(kUpper) && !menu().m_elevator.get(), "at no she stays, and the HUD is there again after " + std::to_string(since) + " steps");
        return true;
    }},
    {"walks off", 200, [](uint32_t since) { return walks_off(since, kUpper, 1); }},
    {"walks onto it again", 300, [](uint32_t since) {
        if (Block* const block = since ? nullptr : block_for_good(0)) g_level_blocks->set_state(*block, BlockState::kBroken, false);
        return walks_onto(since, kUpper);
    }},
    {"rides down", 900, [](uint32_t since) { return rides(since, kUpper, kLower, "elevator_ride"); }},
    {"arrives", 500, [](uint32_t since) {
        if (!since) check(block_for_good(0) && block_for_good(0)->m_state != BlockState::kBroken, "the blocks of that level are whole");
        return arrives(since, kLower, "elevator_arrival");
    }},
    {"walks off below", 200, [](uint32_t since) { return walks_off(since, kLower, -1); }},
    {"walks onto it below", 300, [](uint32_t since) {
        if (!since) {                                // it is on a pillar, and she fell beside it
            const Vector3 there = one_called(kLower.platform)->place.place();
            put({there.x - 150, there.y + 200, 0});
        }
        return walks_onto(since, kLower);
    }},
    {"rides up", 900, [](uint32_t since) { return rides(since, kLower, kUpper, "elevator_rides_back"); }},
    {"arrives above", 500, [](uint32_t since) {
        if (!since) check_blocks("as she is back");
        return arrives(since, kUpper, nullptr);
    }},
    {"a save", 100, [](uint32_t since) {
        if (!since) {
            seen = squares_seen();
            check(g_game->save(String("AProbe"), String("[MANTAIN]"), true, {}), "the game is saved");
        }
        if (since < 60) return false;
        for (MinimapScenario& each : g_minimap->m_maps)
            for (MinimapCell& cell : each.m_cells) cell.m_state = 0;
        check(g_game->read_profile_file(String("profile0"), true) && g_game->go_on_from_save(), "and goes on from its files");
        return true;
    }},
    {"after Continue", 300, [](uint32_t since) {
        if (since < 100 || !is_in(kUpper)) return false;
        const CEntity* const start = one_called(kUpper.start);
        std::printf("  she is at %.0f %.0f, the start point at %.0f %.0f\n", double(at().x), double(at().y), double(start->place.place().x), double(start->place.place().y));
        check(std::hypot(start->place.place().x - at().x, start->place.place().y - at().y) < 100 && has_all(), "she stands at the elevator, with all of it");
        const std::vector<size_t> now = squares_seen();
        std::printf("  the map has %zu and %zu squares\n", now.at(0), now.at(1));
        check(now == seen && now[0] > 1 && now[1] > 0, "the map knows where she has been in both levels");
        check_blocks("after Continue");
        push(1, 0);
        return true;
    }},
};

void each_step() {}

const std::vector<Part>& parts() { return kParts; }

}  // namespace

int main() { return play("elevator-in-play", 4200, 41); }
