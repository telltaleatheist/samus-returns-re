// The game itself, without a window, in the first level with the player: the loading puts Samus at the start point on the ship and into the sub-area there.
// She stands with her model and its action "relax", the camera follows her by itself. She jumps when the button's messages reach her input part and lands again, runs down from the ship to the right while the test pushes the stick, stands again and gets another suit by the scripts' functions. She starts with what the game's own script gives a new game. Then the stick is pushed down and up: she crouches and stands up.
// Last the stick goes through her input part: she aims up, on a slant up and down as she runs, and down in a jump, and the camera looks there. With L held she aims freely, standing and crouching, and lowers the gun after it.
// Then she runs on to the right, jumping where she can't go on, into the next sub-area.
// She runs on through it, past the place of the rock pile that the level's script takes away, to two blocks that close the passage. She shoots them, runs through, and
// they come back behind her. A missile's block stops her further on: she breaks it with a missile and runs on to a cliff. There she shoots the block on the edge, hangs, climbs up and goes on, all by the stick and the buttons, over the top and by two more edges down to a door, which she shoots open. She runs through it to the left into a sub-area that needs other files: the picture fades to black
// and back, and she can't be steered until it is black.
// There she shoots: right at a wall, running, standing, up, in a jump, down in one, aimed freely and crouching; where each shot leaves the gun and where it ends is printed.
// Then she is put above three blocks that break under her weight.
// Then she is put before two doors: one that a plain shot doesn't open, and one that it opens from the left and from the right. She runs through that, and it closes far behind her.
// It prints what is so on the way.
// With MSR_PICTURES, a folder, pictures of it are saved there (samus_210 to samus_240 are the jump, samus_353 on crouching and standing up, samus_405 on aiming, samus_2709 to samus_3073 her shots, samus_3104 to samus_3248 the block that breaks under her, samus_3340 to samus_3491 the door that stays shut, samus_3591 to samus_4133 the one that opens, samus_4250 to samus_4400 the hornoad that is shot and dies, samus_4852 to samus_4972 the one that gets missiles, samus_5140 the title after them, samus_986 to samus_1041 the way into the next sub-area, samus_1115 to samus_1307 the blocks, samus_1428 to samus_1531 the one that a missile breaks and the cliff, samus_1796 to samus_1851 how she hangs from it, climbs and stands on top, samus_2178 and samus_2226 the two edges further on, samus_2558 to samus_2593 the run into the one after, with the fade), which asks the graphics card. The dump is MSR_DUMP's; saves go into a folder made for this.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <random>
#include <string>
#include <vector>

#include "check.h"
#include "app/run_game.h"
#include "game/camera/camera_component.h"
#include "game/camera/metroid_camera.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/space.h"
#include "game/combat/damage_source.h"
#include "game/combat/shots.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/draw.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/drawer.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_billboards.h"
#include "game/graphics/held_model.h"
#include "game/graphics/light_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/world_entries.h"
#include "game/lua/lua_api.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/tunables/enemy_tunables.h"
#include "game/tunables/samus_tunables.h"
#include "game/tunables/weapon_tunables.h"
#include "game/tunables/world_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/actor_class.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/graphics/billboards.h"
#include "game/world/blocks.h"
#include "game/world/collision_component.h"
#include "game/world/door_life.h"
#include "game/world/enemy_life.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/gun_component.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_shapes.h"
#include "game/world/player_life.h"
#include "game/world/player_movement.h"
#include "game/world/projectile_movement.h"
#include "game/world/samus_model.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario_entities.h"
#include "game/world/scenario.h"
#include "game/world/spawn_point.h"
#include "game/world/sub_areas.h"
#include "game/world/trigger_component.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

namespace { uint64_t now_ns = 0; }                   // one step after another, without a wait
extern "C" uint64_t msr_test_ticks() { return now_ns; }
extern "C" void msr_test_delay(uint64_t ns) { now_ns += ns; }

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kJump = 210, kHeldFor = 8, kPush = 260, kLetGo = 290, kStands = 330, kEnd = 350, kDown = 352, kUp = 376, kStood = 400,
                   kAimsUp = 404, kAimsSlantUp = 430, kAimsSlantDown = 450, kAimsNowhere = 470, kAimsDown = 500, kAimed = 540,
                   kFreely = 545, kFreeSlant = 565, kFreeEnds = 585, kFreed = 605, kLowered = 660,
                   kCrouches = 662, kCrouchAims = 690, kCrouchFreely = 710, kStandsUp = 735, kUpAgain = 830,
                   kRuns = 836, kArrived = 1041, kBlocked = 1120, kOpens = kBlocked + 2, kBreaksSecond = kOpens + 20, kGoesOn = kOpens + 40, kAllBack = kOpens + 185, kPast = kAllBack + 110, kCliff = kPast + 200, kGone = kCliff + 936, kFalls = kGone + 2, kFallen = kGone + 100, kShoots = kGone + 104,
                   kStepsOn = kShoots + 444, kSteppedOn = kStepsOn + 150, kDoors = kSteppedOn, kFoe = kDoors + 900, kReadies = kFoe + 360, kMissile = kReadies + 100, kHunts = kMissile + 130, kHurts = kHunts + 330, kLastShot = kHurts + 80, kLeaves = kLastShot + 4, kFrames = kLeaves + 65;
constexpr float kAfterArrival = -9344.6f;                 // her middle joint at the end of the arrival's last take, worked out from its files
constexpr int kAcross = gfx::SettingsRenderer::kAcross, kLength = gfx::SettingsRenderer::kTopLength;
const char* const pictures = std::getenv("MSR_PICTURES");
int right = 0, wrong = 0;
uint32_t put_in = kGone;                                  // the step in which she was last put somewhere, her model at once with her: at_step still has where she was

std::string wrong_ones;                                   // said again at the end, as a failed test shows only the last of its output
uint32_t step_now = 0;

void check(bool good, const char* what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what);
    ++(good ? right : wrong);
    if (!good && wrong <= 12) wrong_ones += std::to_string(step_now) + " WRONG: " + what + "\n";
}

struct Told {
    gfx::DrawSettings settings;
    gfx::Draw draw;
};
struct Keeper : gfx::Renderer {
    std::vector<Told> told;
    void draw(const gfx::DrawSettings& settings, const gfx::Draw& draw) override { told.push_back({settings, draw}); }
} keeper;

// The level alone, less the menus.
void draw_level() {
    keeper.told.clear();
    reset_drawing(*g_frame_drawing->m_drawer);
    g_frame_drawing->m_drawer->tell_frame();
    g_frame_drawing->m_scene->m_passes[kPassWorld]->draw();
}

void save(uint32_t frame, bool with_top = false) {
    if (!pictures) return;
    draw_level();
    if (with_top) g_frame_drawing->m_scene->m_passes[kPassTop]->draw();   // the fade, too
    static gfx::GraphicsCard::Failure failure;
    static const auto card = gfx::GraphicsCard::open(&failure, true);
    if (!card) return check(false, "the graphics card opens");
    static const gfx::GraphicsCard::Picture picture = card->make_picture(kAcross, kLength);
    {
        gfx::SettingsRenderer renderer(card.get());
        renderer.draw_in(picture);
        renderer.clear({false, true, true, {0.2f, 0.25f, 0.35f, 1}, 1});
        for (Told one : keeper.told) {
            one.settings.changed = ~0u;
            renderer.draw(one.settings, one.draw);
        }
    }
    gfx::Image out;
    if (!card->read(picture, &out) || !out.upright().save_png(std::string(pictures) + "/samus_" + std::to_string(frame) + ".png")) check(false, "a picture is saved");
}

// Of each part of her body that is animated.
std::string actions_of(const CEntity& samus) {
    std::string all;
    if (const CAnimationComponent* const its = animation_of(samus); its && its->m_tree)
        for (const CAnimatedNode* const node : its->m_tree->m_animated)
            if (node->m_runs && node->m_playing.m28) all += (all.empty() ? "" : " ") + std::string(node->m_playing.m28->name.c_str());
    return all;
}

// Where the upper half of her aims, by the animation that it plays.
int aims_of(const CEntity& samus) {
    static const StringId kTop("Top");
    const CAnimationComponent* const its = animation_of(samus);
    const auto* const top = its && its->m_tree ? dynamic_cast<const CSamusBaseAnimationNode*>(its->m_tree->node(kTop)) : nullptr;
    return top ? top->m_aims : -1;
}

const CEntity* start_point() {
    const ScenarioEntities* const level = game_entities().m_scenario;
    return level ? level->find(StringId("StartPoint0")) : nullptr;
}

Block* block_at(const Vector2& at) {
    for (const auto& group : g_level_blocks->m_groups)
        for (Block& each : group->m_blocks)
            if (each.m_at.x == at.x && each.m_at.y == at.y) return &each;
    return nullptr;
}

// She does something for so many steps, with the stick there; at step `fires` she presses the button, unless that is 0.
struct Shooting {
    const char* what;
    uint32_t steps, fires;
    float x, y;
    uint64_t holds;
    Vector3 way;                                          // the shot's
    enum End { kAtOnce, kAtWall, kBreaks, kFarAway } ends;
    float row = 0;                                        // of the block that it breaks
};
const Shooting kShootings[] = {
    {"standing right at a wall", 40, 20, 0, 0, 0, {-1, 0, 0}, Shooting::kAtOnce},
    {"", 8, 0, 1, 0, 0, {}, {}},
    {"running", 12, 1, 1, 0, 0, {1, 0, 0}, Shooting::kBreaks, 900},
    {"", 60, 0, -1, 0, 0, {}, {}},
    {"", 8, 0, 1, 0, 0, {}, {}},
    {"", 30, 0, 0, 0, 0, {}, {}},
    {"standing, through the gap of the block", 40, 1, 0, 0, 0, {1, 0, 0}, Shooting::kAtWall},
    {"standing, aimed up", 40, 20, 0, 1, 0, {0, 1, 0}, Shooting::kAtWall},
    {"in a jump", 40, 8, 0, 0, kInputB, {1, 0, 0}, Shooting::kFarAway},
    {"in a jump, aimed down", 40, 14, 0, -1, kInputB, {0, -1, 0}, Shooting::kAtWall},
    {"aimed freely", 40, 25, 0.5f, 0x1.bb67aep-1f, kInputL, {0.5f, 0x1.bb67aep-1f, 0}, Shooting::kAtWall},
    {"", 30, 0, 0, 0, 0, {}, {}},
    {"crouching", 50, 25, 0, -1, 0, {1, 0, 0}, Shooting::kBreaks, 800}};

