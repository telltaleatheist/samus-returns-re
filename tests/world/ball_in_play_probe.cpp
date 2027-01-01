// The game itself, without a window, in the first level, with the Morph Ball in Samus's bag. All by the stick and the button that a player has: before a passage too low to walk
// into she crouches, shoots the blocks in it, pushes the stick down once more and is the ball, rolls through, can't stand up in there, falls down a step at its end, is stopped by a wall and stands up.
// She becomes the ball in a jump too, and the ball jumps once she has the Spring Ball, and lays bombs once she has those, also one for a press of fire while she rolls up. Elsewhere it falls through a gap in the floor, breaks a block with a bomb, another with a power bomb, and hurts a creature with one. Spikes throw the ball, and it goes on; and when they take the last energy it is Samus who dies.
// It prints what is so on the way. With MSR_PICTURES, a folder, pictures of it are saved there, which asks the graphics card. The dump is MSR_DUMP's; saves go into a folder made for this.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "app/run_game.h"
#include "check.h"
#include "game/combat/guns.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/draw.h"
#include "game/engine/fades.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/drawer.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_model.h"
#include "game/graphics/scene.h"
#include "game/graphics/world_drawer.h"
#include "game/input/inputs.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/widget_event.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/blocks.h"
#include "game/world/bomb_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/gun_component.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading.h"
#include "game/world/model_component.h"
#include "game/world/player_life.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"
#include "game/world/trigger_component.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kFrames = 3100;
int right = 0, wrong = 0;
std::string wrong_ones;

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
    if (!good) wrong_ones += "WRONG: " + what + "\n";
}

std::string actions_of(const CEntity& one) {
    std::string all;
    if (const CAnimationComponent* const its = animation_of(one); its && its->m_tree)
        for (const CAnimatedNode* const node : its->m_tree->m_animated)
            if (node->m_runs && node->m_playing.m28) all += (all.empty() ? "" : " ") + std::string(node->m_playing.m28->name.c_str());
    return all;
}

const char* const pictures = std::getenv("MSR_PICTURES");

struct Told {
    std::optional<gfx::ScreenClear> clear;           // or a draw
    gfx::DrawSettings settings;
    gfx::Draw draw;
};
struct Keeper : gfx::Renderer {
    std::vector<Told> told;
    void draw(const gfx::DrawSettings& settings, const gfx::Draw& draw) override { told.push_back({{}, settings, draw}); }
    void clear(const gfx::ScreenClear& what) override { told.push_back({what, {}, {}}); }
} keeper;

// The level, less the menus.
void save(uint32_t frame) {
    if (!pictures) return;
    keeper.told.clear();
    gfx::Renderer* const before = std::exchange(g_renderer, &keeper);
    ScenePass& world = *g_frame_drawing->m_scene->m_passes[kPassWorld];
    reset_drawing(*g_frame_drawing->m_drawer);
    g_frame_drawing->m_drawer->tell_frame();
    world.draw();
    g_renderer = before;
    static gfx::GraphicsCard::Failure failure;
    static const auto card = gfx::GraphicsCard::open(&failure, true);
    if (!card) return check(false, "the graphics card opens");
    static const gfx::GraphicsCard::Picture picture = card->make_picture(gfx::SettingsRenderer::kAcross, gfx::SettingsRenderer::kTopLength);
    {
        gfx::SettingsRenderer renderer(card.get());
        renderer.draw_in(picture);
        renderer.clear({false, true, true, {0, 0, 0, 1}, 1});
        for (Told one : keeper.told) {
            if (one.clear) {
                renderer.clear(*one.clear);
                continue;
            }
            one.settings.changed = ~0u;
            renderer.draw(one.settings, one.draw);
        }
    }
    gfx::Image out;
    if (!card->read(picture, &out) || !out.upright().save_png(std::string(pictures) + "/ball_" + std::to_string(frame) + ".png")) check(false, "a picture is saved");
}

CEntity& who() { return *game_entities().m_player.get(); }
bool is_ball() { return &who() == game_entities().m_second_player.get(); }
Vector3 at() { return who().place.place(); }
CCharacterMovement& moves() { return *dynamic_cast<CCharacterMovement*>(who().way(Way::kMovement)); }