// The first record is the one that every shot takes here, as each ends before the next.
void shoots(uint32_t frame, CEntity& samus) {
    static size_t turn = 0;
    static uint32_t began = kShoots;
    static float fired_at = 0;
    static Vector3 first, she;
    static bool flew = false;
    static uint32_t seen = 0, fired = 0;
    if (turn == std::size(kShootings)) return;
    const Shooting& now = kShootings[turn];
    const uint32_t step = frame - began;
    auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput));
    const auto* const gun = dynamic_cast<const CGunComponent*>(samus.way(Way::kGun));
    if (!input || !gun || !gun->in_use()) return check(false, "Samus has a gun");
    const Vector3 at = samus.place.place();
    const Shot& shot = g_shots.m_shots[0];
    if (frame == kShoots) fired_at = gun->in_use()->m_fired_at;
    if (frame == kShoots)                            // the gulluggs fly through where she shoots
        for (CEntity* const each : game_entities().m_enemies)
            if (each->actor_class && each->actor_class->name == StringId("gullugg")) each->turn(false);
    if (gun->in_use()->m_fired_at != fired_at) {
        fired_at = gun->in_use()->m_fired_at, first = shot.m_at, she = at, ++seen, flew = shot.m_flies, fired = frame;
        std::printf("%u: %s, %s: she is at %.1f %.1f, the shot %s at %.1f %.1f on its way %.3f %.3f\n", frame, now.what, actions_of(samus).c_str(), double(at.x), double(at.y), flew ? "flies" : "ended at once",
                    double(first.x), double(first.y), double(shot.m_direction.x), double(shot.m_direction.y));
    }
    if (seen && shot.m_flies && (frame == fired + 1 || frame == fired + 4 || frame == fired + 9)) {
        draw_level();
        std::vector<uint32_t> drawn;   // how many corners, and how they are mixed with what is behind
        for (const Told& one : keeper.told)
            if (one.settings.program && std::string(one.settings.program) == "mp_billboardmtl00_ctr") drawn.push_back(one.draw.count * 10 + one.settings.blend.color_target);
        std::string all;
        for (const uint32_t each : drawn) all += " " + std::to_string(each);
        if (frame == fired + 1) {
            // Both are as far away, and the original's sort leaves such in an order that depends on how many things there are. The groups of pictures for what creatures drop are there too, once one has dropped something: they don't count while nothing of them is seen.
            std::vector<uint32_t> keys;
            uint32_t count = 0;
            PassObject* const* const all_things = g_frame_drawing->m_scene->m_passes[kPassWorld]->m_layer->m_objects->all(&count);
            for (uint32_t i = 0; i < count; ++i) {
                const auto* const pictures_there = dynamic_cast<const BillboardsInPass*>(all_things[i]);
                if (!pictures_there) continue;
                const BillboardItem& item = *pictures_there->m_item;
                if (std::all_of(item.m_all, item.m_all + item.m_count, [](const Billboard& each) { return each.m_across == 0; })) continue;
                for (uint32_t k = 0; k < g_world_entries.m_order_count; ++k)
                    if (g_world_entries.m_order[k]->m_node == &item.m_node) keys.push_back(g_world_entries.m_order[k]->m_key);
            }
            const bool as_far = keys.size() == 2 && keys[0] == keys[1];
            check(as_far && (all == " 127 121 61" || all == " 61 127 121"), "it is seen: its two pictures over what is behind them, then their light; and the glow's before or after, being as far away");
        }
        save(frame);
    }
    if (std::any_of(g_shots.m_shots.begin() + 1, g_shots.m_shots.end(), [](const Shot& each) { return each.m_flies; })) check(false, "one shot at a time");
    if (step + 1 == now.steps && now.fires) {
        const Vector3 &way = shot.m_direction, end = shot.m_at;
        std::printf("%u: it ended at %.1f %.1f\n", frame, double(end.x), double(end.y));
        const std::string says = std::string("a shot fired ") + now.what;
        const float ahead = (first.x - she.x) * way.x + (first.y - she.y) * way.y;
        check(seen == 1 && !shot.m_flies && std::abs(way.x - now.way.x) < 0.02f && std::abs(way.y - now.way.y) < 0.02f, (says + " leaves the gun that way, and has ended").c_str());
        NearestTouch wall({end.x, end.y, 0});
        const Vector2 before{end.x - way.x * 5, end.y - way.y * 5}, past{end.x + way.x * 5, end.y + way.y * 5};
        const bool at_wall = g_level_shapes->m_space.test_line(kGeneric | kHittableProp, {before, past, {past.x - before.x, past.y - before.y}}, &wall);
        const float flown = (end.x - first.x) * way.x + (end.y - first.y) * way.y, aside = (end.x - first.x) * way.y - (end.y - first.y) * way.x;
        if (now.ends == Shooting::kAtOnce) check(at_wall && !flew && ahead < 100, "it ends at the wall at once");
        else if (now.ends == Shooting::kBreaks) {
            const Block* const block = block_at({1600, now.row});
            check(block && block->m_state == BlockState::kBroken && flew && ahead > 0 && flown > 100 && end.x < 1600 && std::abs(aside) < 0.5f, "it flies straight on and breaks a block, which stops it");
        } else {
            check(at_wall == (now.ends == Shooting::kAtWall) && flew && ahead > 0 && flown > 100 && std::abs(aside) < 0.5f && (at_wall || flown > 1100),
                  at_wall ? "it flies straight on and ends at a wall" : "it flies straight on until it is far away");
        }
    }
    if (now.x != 0) for (const uint64_t key : {kInputStickX, kInputStickXFull}) input->m_listener.take({key, InputEvent::kHeld, 0.0f, now.x});
    if (now.y != 0) for (const uint64_t key : {kInputStickY, kInputStickYFull}) input->m_listener.take({key, InputEvent::kHeld, 0.0f, now.y});
    if (now.holds) input->m_listener.take({now.holds, step ? InputEvent::kHeld : InputEvent::kPressed, 0.0f, 1.0f});
    if (now.fires && step >= now.fires && step < now.fires + 3) input->m_listener.take({kInputY, static_cast<InputEvent>(step - now.fires + 1), 0.0f, 1.0f});
    if (step + 1 == now.steps) ++turn, began = frame + 1, seen = 0;
}

// Three blocks that look like the floor of a shaft. She comes down on the middle one, which breaks at once: she falls through, and it is back above her.
// Then the same while time is slow, as in the Phase Drift: it holds her for a while.
void steps_on(uint32_t frame, CEntity& samus, const CPlayerMovement& movement) {
    constexpr uint32_t kBelow = kStepsOn + 40, kSlow = kStepsOn + 50, kHeld = kSlow + 20, kFellAgain = kStepsOn + 125;
    constexpr float kOnTop = -2273.4f, kOnGround = -2873.4f;   // where she is as she stands there
    static Vector3 was_at;
    static uint32_t broke = 0;
    const Block* const row[] = {block_at({7100, -2500}), block_at({7200, -2500}), block_at({7300, -2500})};
    if (!row[0] || !row[1] || !row[2]) return check(false, "the row of blocks is there");
    const Block& middle = *row[1];
    const Vector3 at = samus.place.place();
    const auto stands = [&](float y) { return !movement.in_air && std::abs(at.y - y) < 0.1f; };
    const auto others = [&] { return row[0]->m_state == BlockState::kCovered && row[2]->m_state == BlockState::kCovered; };
    std::printf("%u: at %.1f %.1f, %s, %s, the blocks %d %d %d, back in %.2f\n", frame, double(at.x), double(at.y), movement.in_air ? "in the air" : "on the ground", actions_of(samus).c_str(),
                int(row[0]->m_state), int(middle.m_state), int(row[2]->m_state), double(middle.m_back_in));
    if (frame == kStepsOn) {
        was_at = at;
        check(middle.m_kind == BlockKind::kWeight && middle.m_state == BlockState::kCovered && others(), "three blocks that look like the floor");
    }
    if (frame == kStepsOn || frame == kSlow) samus.put_at({7250, kOnTop + 40, was_at.z}), put_in = frame, broke = 0, g_time_speed = frame == kSlow ? 0.1f : 1.0f;
    if (middle.m_state == BlockState::kBroken && !broke) {
        broke = frame;
        check(movement.in_air && at.y > kOnTop - 40 && at.y < kOnTop + 1 && others(), frame < kSlow ? "the one that she comes down on breaks at once, and only that" : "then it breaks");
    }
    if (frame == kBelow) check(broke && stands(kOnGround) && middle.m_state == BlockState::kStanding && middle.m_item, "she has fallen through, and it is back, and seen");
    if (frame == kHeld) check(!broke && stands(kOnTop), "while time is slow it holds her at first");
    if (frame == kFellAgain) check(broke > kHeld && stands(kOnGround) && middle.m_state == BlockState::kStanding, "she falls again, and it is back");
    if ((frame - kStepsOn) % 4 == 3 || frame == broke || frame == kBelow || frame == kHeld) save(frame);
    if (broke && frame == broke + 20) g_time_speed = 1;
    if (frame == kSteppedOn - 1) samus.put_at(was_at), put_in = frame;
}

// One more shot, which still flies as she leaves the level for the title: nothing moves it from then on, and nothing ends it, as in the original.
void leaves(uint32_t frame) {
    static const Vector3 was_at = g_shots.m_shots[0].m_at;
    if (frame != kFrames) return;
    draw_level();
    const auto of_shots = std::count_if(keeper.told.begin(), keeper.told.end(), [](const Told& one) { return one.settings.program && std::string(one.settings.program) == "mp_billboardmtl00_ctr"; });
    const Shot& shot = g_shots.m_shots[0];
    std::printf("%u: %s, %zu draws, %d of a shot at %.1f %.1f\n", frame, g_game->m_mode->m_name.c_str(), keeper.told.size(), int(of_shots), double(shot.m_at.x), double(shot.m_at.y));
    check(shot.m_flies && std::memcmp(&shot.m_at, &was_at, sizeof was_at) == 0 && of_shots == 3, "a shot that flew as she left the level for the title stands still");
    save(frame);
}

// With two shots she opens the passage, runs through and waits beyond it until the blocks are back. Then she runs on, jumping where she can't.
void opens(uint32_t frame, const CEntity& samus, const CPlayerMovement& movement) {
    auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput));
    const Block *const first = block_at({-1800, 2000}), *const second = block_at({-1700, 2000});
    if (!input || !first || !second) return check(false, "the two blocks are there");
    const Vector3 at = samus.place.place();
    const auto closed = [&] {
        const Vector2 from{-1900, 2050}, to{-1500, 2050};
        NearestTouch any({from.x, from.y, 0});
        return g_level_shapes->m_space.test_line(kPlayerCollisions, {from, to, {to.x - from.x, to.y - from.y}}, &any);
    };
    if (frame % 10 == 0 || frame == kOpens) std::printf("%u: at %.1f %.1f, %s, the blocks %d %d, back in %.2f %.2f\n", frame, double(at.x), double(at.y), actions_of(samus).c_str(), int(first->m_state), int(second->m_state), double(first->m_back_in), double(second->m_back_in));
    if (frame == kOpens) check(first->m_kind == BlockKind::kPowerBeam && second->m_kind == BlockKind::kPowerBeam && first->m_state == BlockState::kCovered && second->m_state == BlockState::kCovered && closed(), "the two are for the power beam, and hidden behind the rock");
    for (const uint32_t fires : {kOpens, kBreaksSecond})
        if (frame >= fires && frame < fires + 3) input->m_listener.take({kInputY, static_cast<InputEvent>(frame - fires + 1), 0.0f, 1.0f});
    if (frame == kBreaksSecond - 1) check(first->m_state == BlockState::kBroken && second->m_state != BlockState::kBroken && closed(), "a shot breaks the first, and only that");
    if (frame == kGoesOn - 1) check(first->m_state == BlockState::kBroken && second->m_state == BlockState::kBroken && !first->m_item && !closed(), "another the second, and the passage is open");
    if ((frame >= kGoesOn && frame < kAllBack && at.x < -1350) || frame > kAllBack) input->m_listener.take({kInputStickX, InputEvent::kHeld, 0.0f, 1.0f});
    if (frame == kAllBack) {
        check(at.x > -1400 && !movement.in_air, "she has run through it");
        check(first->m_state == BlockState::kStanding && second->m_state == BlockState::kStanding && first->m_item && second->m_item && closed(), "and behind her both are back, and seen");
    }
    static float last = 0;
    static uint32_t stuck = 0, pressed = 0;
    stuck = frame > kAllBack && at.x == last && !movement.in_air ? stuck + 1 : 0;
    last = at.x;
    if (stuck == 4) pressed = frame, std::printf("%u: jumps at %.1f %.1f\n", frame, double(at.x), double(at.y));
    if (frame == kPast - 1) {
        const Block* const missile = block_at({700, 2400});
        check(std::abs(at.x - 658) < 3 && missile && missile->m_kind == BlockKind::kMissile && missile->m_state != BlockState::kBroken, "she runs on until a block that only a missile breaks");
    }
    if (pressed && frame <= pressed + 20)
        input->m_listener.take({kInputB, frame == pressed ? InputEvent::kPressed : frame < pressed + 20 ? InputEvent::kHeld : InputEvent::kReleased, 0.0f, 1.0f});
}

// The block that stopped her: a missile breaks it, though its cannon stands right at it. She runs on to a cliff that is higher than she jumps.
void breaks_for_missile(uint32_t frame, CEntity& samus, const CPlayerMovement& movement) {
    constexpr uint32_t kFires = 12, kRunsOn = 40, kJumps = 100, kEnds = kCliff - kPast - 1;
    static const StringId kLeft("ITEM_WEAPON_MISSILE_CURRENT"), kActor("missile");
    static float had = 0, top = 0;
    static int32_t at_rest = 0;
    static uint32_t broke = 0;
    const uint32_t step = frame - kPast;
    auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput));
    const auto* const items = dynamic_cast<const CInventoryComponent*>(samus.way(Way::kInventory));
    const Block *const block = block_at({700, 2400}), *const edge = block_at({2200, 2800});
    if (!input || !items || !block || !edge) return check(false, "the missile's block is there, and one on the edge of the cliff");
    const Vector3 at = samus.place.place();
    if (step == 0) had = items->amount(kLeft), at_rest = g_entity_store->at_rest(kActor);
    if (step == kFires) check(block->m_state != BlockState::kBroken && had > 0, "she readies a missile before the block");
    if (block->m_state == BlockState::kBroken && !broke) broke = step;
    if (step == kRunsOn) {
        std::printf("%u: the block broke %u steps after the button\n", frame, broke - kFires);
        check(broke > kFires && broke <= kFires + 5 && !block->m_item, "it breaks the block, which is right at the cannon");
        check(items->amount(kLeft) == had - 1 && g_entity_store->at_rest(kActor) == at_rest, "and has ended there: she has one less, and all are at rest");
    }
    if (step == kJumps - 1) check(std::abs(at.x - 2158) < 3 && !movement.in_air && edge->m_kind == BlockKind::kPowerBeam && edge->m_state != BlockState::kBroken, "she runs through and on to a cliff");
    if (step >= kJumps) top = std::max(top, at.y);
    if (step == kEnds) check(top > 2700 && top < edge->m_at.y && std::abs(at.x - 2158) < 3 && !movement.in_air && at.y < 2330, "a jump doesn't take her up there");
    if (step >= 2 && step < 25) input->m_listener.take({kInputR, step == 2 ? InputEvent::kPressed : InputEvent::kHeld, 0.0f, 1.0f});
    if (step >= kFires && step < kFires + 3) input->m_listener.take({kInputY, static_cast<InputEvent>(step - kFires + 1), 0.0f, 1.0f});
    if (step >= kRunsOn && step < kEnds - 30) input->m_listener.take({kInputStickX, InputEvent::kHeld, 0.0f, 1.0f});
    if (step >= kJumps && step <= kJumps + 20) input->m_listener.take({kInputB, step == kJumps ? InputEvent::kPressed : step < kJumps + 20 ? InputEvent::kHeld : InputEvent::kReleased, 0.0f, 1.0f});
    if (step == kFires - 1 || step == kFires + 5 || step == kRunsOn + 6 || step == kJumps + 14) save(frame);
}

// The cliff: from further back she shoots the block on its edge, jumps, grabs the edge and climbs up. From there the way goes on, up to the left, over the
// top, down again and past a missile's block to another edge, and down to a door that a shot opens. She goes all of it by the stick and the buttons alone.
void climbs(uint32_t frame, CEntity& samus, const CPlayerMovement& movement) {
    constexpr float kStands = 126.6f, kSlant = 0x1.6a09e6p-1f;   // her place above a floor
    static uint32_t leg = 0, since = 0;
    const uint32_t step = frame - kCliff, n = step - since;
    auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput));
    const auto& hers = dynamic_cast<const CSamusMovement&>(movement);
    const Block *const edge = block_at({2200, 2800}), *const other = block_at({3700, 3500});
    if (!input || !edge || !other) return check(false, "there are blocks on both edges");
    const Vector3 at = samus.place.place();
    const bool hangs = hers.m_moves_as == MovesAs::kHangs, stands = !movement.in_air && !hangs;
    const auto is_at = [&](float x, float y) { return std::abs(at.x - x) < 0.5f && std::abs(at.y - y) < 0.5f; };
    const auto on = [&](float floor) { return stands && std::abs(at.y - floor - kStands) < 1; };
    const auto push = [&](float x) { input->m_listener.take({kInputStickX, InputEvent::kHeld, 0.0f, x}); };
    const auto press = [&](uint64_t key, uint32_t first, uint32_t last) {   // in those steps of the leg
        if (n >= first && n <= last) input->m_listener.take({key, n == first ? InputEvent::kPressed : n < last ? InputEvent::kHeld : InputEvent::kReleased, 0.0f, 1.0f});
    };
    const auto aim = [&](uint32_t first, uint32_t last) {                   // freely, on a slant up
        press(kInputL, first, last);
        for (const uint64_t key : {kInputStickX, kInputStickXFull, kInputStickY, kInputStickYFull}) if (n > first + 1 && n < last) input->m_listener.take({key, InputEvent::kHeld, 0.0f, kSlant});
    };
    const auto next = [&](bool when) {
        if (!when) return;
        std::printf("%u: at %.1f %.1f, %s\n", frame, double(at.x), double(at.y), actions_of(samus).c_str());
        ++leg, since = step + 1;
    };
    switch (leg) {
        case 0: push(-1), next(at.x < 1790); break;
        case 1:
            if (n >= 10 && n < 14) push(1);
            aim(30, 70), press(kInputY, 60, 62);
            if (n == 90) check(edge->m_state == BlockState::kBroken, "a shot on a slant breaks the block on the edge of the cliff");
            next(n == 90);
            break;
        case 2: push(1), press(kInputB, 35, 55), next(hangs); break;
        case 3:
            if (n == 20) check(is_at(2158, 2800 - 63.5f) && actions_of(samus) == "hang hang" && !movement.in_air, "now she grabs the edge and hangs from it"), save(frame);
            if (n >= 40 && n < 44) push(1);
            if (n == 46) check(hangs && actions_of(samus) == "hangclimb hangclimb" && at.y > 2737, "with the stick to the wall she climbs"), save(frame);
            if (n == 50) save(frame);
            if (n == 75) check(on(2800) && at.x > 2200 && at.x < 2300 && actions_of(samus) == "relax relax", "and stands on top, where the block was"), save(frame);
            next(n == 75);
            break;
        case 4: if (n > 10) push(-1); press(kInputB, 16, 38), next(n > 30 && on(3200)); break;
        case 5: push(-1), next(at.x < 1700); break;
        case 6: if (n > 5) push(1); next(at.x > 1850); break;
        case 7: push(1), press(kInputB, 0, 22), next(n > 20 && on(3500)); break;
        case 8: if (at.x < 2760 || at.y < 3150) push(1); else if (at.x > 2830) push(-1); next(on(2900)); break;
        case 9: push(1), next(at.x > 3200); break;
        case 10:
            aim(20, 60), press(kInputR, 20, 60), press(kInputY, 50, 52);
            if (n == 90) check(on(2900) && other->m_state == BlockState::kBroken, "from there she gets up to the left, over the top and down again, and a missile breaks the block in the next wall");
            next(n == 90);
            break;
        case 11: push(1), press(kInputB, 40, 62), next(hangs); break;
        case 12:
            if (n == 0) script::call("Game.SetItemAmount", {"Samus", "ITEM_MORPH_BALL", 0.0f});   // with it she would climb in as the ball
            if (n > 30 && n < 60) push(1);
            if (n == 60) script::call("Game.SetItemAmount", {"Samus", "ITEM_MORPH_BALL", 1.0f});
            if (n == 60) check(hangs && is_at(3658, 3500 - 63.5f), "she hangs from where it was, and without the Morph Ball she doesn't climb into a gap that only that fits in"), save(frame);
            next(n == 60);
            break;
        case 13: push(n < 14 ? -1.0f : 1.0f), press(kInputB, 5, 27), next(n > 14 && hangs); break;
        case 14:
            if (n == 20) check(is_at(3658, 3800 - 63.5f), "she jumps off it and grabs the edge above"), save(frame);
            if ((n > 30 && n < 34) || n > 60) push(1);
            next(at.x > 5340);
            break;
        case 15: push(-1), next(at.x < 4900 && stands); break;
        case 16: push(1), next(at.x > 5200 && stands); break;
        case 17: push(-1), next(at.x < 3600); break;
        case 18: press(kInputY, 40, 42); break;
    }
    if (frame == kGone - 1) check(leg == 18 && n > 45 && on(1100) && at.x > 3500 && at.x < 3600, "she climbs that too, and goes down to the door below, at which she shoots");
}

// She stands before a door, shoots at it and runs on through it, or against it.
struct Visit {
    const char* door;
    Vector2 from;
    uint32_t goes_on;                                     // the step in which she begins to run
    bool opens;
};
const Visit kVisits[] = {{"Door004", {4250, -5100}, 130, false}, {"Door001", {2700, 1300}, 130, true}, {"Door001", {3400, 1300}, 270, true}};