// What a player does with the stick and the jump button. As the console's input tells it: pressed, held, and released once it is let go.
Vector2 stick{0, 0};
void push(float x, float y) { stick = {x, y}; }
void send_stick() {
    static Vector2 before{0, 0};
    auto& to = dynamic_cast<CInputComponent*>(who().way(Way::kInput))->m_listener;
    const auto send = [&to](std::initializer_list<uint64_t> keys, float now, float was) {
        for (const uint64_t key : keys) {
            if (now != 0 && was == 0) to.take({key, InputEvent::kPressed, 0.0f, now});
            if (now != 0) to.take({key, InputEvent::kHeld, 0.0f, now});
            if (now == 0 && was != 0) to.take({key, InputEvent::kReleased, 0.0f, 0.0f});
        }
    };
    send({kInputStickX, kInputStickXFull}, stick.x, before.x);
    send({kInputStickY, kInputStickYFull}, stick.y, before.y);
    before = std::exchange(stick, {0, 0});
}
void jump(uint32_t since) {
    InputListener& to = dynamic_cast<CInputComponent*>(who().way(Way::kInput))->m_listener;
    if (!since) to.take({kInputB, InputEvent::kPressed, 0.0f, 1.0f});
    to.take({kInputB, InputEvent::kHeld, 0.0f, 1.0f});
}
// Pressed, held, and let go. After that nothing.
void fire(uint32_t since) {
    if (since < 3) dynamic_cast<CInputComponent*>(who().way(Way::kInput))->m_listener.take({kInputY, static_cast<InputEvent>(since + 1), 0.0f, 1.0f});
}
std::vector<CBombMovement*> bombs() {
    std::vector<CBombMovement*> all;
    for (const EntityPointer& each : game_entities().m_scenario->m_inside)
        if (auto* const its = each.get() ? dynamic_cast<CBombMovement*>(each.get()->way(Way::kMovement)) : nullptr; its && !each.get()->is_going) all.push_back(its);
    return all;
}
void twice_down(uint32_t since) {
    if (since < 4 || (since >= 8 && since < 12)) push(0, -1);
}

bool model_is_seen(const CEntity* of) { return of && static_cast<const CModelUpdaterComponent*>(of->way(Way::kModelUpdater))->m_held->m_object.m_on; }

Vector3 middle_of(const char* name) {
    struct Open : CTriggerComponent {
        using CTriggerComponent::middle;
    };
    CEntity* const its = game_entities().m_scenario->find(StringId(name));
    auto* const trigger = its ? dynamic_cast<CTriggerComponent*>(its->way(Way::kTrigger)) : nullptr;
    if (!trigger) return check(false, std::string(name) + " is there"), Vector3{0, 0, 0};
    const Vector2 middle = (trigger->*(&Open::middle))();
    return {middle.x, middle.y, at().z};
}

// One after another; each is over when it says so.
struct Part {
    const char* name;
    uint32_t most;                                   // steps
    bool (*step)(uint32_t since);
};
constexpr float kStands = 126.6f, kLies = 42;         // Samus's place above the floor, and the ball's
constexpr float kFloor = -4100, kPassage = 10100, kEdge = 11500, kFarWall = 11600, kBelow = -4600;   // where the first level has the Morph Ball: a passage 100 high, and a step of 500 behind it
constexpr float kDeep = -7900, kShaft = 6285, kSecond = 6400, kDeeper = -8500, kSecondBlock = 7100;   // another passage, with a shaft 115 wide down to a third one, and a block in that
constexpr float kPowerBlock = 6500, kPowerBlockLies = -9000, kCave = -9200;   // and one of power bombs at the end of a cave below that
// She becomes the ball in the action of that name, and fire is pressed in the step after it has begun, or in the step `at_step`, and stays down for so long. That is a bomb, or as `shoots` says a shot.
bool rolls_up(uint32_t since, const char* action, bool in_air, bool runs, uint32_t held, uint32_t at_step = 0, bool shoots = false) {
    static uint32_t pressed = 0, became = 0;
    static size_t most = 0;
    static float fired = 0;
    static int shot = 0;
    static bool rolled = false;
    InputListener& to = dynamic_cast<CInputComponent*>(who().way(Way::kInput))->m_listener;
    if (!since) script::call("Game.ForceConvertToSamus"), pressed = became = 0, most = 0, shot = 0, rolled = false;
    if (since == 3) who().put_at({kPassage - 500, kFloor + kStands, at().z}), moves().set_speed({0, 0, 0});
    if (since >= 6 && since < 12) push(0, 1);        // she stands
    if (since < 30) return false;
    const uint32_t steps = since - 30, jumps = runs ? 14 : 2, down = in_air ? jumps + 8 : 0;
    const float last = dynamic_cast<const CGunComponent*>(game_entities().m_first_player.get()->way(Way::kGun))->m_gun->m_fired_at;
    if (steps && last != fired) ++shot;
    fired = last;
    if (runs && steps < down) push(1, 0);
    if (in_air && steps >= jumps && steps < jumps + 12) jump(steps - jumps);
    if (!became && steps >= down) twice_down(steps - down);
    const bool now = actions_of(*game_entities().m_first_player.get()).find(action) != std::string::npos;
    if (!pressed && (at_step ? steps == at_step : rolled && now && !is_ball())) pressed = since;
    rolled |= now;
    if (pressed && since == pressed) to.take({kInputY, InputEvent::kPressed, 0.0f, 1.0f});
    if (pressed && since - pressed < held) to.take({kInputY, InputEvent::kHeld, 0.0f, 1.0f});
    if (pressed && since - pressed == held) to.take({kInputY, InputEvent::kReleased, 0.0f, 0.0f});
    if (is_ball() && !became) became = since;
    most = std::max(most, bombs().size());
    if (!became || since < became + 60) return false;
    std::printf("%s: pressed at %u, the ball at %u, %zu bombs, %d shots\n", action, pressed - 30, became - 30, most, shot);
    check(rolled && pressed && pressed < became, std::string("fire is pressed while or before she plays ") + action);
    if (shoots) check(most == 0 && shot == 1, "fire pressed just before she rolls up is a shot, and no bomb");
    else check(most == 1 && shot == 0, std::string("fire pressed in ") + action + " lays one bomb as she is the ball, and she shoots none" + (held > 30 ? ", though it stays down" : ""));
    return true;
}

bool stood_in_passage = false, jumped_without = false;
float energy = 0;