void doors(uint32_t frame, CEntity& samus, const CPlayerMovement& movement) {
    constexpr uint32_t kFires = 90;
    static size_t turn = 0;
    static uint32_t began = kDoors;
    if (turn == std::size(kVisits)) return;
    const Visit& now = kVisits[turn];
    const uint32_t step = frame - began, runs = step - now.goes_on;
    const CEntity* const door = game_entities().find(StringId(now.door), EntityLists::kAsScripts);
    const auto* const its = door ? dynamic_cast<const CDoorLifeComponent*>(door->way(Way::kLife)) : nullptr;
    auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput));
    if (!its || !input) return check(false, "the door is there");
    const Vector3 at = samus.place.place();
    const float x = door->place.place().x, way = now.from.x < x ? 1.0f : -1.0f;
    const auto is_shut = [&] {
        const Vector2 from{x - 200 * way, door->place.place().y + 150}, to{x + 200 * way, from.y};
        NearestTouch any({from.x, from.y, 0});
        return g_level_shapes->m_space.test_line(kPlayerCollisions, {from, to, {to.x - from.x, 0}}, &any);
    };
    if (step % 10 == 0) std::printf("%u: at %.1f %.1f, %s; %s is in \"%s\", open for %.2f s\n", frame, double(at.x), double(at.y), actions_of(samus).c_str(), now.door, actions_of(*door).c_str(), double(its->m_open_for));
    if (step == 0) put_in = frame, samus.put_at({now.from.x, now.from.y, at.z});
    if ((step >= 60 && step < 64) || (step >= now.goes_on && runs < 45)) input->m_listener.take({kInputStickX, InputEvent::kHeld, 0.0f, way});
    if (step >= kFires && step < kFires + 3) input->m_listener.take({kInputY, static_cast<InputEvent>(step - kFires + 1), 0.0f, 1.0f});
    if (step == kFires - 1) {
        check(its->state() == CDoorLifeComponent::State::kClosed && actions_of(*door) == "closed" && is_shut(), "the door before her is shut");
        const uint32_t beam = its->m_opens_from_left & its->m_opens_from_right & (kPowerBeam | kChargeBeam);
        check(beam == (now.opens ? kPowerBeam : kChargeBeam), now.opens ? "from both sides the power beam opens it" : "from both sides only a charged shot opens it");
    }
    if (step == kFires + 5) check(actions_of(*door) == (now.opens ? "open" : "closed") && is_shut(), now.opens ? "at her shot it begins to open" : "her plain shot leaves it shut");
    if (step == now.goes_on - 1) {
        check(is_shut() != now.opens, now.opens ? "then the way is free" : "and the way isn't free");
        if (now.goes_on > 200) check(its->m_open_for > its->m_least_open + 1 && its->state() == CDoorLifeComponent::State::kOpen, "while she is near it stays open");
    }
    if (step == now.goes_on + 48) {
        const float past = (at.x - x) * way;
        if (now.opens) check(past > its->m_closes_beyond && !movement.in_air, "she runs through it");
        else check(past < -100 && past > -200, "she runs against it");
    }
    if (step == now.goes_on + 110 && now.opens) check(its->state() == CDoorLifeComponent::State::kClosed && actions_of(*door) == "closed" && is_shut(), "and far behind her it is shut again");
    if (step == kFires - 1 || step == kFires + 7 || step == kFires + 12 || (step >= now.goes_on && runs % 10 == 0 && runs <= 110)) save(frame);
    if (runs == 120) ++turn, began = frame + 1;
}

// The hornoad nearest to the start stands where its spawn point says: its AI is off as soon as it is made (hornoad_in_play has what that does).
void stays_where_made() {
    CEntity* const point = game_entities().m_scenario->find(StringId("Hornoad_003"));
    const auto* const its = point ? dynamic_cast<const CSpawnPointComponent*>(point->part(StringId("SPAWNPOINT"))) : nullptr;
    CEntity* const made = its ? its->m_last.get() : nullptr;
    if (CComponent* const ai = made ? made->way(Way::kAI) : nullptr) ai->is_enabled = false;
}

void foe(uint32_t frame, CEntity& samus) {
    constexpr uint32_t kMade = 60, kAims = 70, kFires = 100, kEvery = 12, kLastFire = 240, kBack = 290;
    constexpr Vector2 kAim{0.97f, -0.24f};
    static const Vector3 came_from = samus.place.place();
    static CEntity* it = nullptr;
    static float life = 0;
    static uint32_t hits = 0, hit_at = 0, died_at = 0;
    const uint32_t step = frame - kFoe;
    if (step < kMade) stays_where_made();
    auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput));
    if (step == 0) put_in = frame, samus.put_at({-750, 2100, came_from.z});
    if (step == kBack) put_in = frame, samus.put_at(came_from);
    if (step == kMade) {
        CEntity* const point = game_entities().m_scenario->find(StringId("Hornoad_003"));
        const auto* const its = point ? dynamic_cast<const CSpawnPointComponent*>(point->part(StringId("SPAWNPOINT"))) : nullptr;
        it = its ? its->m_last.get() : nullptr;
        check(it, "a hornoad is where the first one's spawn point says");
    }
    if (!it) return;
    const auto* const its = dynamic_cast<const CEnemyLifeComponent*>(it->way(Way::kLife));
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(it->way(Way::kCollision));
    const auto* const own = its ? dynamic_cast<const CCharClassEnemyLifeComponent*>(its->settings) : nullptr;
    DrawnModel* const drawn = it->way(Way::kModelUpdater) ? it->way(Way::kModelUpdater)->drawn_model() : nullptr;
    if (!own || !colliders || !drawn || !input) return check(false, "it has a model, colliders and an enemy's life");
    if (step >= kAims && step < kLastFire) {
        input->m_listener.take({kInputL, step == kAims ? InputEvent::kPressed : InputEvent::kHeld, 0.0f, 1.0f});
        for (const uint64_t key : {kInputStickX, kInputStickXFull}) input->m_listener.take({key, InputEvent::kHeld, 0.0f, kAim.x});
        for (const uint64_t key : {kInputStickY, kInputStickYFull}) input->m_listener.take({key, InputEvent::kHeld, 0.0f, kAim.y});
        if (step >= kFires && (step - kFires) % kEvery < 3) input->m_listener.take({kInputY, static_cast<InputEvent>((step - kFires) % kEvery + 1), 0.0f, 1.0f});
    }
    if (step >= kBack + 20 && step < kBack + 24) input->m_listener.take({kInputStickX, InputEvent::kHeld, 0.0f, -1.0f});   // she looks back to the left
    const auto is_white = [&] { return std::ranges::all_of(drawn->model()->m_materials, [](const Material& each) { return each.m_mix[0][3] == 0; }); };
    const auto is_usual = [&] { return std::ranges::all_of(drawn->model()->m_materials, [](const Material& each) { return each.m_mix[0][3] == 1; }); };
    const float damage = CTunablePowerBeam::s_tunable.damage * own->m_power_beam;
    if (step == kFires - 1) {
        life = its->m_life;
        check(life > 0 && life == CTunableCharClassAIComponent::s_tunable.hornoad && its->m_most == life && its->m_state == CLifeComponent::State::kAlive && colliders->m_in_space, "it lives, with as much life as the tunable numbers say");
        check(is_usual() && actions_of(*it) == "relax", "and stands before her");
        save(frame);
    }
    if (step >= kFires && its->m_life != life) {
        std::printf("%u: the hornoad has %.0f of %.0f, \"%s\"\n", frame, double(its->m_life), double(its->m_most), actions_of(*it).c_str());
        if (its->m_life != life - damage || !is_white()) check(false, "each shot takes its damage, and is seen");
        life = its->m_life, ++hits, hit_at = frame;
        if (hits == 1) check(actions_of(*it) == "relax", "hit from the front it goes on with what it does, but for the flash");
        if (its->is_dead()) {
            died_at = frame;
            check(life == 0 && hits == uint32_t(std::ceil(its->m_most / damage)) && actions_of(*it) == "deathinit" && !colliders->m_in_space, "at none left it dies: it plays its death, and nothing touches it any more");
        }
    }
    if (hits == 1 && frame == hit_at + 5) check(is_usual(), "the flash is over after 0.15 seconds");
    if (hits && (frame == hit_at || frame == hit_at + 6) && (hits == 1 || died_at)) save(frame);
    if (died_at && (frame == died_at + 15 || frame == died_at + 60)) save(frame);
    if (step == kLastFire + 10) check(died_at && died_at + 40 < frame && its->m_life == 0 && hit_at == died_at && actions_of(*it) == "death" && is_usual(), "it lies there, and her shots go past");
}

// The button R held: her cannon opens and a missile is seen in it. Let go: it shuts. Without a missile left it opens, but none is in it and none is fired.
void readies(uint32_t frame, CEntity& samus) {
    static const char *const kLeft = "ITEM_WEAPON_MISSILE_CURRENT", *const kMost = "ITEM_WEAPON_MISSILE_MAX";
    const uint32_t step = frame - kReadies;
    auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput));
    const auto* const items = dynamic_cast<const CInventoryComponent*>(samus.way(Way::kInventory));
    const auto* const gun = dynamic_cast<const CGunComponent*>(samus.way(Way::kGun));
    ModelObject* const model = samus.way(Way::kModelUpdater)->drawn_model()->model();
    const auto shows = [&](bool missile, bool open) {
        const auto one = [&](const char* name) { const ObjectMeshId* const its = model->find_id(name_hash(name)); return its && its->m_shown; };
        return one("C01_Missile_Ch") == missile && one("C01_MuzzleOpened_Ch") == open && one("C01_MuzzleClosed_Ch") == !open;
    };
    static float fired_at = 0;
    if (step == 0) {
        std::printf("missiles: %.0f of %.0f, %d made ahead, %.3f s between two\n", double(items->amount(StringId(kLeft))), double(items->amount(StringId(kMost))), g_entity_store->at_rest(StringId("missile")),
                    double(gun->m_second ? gun->m_second->m_between : 0));
        check(items->amount(StringId(kLeft)) > 0 && items->amount(StringId(kLeft)) == items->amount(StringId(kMost)) - 2, "a new game gave her missiles, as many as she can have, and the two that she fired are gone");
        check(gun->m_second && gun->m_second->m_name == StringId("Missile") && !gun->uses_second() && shows(false, false), "her cannon is shut");
    }
    if (step == 10 || step == 50) check(gun->in_use() == gun->m_second && shows(step == 10, true), step == 10 ? "with R held it is open, and a missile in it" : "without a missile left it opens too, but none is in it");
    if (step == 25 || step == 95) check(gun->in_use() == gun->m_gun && shows(false, false), "let go, it shuts");
    if (step == 30) script::call("Game.SetItemAmount", {"Samus", kLeft, 0.0f});
    if (step == 50) fired_at = gun->m_second->m_fired_at;
    if (step == 65) check(gun->uses_second() && gun->m_second->m_fired_at == fired_at && gun->m_gun->m_fired_at < g_game->m_game_time - 1 && items->amount(StringId(kLeft)) == 0, "and the fire button fires nothing");
    if (step == 90) script::call("Game.SetItemAmount", {"Samus", kLeft, items->amount(StringId(kMost))});
    if (step == 0 || step == 10 || step == 25 || step == 50) save(frame);
    if ((step >= 5 && step < 20) || (step >= 40 && step < 80)) input->m_listener.take({kInputR, step == 5 || step == 40 ? InputEvent::kPressed : InputEvent::kHeld, 0.0f, 1.0f});
    if (step >= 55 && step < 58) input->m_listener.take({kInputY, static_cast<InputEvent>(step - 55 + 1), 0.0f, 1.0f});
}

// The fire button with R held: a missile leaves the cannon, slowly at first, and then its drive takes it to full speed. Out of sight it is over, and at rest again.
void fires_missile(uint32_t frame, CEntity& samus) {
    static constexpr float kDelta = 1.0f / 30, kSlow = 1000, kFull = 2750, kFar = 1400;   // the last three as its actor file has them
    static const StringId kActor("missile"), kLeft("ITEM_WEAPON_MISSILE_CURRENT");
    static uint32_t left_at = 0, speeds = 0;
    static bool follows = true, as_file = true, refilled = true;
    static Vector3 was_at, was_fast;
    static float had = 0, last_far = 0;
    static int32_t at_rest = 0;
    const uint32_t step = frame - kMissile;
    auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput));
    const auto* const items = dynamic_cast<const CInventoryComponent*>(samus.way(Way::kInventory));
    if (step >= 5 && step < 120) input->m_listener.take({kInputR, step == 5 ? InputEvent::kPressed : InputEvent::kHeld, 0.0f, 1.0f});
    if (step >= 15 && step < 18) input->m_listener.take({kInputY, static_cast<InputEvent>(step - 15 + 1), 0.0f, 1.0f});
    if (step == 0) had = items->amount(kLeft), at_rest = g_entity_store->at_rest(kActor);
    const auto& rows = g_entity_store->kept().find(kActor)->value->rows;
    const auto row = std::ranges::find_if(rows, [](const auto& each) { return !each.at_rest; });
    CEntity* const it = row == rows.end() ? nullptr : row->entity;
    const Vector3 her = samus.place.place();
    const auto near = [](float a, float b) { return std::abs(a - b) < 0.1f; };
    if (it) {
        const auto& flies = *dynamic_cast<const CMissileMovement*>(it->way(Way::kMovement));
        const Vector3 at = it->place.place(), fast = flies.m_velocity;
        const auto& shown = it->way(Way::kModelUpdater)->drawn_model()->m_place.m_matrix.rows;
        if (!left_at) {
            left_at = step;
            check(at.x < her.x - 30 && at.x > her.x - 130 && at.y > her.y - 20 && at.y < her.y + 60 && near(fast.x, -kSlow) && near(fast.y, 0) && flies.m_shooter.get() == &samus, "a missile leaves her cannon, the way she looks");
            check(items->amount(kLeft) == had - 1 && g_entity_store->at_rest(kActor) == at_rest - 1, "she has one less, and one less is at rest");
        } else if (!near(at.x, was_at.x + was_fast.x * kDelta) || !near(at.y, was_at.y)) follows = false;
        if (!near(shown[0][3], at.x) || !near(shown[1][3], at.y) || std::abs(shown[0][2] + 1) > 0.001f) follows = false;
        const uint32_t steps = step - left_at;       // 0.2 s slowly, and from 0.4 s on at full speed
        if (steps <= 6 ? !near(fast.x, -kSlow) : steps < 13 ? !(fast.x < was_fast.x && fast.x > -kFull) : !near(fast.x, -kFull)) as_file = false;
        was_at = at, was_fast = fast, last_far = her.x - at.x, ++speeds;
    }
    if (left_at && step - left_at < 20) {            // the cannon has the next one 0.25 s after the last left it
        const bool shows = samus.way(Way::kModelUpdater)->drawn_model()->model()->find_id(name_hash("C01_Missile_Ch"))->m_shown;
        if (shows != (step == left_at || step - left_at >= 8)) refilled = false;   // it looks before it fires
    }
    if (step == 100) {
        std::printf("the missile: %u steps, last seen %.0f from her at speed %.0f\n", speeds, double(last_far), double(-was_fast.x));
        check(speeds > 20 && follows, "it flies on by its speed, shown where it is and turned its way");
        check(as_file, "slowly at first, and then faster up to full speed, as its actor file says");
        check(refilled, "the cannon is empty until the next can be fired");
        check(!it && g_entity_store->at_rest(kActor) == at_rest && last_far > kFar - kFull * kDelta && last_far < kFar + kFull * kDelta, "far from her and out of sight it is over, and at rest again");
    }
    if (left_at && (step - left_at == 1 || step - left_at == 4 || step - left_at == 8)) save(frame);
}

// The hornoad once more, there again after she was away for long enough, now with three missiles. The first one the test lets do it no harm, before
// the second it gives it twice the life.
void hunts(uint32_t frame, CEntity& samus) {
    constexpr uint32_t kMade = 60, kAims = 70, kFires = 100, kEvery = 45, kLastFire = kFires + 3 * kEvery, kBack = 300;
    constexpr Vector2 kAim{0.97f, -0.24f};
    static const StringId kActor("missile");
    static const Vector3 came_from = samus.place.place();
    static EntityHandle handle;
    static float life = 0;
    static int32_t at_rest = 0;
    static uint32_t hit_at = 0, bounced_at = 0, gone_at = 0;
    const uint32_t step = frame - kHunts, shot = step < kFires ? 0 : (step - kFires) / kEvery;
    if (step < kMade) stays_where_made();
    auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput));
    if (step == 0) put_in = frame, samus.put_at({-750, 2100, came_from.z});
    if (step == kBack) put_in = frame, samus.put_at(came_from);
    if (step >= kBack + 20 && step < kBack + 24) input->m_listener.take({kInputStickX, InputEvent::kHeld, 0.0f, -1.0f});   // she looks back to the left
    if (step == kMade) {
        const CEntity* const point = game_entities().m_scenario->find(StringId("Hornoad_003"));
        const auto* const its = point ? dynamic_cast<const CSpawnPointComponent*>(point->part(StringId("SPAWNPOINT"))) : nullptr;
        if (its && its->m_last.get()) handle = EntityHandle(its->m_last.get());
        check(handle.get(), "the hornoad is there again");
        at_rest = g_entity_store->at_rest(kActor);
    }
    if (step >= kAims && step < kLastFire) {
        for (const uint64_t key : {kInputR, kInputL}) input->m_listener.take({key, step == kAims ? InputEvent::kPressed : InputEvent::kHeld, 0.0f, 1.0f});
        for (const uint64_t key : {kInputStickX, kInputStickXFull}) input->m_listener.take({key, InputEvent::kHeld, 0.0f, kAim.x});
        for (const uint64_t key : {kInputStickY, kInputStickYFull}) input->m_listener.take({key, InputEvent::kHeld, 0.0f, kAim.y});
        if (step >= kFires && (step - kFires) % kEvery < 3) input->m_listener.take({kInputY, static_cast<InputEvent>((step - kFires) % kEvery + 1), 0.0f, 1.0f});
    }
    if (step == kBack - 1) {
        std::printf("the hornoad is gone %u steps after it died\n", gone_at - hit_at);
        check(!handle.get() && gone_at > hit_at && g_entity_store->at_rest(kActor) == at_rest, "it is gone after its death, and no missile flies any more");
    }
    CEntity* const it = handle.get();
    if (!it && hit_at && !gone_at) gone_at = frame;
    if (!it) return;
    auto* const its = dynamic_cast<CEnemyLifeComponent*>(it->way(Way::kLife));
    const auto* const own = its ? dynamic_cast<const CCharClassEnemyLifeComponent*>(its->settings) : nullptr;
    if (!own) return check(false, "it has an enemy's life");
    const float damage = CTunableMissile::s_tunable.damage * own->m_missile;
    const auto is_white = [&] { return std::ranges::all_of(it->way(Way::kModelUpdater)->drawn_model()->model()->m_materials, [](const Material& each) { return each.m_mix[0][3] == 0; }); };
    if (step == kFires - 1) {
        check(its->m_life == its->m_most && its->m_most > 0 && !its->is_dead() && damage > CTunableMissile::s_tunable.damage, "it has all its life, and by its actor file a missile hurts it more than others");
        life = its->m_life, its->m_cannot_be_hurt = true;
    }
    if (shot == 0 && step >= kFires) {
        const auto& rows = g_entity_store->kept().find(kActor)->value->rows;
        const auto row = std::ranges::find_if(rows, [](const auto& each) { return !each.at_rest; });
        const CEntity* const flies = row == rows.end() ? nullptr : row->entity;
        static Vector3 stood{};
        static bool stands = true;
        if (flies && plays_action(*flies, "bounce")) {
            if (!bounced_at) bounced_at = frame, stood = flies->place.place(), save(frame);
            if (frame == bounced_at + 8) save(frame);
            if (flies->place.place().x != stood.x) stands = false;
        }
        if (step == kFires + kEvery - 1) {
            check(bounced_at && stands && its->m_life == life && !is_white(), "a missile that can't harm it bounces, and it doesn't flash");
            check(!flies && g_entity_store->at_rest(kActor) == at_rest, "and then the missile is gone");
            its->m_cannot_be_hurt = false, life = its->m_life = 2 * its->m_most;
        }
    }
    if (shot > 0 && its->m_life != life) {
        std::printf("%u: a missile takes the hornoad from %.0f to %.0f of %.0f, \"%s\"\n", frame, double(life), double(its->m_life), double(its->m_most), actions_of(*it).c_str());
        const bool first = shot == 1;
        check(its->m_life == std::max(life - damage, 0.0f) && is_white() && its->is_dead() != first,
              first ? "a missile that it doesn't die of takes its damage and makes it flash" : "one that finds no more than all its life kills it");
        check(actions_of(*it) == (first ? "relax" : "deathinit"), first ? "and it goes on with what it does" : "it plays its death");
        life = its->m_life, hit_at = frame, save(frame);
    }
    if (hit_at && frame == hit_at + 5) check(!is_white(), "the flash is over after 0.15 seconds");
    if (hit_at && its->is_dead() && (frame == hit_at + 15 || frame == hit_at + 30)) save(frame);
}