const Part kParts[] = {
    {"she can't walk into the passage", 100, [](uint32_t since) {
        if (!since) who().put_at({kPassage - 300, kFloor + kStands, at().z});
        if (since > 30) push(1, 0);
        if (since < 90) return false;
        check(!is_ball() && at().x < kPassage && at().x > kPassage - 80 && std::abs(moves().real_speed.x) < 1, "Samus runs to the passage and stands before it");
        return true;
    }},
    // Three blocks close it, which a shot breaks for good.
    {"she shoots it free", 100, [](uint32_t since) {
        if (since < 4) push(0, -1);
        if (since == 8) check(!is_ball() && actions_of(who()) == "crouch crouch", "the stick down once makes her crouch");
        if (since >= 10 && since < 90 && since % 10 < 3) dynamic_cast<CInputComponent*>(who().way(Way::kInput))->m_listener.take({kInputY, static_cast<InputEvent>(since % 10 + 1), 0.0f, 1.0f});
        if (since < 95) return false;
        check(!is_ball(), "and shoot into the passage");
        return true;
    }},
    {"down once more", 60, [](uint32_t since) {
        if (since < 4) push(0, -1);
        if (since % 2 == 0) save(1000 + since);
        if (!is_ball()) return false;
        std::printf("the ball after %u steps, \"%s\"\n", since, actions_of(who()).c_str());
        const CEntity* const samus = game_entities().m_first_player.get();
        check(who().on && !samus->on && who().group == game_entities().m_scenario, "down once more makes her the ball, and Samus is off");
        check(model_is_seen(&who()) && !model_is_seen(samus), "the ball is seen, and she isn't");
        return true;
    }},
    {"through the passage", 250, [](uint32_t since) {
        const bool tries = since >= 40 && since < 60;
        if (since > 5 && !tries) push(1, 0);
        if (tries) push(0, 1), stood_in_passage |= !is_ball();
        if (since % 8 == 0) save(1100 + since);
        if (tries && since == 50) check(at().x > kPassage + 50 && at().x < kEdge && std::abs(at().y - kFloor - kLies) < 2, "it is in the passage and on its floor");
        if (at().x < kEdge + 20) return false;
        std::printf("through after %u steps, at %.1f %.1f, %.0f a second\n", since, double(at().x), double(at().y), double(moves().real_speed.x));
        check(is_ball() && !stood_in_passage, "with the stick up it stays the ball in there, where Samus has no room");
        return true;
    }},
    {"down the step", 100, [](uint32_t since) {
        push(since < 12 ? 1 : 0, 0);
        if (since % 6 == 0) save(1400 + since);
        if (since == 8) check(moves().in_air && moves().speed.y < -100 && std::abs(at().x - (kFarWall - kLies)) < 1, "it falls down the step, along the wall that stops it");
        if (since < 60) return false;
        std::printf("it lies at %.1f %.1f\n", double(at().x), double(at().y));
        check(is_ball() && !moves().in_air && std::abs(at().y - kBelow - kLies) < 2 && std::abs(moves().real_speed.x) < 1, "and comes to rest below without the stick");
        return true;
    }},
    {"up", 60, [](uint32_t since) {
        if (since < 4) push(0, 1);
        if (since % 3 == 0) save(1700 + since);
        if (since == 6) {
            std::printf("\"%s\"\n", actions_of(who()).c_str());
            check(!is_ball() && who().on && !game_entities().m_second_player.get()->on && model_is_seen(&who()) && !model_is_seen(game_entities().m_second_player.get()), "the stick up makes her Samus again");
        }
        if (since == 20) check(!moves().in_air && actions_of(who()) == "crouch crouch", "who crouches at first");
        if (since > 24 && since < 34) push(0, 1);
        if (since < 58) return false;
        check(actions_of(who()) == "relax relax" && !moves().in_air, "and stands up when it is pushed once more");
        return true;
    }},
    {"in a jump", 120, [](uint32_t since) {
        static uint32_t became = 0;
        if (!since) who().put_at({kPassage - 500, kFloor + kStands, at().z});
        if (since < 20) return false;                // the picture is dark on the way into another room, and the stick does nothing
        if (since < 32) jump(since - 20);
        if (since >= 28 && !became) twice_down(since - 28);
        if (since % 3 == 0) save(1800 + since);
        if (is_ball() && !became) {
            became = since;
            std::printf("the ball %u steps after the button\n", since - 20);
            check(moves().in_air, "down twice in a jump makes her the ball in the air");
        }
        if (since < 100) return false;
        check(is_ball() && !moves().in_air, "and it lands as the ball");
        return true;
    }},
    {"the jump button", 30, [](uint32_t since) {
        if (since < 12) jump(since);
        jumped_without |= moves().in_air || !is_ball();
        if (since < 25) return false;
        check(!jumped_without, "without the Spring Ball the ball doesn't jump");
        script::call("Game.SetItemAmount", {"morphball", "ITEM_SPRING_BALL", 1.0f});   // who plays has the items
        return true;
    }},
    {"the Spring Ball", 60, [](uint32_t since) {
        static float highest = -10000;
        if (since < 14) jump(since);
        highest = std::max(highest, at().y);
        if (since % 3 == 0) save(1900 + since);
        if (since < 45) return false;
        std::printf("the ball jumps %.1f high\n", double(highest - kFloor - kLies));
        check(is_ball() && !moves().in_air && highest - kFloor - kLies > 250, "with it the ball jumps, and lands as the ball");
        return true;
    }},
    {"no bomb", 30, [](uint32_t since) {
        if (since < 20) fire(since % 5);
        if (since < 25) return false;
        check(bombs().empty(), "without the item no bomb is laid");
        script::call("Game.SetItemAmount", {"morphball", "ITEM_WEAPON_BOMB", 1.0f});
        return true;
    }},
    {"bombs", 140, [](uint32_t since) {
        static size_t most = 0;
        static uint32_t went_off = 0;
        fire(since < 25 ? since % 5 : 4);
        const std::vector<CBombMovement*> all = bombs();
        most = std::max(most, all.size());
        if (since % 2 == 0) save(2000 + since);
        if (since == 3) check(all.size() == 1 && std::abs(all[0]->entity->place.place().x - at().x) < 1 && std::abs(at().y - all[0]->entity->place.place().y - 0.33f * who().mC0) < 0.01f,
                              "the fire button lays a bomb where the ball is");
        if (!went_off && !all.empty() && all[0]->m_went_off) {
            went_off = since;
            std::printf("a bomb goes off %u steps after the button\n", since);
        }
        if (since < 130) return false;
        check(most == 4, "four at most lie there, though the button is pressed five times");
        check(went_off > 20 && went_off < 30 && bombs().empty(), "each goes off, and then is gone");
        return true;
    }},
    // One under it, then one that it lay before it rolled a little to the right.
    {"the bomb jump", 160, [](uint32_t since) {
        static float highest = -10000, had = 0, began = 0;
        static uint32_t left = 0, landed = 0;
        auto& hers = *dynamic_cast<CPlayerLifeComponent*>(who().way(Way::kLife));
        if (!since) who().put_at({kPassage - 500, kFloor + kLies, at().z}), moves().set_speed({0, 0, 0}), began = at().x, had = hers.m_life;
        if (since % 80 >= 5) fire(since % 80 - 5);
        if (since % 2 == 0) save(2500 + since);
        highest = std::max(highest, at().y);
        if (!left && moves().in_air && since > 10) left = since;
        if (left && !landed && !moves().in_air) landed = since;
        if (since == 79) {
            std::printf("a bomb throws the ball %.1f high, %u steps after the button, and it lands after %u more, %.1f aside\n", double(highest - kFloor - kLies), left - 5, landed - left, double(at().x - began));
            check(is_ball() && !moves().in_air && std::abs(highest - kFloor - kLies - 300) < 20 && std::abs(at().x - began) < 1, "a bomb under it throws the ball as high as the Spring Ball does, straight up");
            check(hers.m_life == had, "and does it no harm");
            highest = -10000;
        }
        if (since >= 88 && since < 90) push(1, 0);
        if (since == 100) began = at().x;
        if (since < 155) return false;
        std::printf("the second %.1f high, and %.1f aside\n", double(highest - kFloor - kLies), double(at().x - began));
        check(at().x - began > 100 && !moves().in_air, "one beside it throws it away from there");
        return true;
    }},
    {"a shot before she rolls up", 140, [](uint32_t since) { return rolls_up(since, "crouch2mb", false, false, 1, 6, true); }},
    {"fire as she rolls up", 140, [](uint32_t since) { return rolls_up(since, "crouch2mb", false, false, 1); }},
    {"fire held as she rolls up", 140, [](uint32_t since) { return rolls_up(since, "crouch2mb", false, false, 40); }},
    {"fire as she rolls up in a fall", 160, [](uint32_t since) { return rolls_up(since, "fall2mb", true, false, 1); }},
    // Out of a spin she is the ball in the step that asks for it.
    {"fire as she rolls up in a spin", 160, [](uint32_t since) { return rolls_up(since, "spinfall2mb", true, true, 1, 30); }},
    {"a script", 90, [](uint32_t since) {
        if (!since) script::call("Game.ForceConvertToSamus");
        if (since == 3) check(!is_ball() && who().on, "a script can make the ball Samus again");
        if (since >= 30) twice_down(since - 30);
        return is_ball() && since > 30;
    }},
    {"into a gap", 90, [](uint32_t since) {
        if (!since) who().put_at({kShaft - 300, kDeep + kLies, at().z});
        push(1, 0);
        if (since % 4 == 0) save(1950 + since);
        if (at().x < kSecond + 30) return false;
        std::printf("in the third passage after %u steps, at %.1f %.1f\n", since, double(at().x), double(at().y));
        check(is_ball() && !moves().in_air && std::abs(at().y - kDeeper - kLies) < 2, "it falls through a gap in the floor and rolls into the passage at its end");
        return true;
    }},
    // The passage goes on behind a block that only bombs break.
    {"a block of bombs", 200, [](uint32_t since) {
        static const Block* block = nullptr;
        static uint32_t broke = 0;
        if (since < 60) push(1, 0);
        if (since == 58) {
            for (const auto& group : g_level_blocks->m_groups)
                for (const Block& each : group->m_blocks)
                    if (each.m_at.x == kSecondBlock && each.m_at.y == kDeeper) block = &each;
            check(block && block->m_kind == BlockKind::kBomb && block->m_state != BlockState::kBroken && std::abs(at().x - (kSecondBlock - kLies)) < 1, "a block of bombs stops the ball");
        }
        if (!block) return since > 60;
        if (since >= 60) fire(since - 60);
        if (since % 2 == 0) save(2200 + since);
        if (!broke && block->m_state == BlockState::kBroken) broke = since, std::printf("it breaks %u steps after the button\n", since - 60);
        if (broke) push(1, 0);
        if (at().x < kSecondBlock + 60) return false;
        check(broke > 80 && is_ball() && block->m_state == BlockState::kBroken, "a bomb breaks it, and the ball rolls on where it was");
        return true;
    }},
    // With R held the button lays these. The block lies in the corner of the cave, above its floor.
    {"a power bomb", 220, [](uint32_t since) {
        static const Block* block = nullptr;
        static const CPowerBombMovement* its = nullptr;
        static Vector3 began{0, 0, 0};
        static uint32_t went_off = 0, broke = 0, gone = 0;
        static float widest = 0, had = 0;
        const auto left = [] { return items_for(who())->amount(StringId("ITEM_WEAPON_POWER_BOMB_CURRENT")); };
        InputListener& to = dynamic_cast<CInputComponent*>(who().way(Way::kInput))->m_listener;
        auto& hers = *dynamic_cast<CPlayerLifeComponent*>(who().way(Way::kLife));
        if (since % 50 == 0) hers.set_life(99, true);   // the air down here is poison
        if (!since) {
            who().put_at({kPowerBlock - 500, kCave + kLies, at().z}), moves().set_speed({0, 0, 0});
            for (const auto& group : g_level_blocks->m_groups)
                for (const Block& each : group->m_blocks)
                    if (each.m_kind == BlockKind::kPowerBomb && each.m_at.x == kPowerBlock && each.m_at.y == kPowerBlockLies) block = &each;
            script::call("Game.SetItemAmount", {"morphball", "ITEM_WEAPON_POWER_BOMB_MAX", 5.0f});
        }
        if (since < 200) to.take({kInputR, since ? InputEvent::kHeld : InputEvent::kPressed, 0.0f, 1.0f});
        if (since >= 10 && since < 60 && since != 30) fire((since - 10) % 5);   // the first button and more of them
        if (since == 29) check(bombs().empty(), "with R held and no power bomb left none is laid");
        if (since == 30) script::call("Game.SetItemAmount", {"morphball", "ITEM_WEAPON_POWER_BOMB_CURRENT", 2.0f});
        if (since % 2 == 0) save(2800 + since);
        if (const auto all = bombs(); !its && !all.empty()) {
            its = dynamic_cast<const CPowerBombMovement*>(all[0]);
            began = at();
            check(its && all.size() == 1 && left() == 1, "with two left R and the fire button lay a power bomb, and one is left");
        }
        if (!its) return since > 60;
        if (!went_off && !its->m_waits) {
            went_off = since, had = hers.m_life;
            const FadeRectangle& flash = *g_game->m_second_fade.m_rectangle;
            check(g_game->m_second_fade.m_is_out && flash.m_to.r == 1 && flash.m_to.a > 0.1f, "it goes off with a white flash");
        }
        if (went_off && since == went_off + 2) check(hers.m_life == had, "which does the ball no harm");
        if (!gone && went_off) widest = std::max(widest, its->m_reach);
        if (!broke && block && block->m_state == BlockState::kBroken) broke = since;
        if (!gone && went_off && bombs().empty()) gone = since;
        if (since < 200) return false;
        std::printf("it goes off after step %u, its wave is %.0f wide, the block breaks at step %u, and it is gone at %u\n", went_off, double(widest), broke, gone);
        check(broke > went_off && gone > broke && widest >= 1500, "its wave breaks a block of power bombs at the end of the cave, and then it is gone");
        check(left() == 1, "the button lays no second one before that");
        check(is_ball() && std::hypot(at().x - began.x, at().y - began.y) < 1, "and the ball stays where it lies");
        return true;
    }},
    {"a creature", 160, [](uint32_t since) {
        static CEntity* whom = nullptr;
        static float had = 0;
        static Vector3 stays{0, 0, 0};           // it would walk on, or jump, before the bomb goes off
        if (!since) {
            const Vector3 there = game_entities().m_scenario->find(StringId("Hornoad_003"))->place.place();
            who().put_at({there.x, there.y + 100, at().z});
        }
        if (since == 60) {
            for (CEntity* const each : game_entities().m_enemies) {
                const Vector3 its = each->place.place();
                if (life_of(*each) && !life_of(*each)->is_dead() && (!whom || std::hypot(its.x - at().x, its.y - at().y) < std::hypot(whom->place.place().x - at().x, whom->place.place().y - at().y))) whom = each;
            }
            if (!whom) return check(false, "a creature is there"), true;
            had = life_of(*whom)->m_life, stays = whom->place.place();
        }
        if (since < 60) return false;
        whom->put_at(stays);
        if (since < 90) who().put_at({whom->place.place().x, whom->place.place().y + 60, at().z}), moves().set_speed({0, 0, 0});
        fire(since - 60);
        if (since < 110) return false;
        std::printf("a %s had energy %.0f, and has %.0f\n", whom->actor_class->name.c_str(), double(had), double(life_of(*whom)->m_life));
        return check(life_of(*whom)->m_life < had, "a bomb hurts a creature"), true;
    }},
    {"spikes", 120, [](uint32_t since) {
        auto& hers = *dynamic_cast<CPlayerLifeComponent*>(who().way(Way::kLife));
        static bool thrown = false;
        if (!since) hers.set_life(99, true), energy = hers.m_life;
        if (since == 0 || since == 30) who().put_at(middle_of("TG_SP_Spikes_003")), moves().set_speed({0, 0, 0});
        push(-1, 0);
        if (hers.m_life < energy && !thrown) {
            thrown = true;
            std::printf("spikes after %u steps, speed %.1f %.1f, energy %.1f to %.1f\n", since, double(moves().speed.x), double(moves().speed.y), double(energy), double(hers.m_life));
            check(is_ball() && moves().speed.x > 100, "spikes hurt the ball, and throw it away from them");
        }
        if (since < 110) return false;
        check(thrown && is_ball(), "it stays the ball");
        return true;
    }},
    {"the end", 500, [](uint32_t since) {
        auto& hers = *dynamic_cast<CPlayerLifeComponent*>(who().way(Way::kLife));
        static uint32_t died = 0;
        if (!since) hers.set_life(5, true), who().put_at(middle_of("TG_SP_Spikes_003")), moves().set_speed({0, 0, 0});
        if (!died) push(-1, 0);
        if (hers.is_dead() && !died) died = since;
        if (died && since == died + 3) {
            std::printf("dies after %u steps, \"%s\"\n", died, actions_of(who()).c_str());
            check(!is_ball() && who().on && actions_of(who()).find(hers.m_death_action.c_str()) != std::string::npos, "as the ball loses its last energy it is Samus who plays her end");
        }
        // The menu asks whether to go on, with yes chosen; samus_dies has the button's way to it.
        auto* const menu = static_cast<CIngameMenu*>(static_cast<const IngameMode*>(g_game->find_mode(String("INGAME")))->m_menu.get());
        if (menu && menu->m_state == CIngameMenu::kAfterDeath && !menu->m_is_changing) {
            WidgetEvent yes;
            menu->on_activated(yes);
        }
        if (!died || hers.is_dead() || since < died + 170) return false;
        check(!is_ball() && who().on && actions_of(who()).find("waiting") != std::string::npos, "she stands at the checkpoint again, the ship");
        return true;
    }},
};

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    // As Init.CreateNewGameData does, less the profile. That the level is asked for here, and not by the title's menu, is this test's own way.
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame < kPut || !game_entities().m_player.get()) return;
    if (frame == kPut) script::call("Game.SetItemAmount", {"Samus", "ITEM_MORPH_BALL", 1.0f});
    static size_t now = 0;
    static uint32_t began = kPut;
    if (now == std::size(kParts)) return;
    const Part& part = kParts[now];
    if (std::getenv("MSR_TRACE")) std::printf("%u %s %u: %s %.1f %.1f speed %.0f %.0f %s energy %.0f\n", frame, part.name, frame - began, is_ball() ? "ball" : "samus", double(at().x), double(at().y), double(moves().speed.x), double(moves().speed.y), actions_of(who()).c_str(), double(dynamic_cast<CLifeComponent*>(who().way(Way::kLife))->m_life));
    const bool late = frame - began >= part.most;
    if (late) check(false, std::string(part.name) + ": it takes too long");
    const bool over = late || part.step(frame - began);
    send_stick();
    if (!over) return;
    ++now, began = frame + 1;
}

}  // namespace

// The run asks this one each step what is pressed; here it looks instead.
msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput&) { at_step(frame); }

int main() {
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    if (pictures && !start_unseen()) return 1;
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-ball-in-play-" + std::to_string(std::random_device()()));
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
    if (right != 50 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 50 && !wrong ? 0 : 1;
}