// On her way she runs into two creatures, and each hurts her. Energy that one drops as it dies may give some back. A third is in her way, a moheek on the wall that she climbs: that one is turned off, as it would throw her down.
void is_touched(uint32_t frame, const CEntity& samus) {
    static float life = -1;
    static uint32_t times = 0;
    const auto* const hers = dynamic_cast<const CPlayerLifeComponent*>(samus.way(Way::kLife));
    if (!hers || frame >= kHurts) return;
    const Vector3 at = samus.place.place();
    if (life >= 0 && hers->m_life > life) {
        std::printf("%u: she gets energy, from %.2f to %.2f\n", frame, double(life), double(hers->m_life));
        const CTunableDroppableBillboard& numbers = CTunableDroppableBillboard::s_tunable;
        const auto gives = [&](float amount) { return hers->m_life == std::min(life + amount, hers->m_most); };
        check(gives(numbers.life_amount) || gives(numbers.life_big_amount), "what she gets back is what a creature drops");
    }
    if (life >= 0 && hers->m_life < life) {
        const CEntity* by = nullptr;                 // the nearest that can hurt her
        const auto far = [&at](const CEntity& each) {
            const float x = each.place.place().x - at.x, y = each.place.place().y - at.y;
            return std::sqrt(x * x + y * y);
        };
        for (const CEntity* const each : game_entities().m_enemies)
            if (each->on && each->way(Way::kAttack) && (!by || far(*each) < far(*by))) by = each;
        std::printf("%u: %s takes her from %.2f to %.2f at %.1f %.1f, from %.1f away\n", frame, by ? by->name.c_str() : "nobody", double(life), double(hers->m_life), double(at.x), double(at.y),
                    by ? double(far(*by)) : 0.0);
        check(by && far(*by) < 250 && hers->m_not_hurt_for > 0, "a creature that she runs into hurts her");
        ++times, save(frame);
    }
    life = hers->m_life;
    if (frame >= kCliff)                             // it is only there once she comes near
        for (CEntity* const each : game_entities().m_enemies)
            if (each->on && each->actor_class && each->actor_class->name == StringId("moheekwall")) each->turn(false);
    if (frame == kHurts - 1) check(times == 2, "two have done so");
}

// She is put between the walls of a shaft that have spikes, where she can't get on foot, and drifts into those on the left. Nothing is pressed.
void is_hurt(uint32_t frame, CEntity& samus) {
    struct Open : CTriggerComponent {
        using CTriggerComponent::middle;
    };
    constexpr uint32_t kBack = 45, kEnds = 60;
    static const Vector3 came_from = samus.place.place();
    static float life = 0, most = 0, had = 0;
    static uint32_t hurt_at = 0, out_at = 0, times = 0;
    static Vector3 where{};
    const uint32_t step = frame - kHurts;
    auto* const hers = dynamic_cast<CPlayerLifeComponent*>(samus.way(Way::kLife));
    const auto* const items = dynamic_cast<const CInventoryComponent*>(samus.way(Way::kInventory));
    const auto* const moves = dynamic_cast<const CPlayerMovement*>(samus.way(Way::kMovement));
    CEntity* const spikes = game_entities().m_scenario->find(StringId("TG_SP_Spikes_003"));
    auto* const trigger = spikes ? dynamic_cast<CTriggerComponent*>(spikes->way(Way::kTrigger)) : nullptr;
    if (!hers || !items || !moves || !trigger) return step == 0 ? check(false, "she has a life part, and the spikes are there") : void();
    const float harm = trigger->m_conditions[0]->m_action.m_damage * CTunablePlayerLifeComponent::s_tunable.gravity_suit_damage_factor;
    const Vector3 at = samus.place.place();
    const auto has_color = [&](float red, float green) {     // some of her suit
        return std::ranges::any_of(samus.way(Way::kModelUpdater)->drawn_model()->model()->m_materials, [=](const Material& each) {
            const float* const mix = each.m_mix[1];
            return std::string_view(each.m_from->name).starts_with("MP_SamusMtl00") && mix[0] == red && mix[1] == green && mix[3] == 0.6f;
        });
    };
    if (step == 0) {
        life = had = hers->m_life, most = hers->m_most;
        check(life > 0 && life <= most && items->amount(StringId("ITEM_CURRENT_LIFE")) == life, "she has the life that is left to her, and her items say the same");
        const Vector2 middle = (trigger->*(&Open::middle))();
        put_in = frame, samus.put_at({middle.x, middle.y, came_from.z});
    }
    if (hers->m_life != life) {
        std::printf("%u: the spikes take her from %.2f to %.2f of %.0f at %.1f %.1f, \"%s\", speed %.0f %.0f\n", frame, double(life), double(hers->m_life), double(most), double(at.x), double(at.y),
                    actions_of(samus).c_str(), double(moves->speed.x), double(moves->speed.y));
        if (!times++) {
            check(hers->m_life == life - harm && harm > 0 && harm < 15 && items->amount(StringId("ITEM_CURRENT_LIFE")) == hers->m_life, "the spikes take 15 less the Gravity Suit's share");
            check(moves->speed.x == moves->m_impact_x && moves->speed.y == moves->m_impact_y * -0.3f && plays_action(samus, "impactmed"),
                  "they throw her back to the right, and down as they stand higher than she does");
            hurt_at = frame, where = at;
        }
        life = hers->m_life;
    }
    if (hurt_at && !out_at && samus.triggers_in.empty()) out_at = frame, std::printf("%u: out of the spikes at %.1f %.1f\n", frame, double(at.x), double(at.y));
    if (hurt_at && frame == hurt_at + 2) check(has_color(1, 0) && !has_color(1, 1), "she is red");
    if (hurt_at && frame == hurt_at + 11) check(has_color(1, 1) && !has_color(1, 0), "and then flashes white");
    if (hurt_at && (frame == hurt_at || frame == hurt_at + 3 || frame == hurt_at + 11)) save(frame);
    if (step == kBack) {
        check(times == 1 && out_at && out_at <= hurt_at + 3 && at.x > where.x + 100, "that takes her out of them, and they hurt her no second time");
        put_in = frame, samus.put_at(came_from);
    }
    if (step == kEnds) check(hers->m_life == had - harm, "she keeps the life that she has left");
}

// The triggers that she goes into and out of, with the level's function that each calls for it, each said once.
std::vector<std::string> went_off;

void see_triggers() {
    static std::vector<std::pair<StringId, StringId>> before;       // each with its function for going out
    std::vector<std::pair<StringId, StringId>> now;
    const auto say = [](const char* how, const StringId& which, const char* function) {
        const std::string line = std::string(how) + " " + which.c_str() + ": " + (*function ? function : "nothing") + (*function && !script::find_function(lua::g_state, function) ? ", which isn't there" : "");
        lua_settop(lua::g_state, 0);
        if (std::find(went_off.begin(), went_off.end(), line) != went_off.end()) return;
        went_off.push_back(line);
        std::printf("trigger, step %u: %s\n", step_now, line.c_str());
    };
    if (const CEntity* const she = game_entities().m_player.get())
        for (const CEntity* const each : she->triggers_in) {
            const char *in = "", *out = "";
            for (const auto& condition : static_cast<const CTriggerComponent*>(each->way(Way::kTrigger))->m_conditions) {
                const char* const function = condition->m_action.m_function.c_str();
                if (*function && condition->m_when == CTriggerComponent::Happens::kComesIn) in = function;
                if (*function && condition->m_when == CTriggerComponent::Happens::kGoesOut) out = function;
            }
            now.emplace_back(each->name, StringId(out));
            if (std::find(before.begin(), before.end(), now.back()) == before.end()) say("into", each->name, in);
        }
    for (const auto& each : before)
        if (std::find(now.begin(), now.end(), each) == now.end()) say("out of", each.first, each.second.c_str());
    before = now;
}

bool she_died = false;

void at_step(uint32_t frame) {
    step_now = frame;
    see_triggers();
    GameObject& game = *g_game;
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;       // the game would restart first
    }
    if (frame > kLeaves) return leaves(frame);
    CEntity* const samus = frame >= kPut ? game_entities().m_player.get() : nullptr;
    if (const auto* const life = samus ? life_of(*samus) : nullptr; life && life->is_dead()) she_died = true;
    if (!samus) return;
    auto* const model = dynamic_cast<CSamusModelUpdaterComponent*>(samus->way(Way::kModelUpdater));
    auto* const movement = dynamic_cast<CPlayerMovement*>(samus->way(Way::kMovement));
    const auto* const items = dynamic_cast<const CInventoryComponent*>(samus->way(Way::kInventory));
    static constexpr const char *kSuit = "ITEM_GRAVITY_SUIT", *kBall = "ITEM_MORPH_BALL";
    static const uint32_t kBag = name_hash("PLAYER_INVENTORY");
    if (!model || !movement || !items) return frame == kPut ? check(false, "Samus has a model, a movement and an inventory") : void();
    const CCameraComponent* const camera = game_camera(game_entities());
    if (!camera || !camera->first()) return frame == kPut ? check(false, "a controller has the camera") : void();
    const Vector3 seen_from = camera->position();
    static float from = 0;
    const Vector3 at = samus->place.place();
    static Vector3 start;
    if (frame == kPut) {
        script::call("Scenario.WriteToBlackboard", {"MeleeTutoPlayed", "b", true});   // the lesson would wait for a blow, where she goes left
        g_renderer = &keeper;
        const CEntity* const point = start_point();
        check(point && g_sub_areas->now(), "the start point is there, and a sub-area is entered");
        if (point) start = point->place.place();
        float life = 0;
        const bool given = game.m_board.get(kBag, StringId("ITEM_MAX_LIFE"), &life);
        check(given && life > 0 && items->amount(StringId("ITEM_MAX_LIFE")) == life && items->amounts().size() + 1 == game.m_board.section(kBag).values.entries().size(),
              "she has what the blackboard has for her");
        check(camera->first()->m_name == StringId("METROID") && camera->m_region.get(), "the level's start lets the camera follow her, in a region of the level");
        const CEntity* const pile = game_entities().find(StringId("LE_Queen_Door"), EntityLists::kAsScripts);
        check(pile && !pile->on && std::abs(pile->place.place().x + 2400) < 1, "the rock pile on her way is off, as the level's script asks");
        check(!items->has(StringId(kSuit)) && !items->has(StringId(kBall)), "and neither the Gravity Suit nor the Morph Ball");
        // From that she can walk, but not jump. The camera looks ahead of her only as it is over, and is 11 short of there when the jump is.
        check(actions_of(*samus) == "waiting waiting", "she waits as one who uses the ship, as the level's script says for this start");
        start_action(*samus, "relax", kOnlyAfter);
    }
    if (frame % 10 == 0 || frame == kEnd)
        std::printf("%u: %s at %.1f %.1f, %s, %zu draws\n", frame, actions_of(*samus).c_str(), double(at.x), double(at.y), movement->in_air ? "in the air" : "on the ground", keeper.told.size());
    static float stood = 0, top = 0;
    if (frame == kJump) stood = top = at.y;
    if (frame >= kJump && frame <= kJump + kHeldFor) {
        auto* const input = dynamic_cast<CInputComponent*>(samus->way(Way::kInput));
        if (!input) return check(false, "Samus has an input part");
        const InputEvent event = frame == kJump ? InputEvent::kPressed : frame < kJump + kHeldFor ? InputEvent::kHeld : InputEvent::kReleased;
        input->m_listener.take({kInputB, event, 0.0f, 1.0f});
    }
    if (frame > kJump && frame < kPush) top = at.y > top ? at.y : top;
    if (frame == kJump + 4) check(movement->in_air && at.y > stood + 50 && movement->speed.y > 0, "she jumps up from the ship");
    static float low = 0;
    if (frame == kJump) low = seen_from.y;
    if (frame == kJump + 10) check(seen_from.y > low + 200, "the camera goes up with her");
    if (frame == kPush) {
        check(std::abs(seen_from.x - at.x) < 15 && std::abs(seen_from.y - low) < 5, "it is back, and looks at her, as she faces neither side");
        std::printf("the jump: %.1f high\n", double(top - stood));
        check(top > stood + 200 && std::abs(at.y - stood) < 0.01f, "and lands where she stood");
        from = at.x;
        check(actions_of(*samus) == "relax relax", "she stands and relaxes");
        check(!movement->in_air && std::abs(at.x - kAfterArrival) < 1 && at.y < start.y && at.y > start.y - 50, "she has landed on the ship, where the arrival's scene leaves her");
        check(std::string(model->alias()) == "Default" && model->m_held && model->drawn_model()->model(), "she has the Power Suit's model");
        check(!model->is_out_of_view(), "the camera sees her");
        movement->force_stick(1, 0);
    }
    if (frame == kLetGo) {
        check(actions_of(*samus) == "run run", "she runs");
        check(at.x > from + 500 && at.y < start.y - 150, "to the right, and down from the ship");
        check(seen_from.x > at.x + 200, "and the camera looks ahead of her");
        movement->free_stick();
    }
    if (frame == kStands) check(actions_of(*samus) == "relax relax" && !movement->in_air, "she stands again");
    if (frame == kDown) movement->force_stick(0, -1);
    if (frame == kUp) {
        std::printf("the stick down: %s\n", actions_of(*samus).c_str());
        check(actions_of(*samus) == "crouch crouch" && !movement->in_air, "she crouches");
        movement->force_stick(0, 1);
    }
    if (frame == kUp + 10) movement->free_stick();
    if (frame == kStood) check(actions_of(*samus) == "relax relax", "and stands up again");
    if (frame >= kAimsUp && frame < kAimed) {
        auto* const input = dynamic_cast<CInputComponent*>(samus->way(Way::kInput));
        if (!input) return check(false, "Samus has an input part");
        const float slant = 0x1.6a09e6p-1f;
        const bool up = frame < kAimsSlantUp, slant_up = !up && frame < kAimsSlantDown, slant_down = frame >= kAimsSlantDown && frame < kAimsNowhere, down = frame >= kAimsDown;
        const float x = slant_up || slant_down ? slant : 0, y = up ? 1 : slant_up ? slant : slant_down ? -slant : down ? -1.0f : 0;
        if (x != 0) input->m_listener.take({kInputStickX, InputEvent::kHeld, 0.0f, x});
        if (y != 0) input->m_listener.take({kInputStickY, InputEvent::kHeld, 0.0f, y});
        if (frame == kAimsDown - 2) input->m_listener.take({kInputB, InputEvent::kPressed, 0.0f, 1.0f});
        if (frame > kAimsDown - 2 && frame < kAimsDown + 6) input->m_listener.take({kInputB, InputEvent::kHeld, 0.0f, 1.0f});
        static float rested = 0, ran_from = 0;
        const float lifted = seen_from.y - at.y;
        if (frame % 6 == 0) std::printf("%u: aims %d, %s, the camera %.1f above her\n", frame, aims_of(*samus), actions_of(*samus).c_str(), double(lifted));
        if (frame == kAimsUp) {
            rested = lifted, ran_from = at.x;
            check(aims_of(*samus) == kAimNone, "she aims nowhere yet");
        }
        if (frame == kAimsSlantUp - 1) check(aims_of(*samus) == kAimUp && at.x == ran_from && lifted > rested + 50, "with the stick up she stands and aims up, and the camera looks up");
        if (frame == kAimsSlantDown - 1) check(aims_of(*samus) == kAimFrontUp && at.x > ran_from + 100, "on a slant she runs and aims up on a slant");
        if (frame == kAimsNowhere - 1) {
            const auto* const its = dynamic_cast<const CMetroidCameraCtrl*>(camera->first());
            check(aims_of(*samus) == kAimFrontDown && its && its->m_wants_ahead.lift < -100, "and down on a slant; the camera would look down, but the region has no room below");
        }
        if (frame == kAimsDown + 8) check(aims_of(*samus) == kAimDown && movement->in_air, "in a jump she aims down");
    }
    if (frame >= kFreely && frame <= kFreed) {
        auto* const input = dynamic_cast<CInputComponent*>(samus->way(Way::kInput));
        const auto* const aim = dynamic_cast<const CAimComponent*>(samus->way(Way::kAim));
        if (!input || !aim) return check(false, "Samus has an aim");
        const float slant = 0x1.6a09e6p-1f, x = frame < kFreeSlant ? 0 : slant, y = frame < kFreeSlant ? 1 : slant;
        static float stood = 0;
        if (frame == kFreely) stood = at.x, check(aim->m_state == AimState::kUsual, "she doesn't aim freely yet");
        if (frame < kFreeEnds) {
            input->m_listener.take({kInputL, frame == kFreely ? InputEvent::kPressed : InputEvent::kHeld, 0.0f, 1.0f});
            for (const auto& [key, value] : {std::pair{kInputStickX, x}, {kInputStickXFull, x}, {kInputStickY, y}, {kInputStickYFull, y}})
                if (value != 0) input->m_listener.take({key, InputEvent::kHeld, 0.0f, value});
        }
        if (frame % 4 == 0) std::printf("%u: state %d, %.1f degrees, %s, at %.1f, the camera %.1f above her\n", frame, int(aim->m_state), double(aim->m_free_angle) * 57.29578, actions_of(*samus).c_str(), double(at.x), double(seen_from.y - at.y));
        const auto near = [&](float degrees) { return aim->m_state == AimState::kFree && std::abs(aim->m_free_angle * 57.29578f - degrees) < 2; };
        if (frame == kFreeSlant - 1) check(near(90) && actions_of(*samus) == "relaxanalogwide relaxanalogwide", "with L held she aims freely, straight up");
        if (frame == kFreeEnds - 1) check(near(45) && at.x == stood, "and on a slant, and stands still");
        if (frame == kFreed) check(aim->m_state == AimState::kUsual && actions_of(*samus) == "relaxshot relaxshot", "and holds the gun up when she lets go of L");
    }
    if (frame >= kRuns && frame < kBlocked) {
        auto* const input = dynamic_cast<CInputComponent*>(samus->way(Way::kInput));
        if (!input) return check(false, "Samus has an input part");
        input->m_listener.take({kInputStickX, InputEvent::kHeld, 0.0f, 1.0f});
        static float last = 0;
        static uint32_t stuck = 0, pressed = 0;
        stuck = at.x == last && !movement->in_air ? stuck + 1 : 0;   // at a step or a wall she jumps
        last = at.x;
        if (stuck == 4) pressed = frame, std::printf("%u: jumps at %.1f %.1f\n", frame, double(at.x), double(at.y));
        if (pressed && frame <= pressed + 20)
            input->m_listener.take({kInputB, frame == pressed ? InputEvent::kPressed : frame < pressed + 20 ? InputEvent::kHeld : InputEvent::kReleased, 0.0f, 1.0f});
        SubAreaState *left = nullptr, *next = nullptr;
        for (SubAreaState& one : *g_sub_areas) {
            if (one.m_area->m_name == StringId("collision_camera_000")) left = &one;
            if (one.m_area->m_name == StringId("collision_camera_016")) next = &one;
        }
        if (!left || !next) return check(false, "the two sub-areas are there");
        const bool crosses = g_sub_areas->crossing() == SubAreas::Crossing::kSmooth, there = g_sub_areas->now() == next;
        static uint32_t began = 0, ended = 0;
        if (frame % 10 == 0 || (crosses && !began) || (there && !crosses && !ended))
            std::printf("%u: at %.1f %.1f, the camera at %.1f, in %s, on: %x before, %x next\n", frame, double(at.x), double(at.y), double(seen_from.x), g_sub_areas->now()->m_area->m_name.c_str(), left->m_is_on, next->m_is_on);
        if (frame == kRuns) check(g_sub_areas->now() == left && !next->m_is_on, "she is in the first sub-area, and nothing of the next one is on");
        if (crosses && !began) began = frame, check(there && left->m_is_on == kAllSubAreaParts && at.x > -3500, "at its right end the next one is entered, and all of the first is still on");
        static std::vector<LightInPass*> partly;             // lights on their way
        uint32_t count = 0;
        PassObject* const* const all = g_frame_drawing->m_scene->m_passes[kPassWorld]->m_layer->m_objects->all(&count);
        if (crosses)
            for (uint32_t i = 0; i < count; ++i)
                if (auto* const light = dynamic_cast<LightInPass*>(all[i]); light && light->m_item->light()->m_strength > 0 && light->m_item->light()->m_strength < 1 && std::ranges::find(partly, light) == partly.end()) partly.push_back(light);
        if (began && !ended && !crosses) {
            const auto over = [](LightInPass* light) { const float s = light->m_item->light()->m_strength; return s == 0 || s == 1; };
            std::printf("%zu lights passed over\n", partly.size());
            check(!partly.empty() && std::ranges::all_of(partly, over), "the lights passed over slowly, and are all the way there");
        }
        static float highest = 0;
        if (frame > kBlocked - 60) highest = std::max(highest, at.y);
        if (frame == kBlocked - 1) {
            std::printf("she is stopped at %.1f, and jumps to %.1f there\n", double(at.x), double(highest));
            const auto closes = [&](const Collider* one) {
                return one->m_whose == Whose::kBlocks && one->m_bounds.least.x == -1800 && one->m_bounds.most.x == -1600 && one->m_bounds.least.y < at.y + 1;
            };
            check(std::abs(at.x + 1842) < 1 && highest < 2100, "she runs on by herself until the passage is closed, and there is no room to jump over it");
            check(std::ranges::any_of(g_level_shapes->m_space.m_colliders, closes), "two blocks that break close it");
        }
        static bool stayed = true;
        if (crosses && left->m_is_on != kAllSubAreaParts) stayed = false;
        if (began && !ended && !crosses) ended = frame, check(there && stayed && next->m_is_on == kAllSubAreaParts && ended > began + 5, "out of the camera's sight it is let go, and the next one is all on");
        if (frame == kArrived) {
            check(began && ended && !left->m_is_on && next->m_is_on == kAllSubAreaParts, "nothing of the first one is on any longer");
            const ScenarioEntities& level = *game_entities().m_scenario;
            const auto *const gone = level.find_group(left->group_of(kActorsPart)), *const here = level.find_group(next->group_of(kActorsPart));
            int off = 0, on = 0, other = 0;
            if (gone && here) {
                for (const EntityHandle& each : *here) if (each.get()) ++(each.get()->group == &level ? on : other);
                for (const EntityHandle& each : *gone) if (each.get() && std::none_of(here->begin(), here->end(), [&](const EntityHandle& one) { return one.get() == each.get(); })) ++(each.get()->group ? other : off);
            }
            std::printf("creatures and things: %d of the first one off, %d of the next one on, %d otherwise\n", off, on, other);
            check(off && on && !other, "and its creatures and things are off, those of the next one on");
            check(seen_from.x > -3000 && camera->m_region.get() && camera->m_region.get()->m_name == StringId("collision_camera_016"), "the camera is with her there");
        }
    }
    if (frame == kFreeSlant - 1 || frame == kFreeEnds - 1) {
        const auto* const its = dynamic_cast<const CMetroidCameraCtrl*>(camera->first());
        const bool up = frame < kFreeSlant;
        check(its && std::abs(its->m_wants_ahead.x - (up ? 0.0f : 106.0f)) < 6 && its->m_wants_ahead.lift > (up ? 0.99f : 0.6f) * its->m_lift_room, up ? "the camera looks up with her free aim" : "and on a slant with it");
    }
    if (frame == kLowered) check(actions_of(*samus) == "relax relax", "she lowers the gun by herself, by an event at its end");
    if (frame >= kCrouches && frame < kUpAgain) {
        auto* const input = dynamic_cast<CInputComponent*>(samus->way(Way::kInput));
        const auto* const aim = dynamic_cast<const CAimComponent*>(samus->way(Way::kAim));
        if (!input || !aim) return check(false, "Samus has an aim");
        const float slant = 0x1.6a09e6p-1f;
        const bool freely = frame >= kCrouchFreely && frame < kStandsUp, points = freely && frame > kCrouchFreely + 2;   // L first: a push up before it makes her stand up
        const float y = frame < kCrouches + 10 ? -1.0f : points ? slant : frame >= kStandsUp + 20 ? 1.0f : 0, x = points ? slant : 0;
        if (freely) input->m_listener.take({kInputL, frame == kCrouchFreely ? InputEvent::kPressed : InputEvent::kHeld, 0.0f, 1.0f});
        for (const auto& [key, value] : {std::pair{kInputStickX, x}, {kInputStickXFull, x}, {kInputStickY, y}, {kInputStickYFull, y}})
            if (value != 0) input->m_listener.take({key, InputEvent::kHeld, 0.0f, value});
        if (frame % 5 == 0) std::printf("%u: state %d, %.1f degrees, %s\n", frame, int(aim->m_state), double(aim->m_free_angle) * 57.29578, actions_of(*samus).c_str());
        if (frame == kCrouchAims) check(actions_of(*samus) == "crouch crouch", "she crouches");
        if (frame == kStandsUp - 1) check(aim->m_state == AimState::kFree && actions_of(*samus) == "crouchanalogwide crouchanalogwide" && std::abs(aim->m_free_angle * 57.29578f - 45) < 2, "crouching she aims freely on a slant");
        if (frame == kStandsUp + 1) check(aim->m_state == AimState::kUsual && actions_of(*samus).starts_with("crouchshot"), "and stays down as she lets go");
    }
    static float crouched_at = 0;
    if (frame == kCrouches) crouched_at = at.x;
    if (frame == kUpAgain) check(actions_of(*samus) == "relax relax" && std::abs(at.x - crouched_at) < 1, "a push up makes her stand up again, where she was");
    if (frame >= kOpens && frame < kPast) opens(frame, *samus, *movement);
    if (frame >= kFalls && frame < kShoots) {
        auto* const input = dynamic_cast<CInputComponent*>(samus->way(Way::kInput));
        SubAreaState *left = nullptr, *next = nullptr;
        for (SubAreaState& one : *g_sub_areas) {
            if (one.m_area->m_name == StringId("collision_camera_016")) left = &one;
            if (one.m_area->m_name == StringId("collision_camera_002")) next = &one;
        }
        if (!left || !next || !input) return check(false, "the next two sub-areas are there");
        static uint32_t began = 0, ended = 0;
        static float ended_at = 0, began_at = 0, farthest = 0;
        static StringId film;
        const bool crosses = g_sub_areas->crossing() == SubAreas::Crossing::kFaded;
        input->m_listener.take({kInputStickX, InputEvent::kHeld, 0.0f, -1.0f});
        const ScreenFade& fade = game.m_first_fade;
        const auto film_now = [] { return g_sub_areas->loaded().m_cutscenes.size() ? *g_sub_areas->loaded().m_cutscenes.begin() : StringId(); };
        if (!began && !crosses) film = film_now();
        if (frame % 10 == 0 || crosses)
            std::printf("%u: goes left at %.1f %.1f, the camera at %.1f %.1f, in %s, on: %x before, %x next, the fade %s for %.3f\n", frame, double(at.x), double(at.y), double(seen_from.x),
                        double(seen_from.y), g_sub_areas->now()->m_area->m_name.c_str(), left->m_is_on, next->m_is_on, fade.m_is_out ? "out" : "in", double(fade.m_rectangle->m_time));
        if (crosses && !began) {
            began = frame, began_at = farthest = at.x;
            check(g_sub_areas->now() == next && left->m_is_on == kAllSubAreaParts && fade.m_is_out && fade.m_rectangle->m_is_fading, "at the left end of that room the next one needs other files: the picture fades out, and all is still on");
            check(input->is_input_ignored() && movement->stick_is_forced() && !camera->is_enabled, "she can't be steered, and the camera stands still");
        }
        if (crosses && (at.x > farthest || at.x < began_at - 112)) check(false, "she walks on, a bit, and never back");
        if (crosses) farthest = at.x;
        if (began && !ended && !crosses) {
            ended = frame, ended_at = at.x;
            check(frame > began + 12 && next->m_is_on == kAllSubAreaParts && !left->m_is_on && film_now() != film, "when it is black, the one before is off, the next one on, and its files are there");
            check(!input->m_ignores_all && !movement->stick_is_forced() && camera->is_enabled, "she can be steered again, and the camera follows her");
        }
        if (frame == kFallen) {
            check(ended && !fade.m_is_out && !fade.m_rectangle->m_is_fading && !fade.m_fade_in_waits, "the picture is back");
            check(!input->is_input_ignored() && at.x < ended_at - 50 && !movement->in_air, "and with the stick to the left she goes there, on the ground");
            check(camera->m_region.get() && camera->m_region.get()->m_name == StringId("collision_camera_002") && std::abs(seen_from.x - at.x) < 400, "the camera is with her");
        }
        if (frame >= kGone + 5 && frame <= kGone + 40) save(frame, true);
    }
    if (frame >= kPut) is_touched(frame, *samus);
    if (frame >= kShoots) shoots(frame, *samus);
    if (frame >= kStepsOn && frame < kSteppedOn) steps_on(frame, *samus, *movement);
    if (frame >= kDoors && frame < kFoe) doors(frame, *samus, *movement);
    if (frame >= kFoe && frame < kReadies) foe(frame, *samus);
    if (frame >= kCliff && frame < kGone) climbs(frame, *samus, *movement);
    if (frame >= kPast && frame < kCliff) breaks_for_missile(frame, *samus, *movement);
    if (frame >= kReadies && frame < kMissile) readies(frame, *samus);
    if (frame >= kMissile && frame < kHunts) fires_missile(frame, *samus);
    if (frame >= kHunts && frame < kHurts) hunts(frame, *samus);
    if (frame >= kHurts && frame < kLastShot) is_hurt(frame, *samus);
    if (frame >= kLastShot && frame < kLastShot + 3)
        dynamic_cast<CInputComponent*>(samus->way(Way::kInput))->m_listener.take({kInputY, static_cast<InputEvent>(frame - kLastShot + 1), 0.0f, 1.0f});
    if (frame == kLeaves) game.ask_for_mode(String("MAINMENU"));
    static std::vector<Matrix> before;
    if (frame == kEnd - 1 || frame == kEnd) {
        std::vector<Matrix> now;
        for (const Joint& joint : model->drawn_model()->model()->m_skeleton->m_joints) now.push_back(joint.m_in_model);
        if (frame == kEnd) {
            check(std::string(model->alias()) == "Gravity" && !model->is_out_of_view(), "and is seen in it");
            check(now.size() == before.size() && std::memcmp(now.data(), before.data(), now.size() * sizeof(Matrix)) != 0, "and goes on moving");
        }
        before = std::move(now);
    }
    if (frame > kPut && frame != put_in) {
        const auto& shown = model->drawn_model()->m_place.m_matrix.rows;
        if (std::abs(shown[0][3] - at.x) > 1e-3f || std::abs(shown[1][3] - at.y) > 1e-3f) check(false, "her model is where she is");
        const bool jumps = frame >= kJump && frame <= kPush - 20 && (frame - kJump) % 3 == 0;
        const bool crouches = frame > kDown && frame < kStood && (frame - kDown) % 3 == 1;
        if (jumps || crouches || (frame >= kPush - 1 && frame <= kLetGo + 10 && frame % 5 == 4) || frame == kEnd || (frame > kAimsUp && frame < kUpAgain && frame % 8 == 5) || (frame >= 986 && frame <= kArrived && frame % 5 == 0) || frame == kBlocked - 5 || (frame >= kOpens && frame < kAllBack + 3 && ((frame - kOpens) % 8 == 6 || frame == kAllBack))) save(frame);
    }
    if (frame == kStands) {
        for (const char* const item : {kSuit, kBall}) script::call("Game.SetItemAmount", {"Samus", item, 1.0f});
        float kept = 0;
        check(items->has(StringId(kSuit)) && game.m_board.get(kBag, StringId(kSuit), &kept) && kept == 1, "a script gives her the Gravity Suit, and the blackboard keeps it");
        check(std::string(model->alias()) == "Default", "which alone doesn't change her model");
        script::call("Game.ReinitPlayerFromBlackboard");
        check(std::string(model->alias()) == "Gravity", "she gets the suit's model as she is set back");   // its place comes with her next step
    }
    keeper.told.clear();
}

}  // namespace

// The run asks this one each step what is pressed; here it looks instead.
msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput&) { at_step(frame); }

int main() {
    if (pictures && !start_unseen()) return 1;
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-samus-in-play-" + std::to_string(std::random_device()()));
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
    // The tutorials' functions come with the scripts of other actors. docs/triggers.md
    check(went_off == std::vector<std::string>{
              "into TG_Tutorial_Missile: TutorialMissile.OnEnter", "out of TG_Tutorial_Missile: TutorialMissile.OnExit",
              "into TG_Tutorial_Aiming: TutorialAiming.OnEnter", "out of TG_Tutorial_Aiming: TutorialAiming.OnExit",
              "into TG_Tutorial_Shoot: TutorialMissileAiming.OnEnter", "out of TG_Tutorial_Shoot: TutorialMissileAiming.OnExit",
              "into TG_MeleeTutoCutscene: CurrentScenario.OnEnter_EnableFade", "out of TG_MeleeTutoCutscene: CurrentScenario.OnExit_DisableFade",
              "into TG_StartMeleeReminderTuto: CurrentScenario.OnStartMeleeReminderTutoTrigger", "out of TG_StartMeleeReminderTuto: nothing",
              "into TG_SP_Spikes_001: nothing", "out of TG_SP_Spikes_001: nothing"},
          "the triggers on her way go off, each with the level's function");
    check(!she_died, "nobody takes all her energy on the way, which would begin the level again");
    check(!g_shots.m_pictures.m_shown[0][0] && !g_shots.m_pictures.m_shown_glows[0][1], "the shots' pictures go with the game");
    std::filesystem::remove_all(folder);
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != 170 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 170 && !wrong ? 0 : 1;
}
