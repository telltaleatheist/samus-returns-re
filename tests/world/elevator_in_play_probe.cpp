// The game itself, without a window: Samus rides the elevator of the first level. She walks onto it, it goes down under her and asks; at no she walks off, at yes it takes her along, the map of the world shows
// where she is and how the elevator goes, and the next level comes. There she stands on its elevator with what she had, walks off, and rides back. The pool that is above the elevator until the seal has drained it is taken away. After the first ride a checkpoint was kept, and a save goes on from there.
// With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card: asks, ride, arrival and rides_back. The dump is MSR_DUMP's; saves go into a folder made for this.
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
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/engine/saving.h"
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
#include "game/graphics/model_in_pass.h"
#include "game/graphics/scene.h"
#include "game/graphics/world_drawer.h"
#include "game/input/inputs.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/widget_event.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/animation_component.h"
#include "game/world/entity_lists.h"
#include "game/world/elevator_component.h"
#include "game/world/input_component.h"
#include "game/world/grab_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading.h"
#include "game/world/model_component.h"
#include "game/world/player_life.h"
#include "game/world/samus_movement.h"
#include "game/world/smart_object.h"
#include "game/world/start_point.h"
#include "game/world/scenario.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kFrames = 4200;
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

// The level with the menus over it, and below it the touch screen.
void save(const std::string& name) {
    if (!pictures) return;
    keeper.told.clear();
    gfx::Renderer* const before = std::exchange(g_renderer, &keeper);
    ScenePass& world = *g_frame_drawing->m_scene->m_passes[kPassWorld];
    reset_drawing(*g_frame_drawing->m_drawer);
    g_frame_drawing->m_drawer->tell_frame();
    world.draw();
    for (const auto pass : {kPassTop, kPassTouch}) g_frame_drawing->m_scene->m_passes[pass]->draw();
    g_renderer = before;
    static gfx::GraphicsCard::Failure failure;
    static const auto card = gfx::GraphicsCard::open(&failure, true);
    if (!card) return check(false, "the graphics card opens");
    static const gfx::GraphicsCard::Picture picture = card->make_picture(gfx::SettingsRenderer::kAcross, gfx::SettingsRenderer::kTopLength);
    static const gfx::GraphicsCard::Picture touch = card->make_picture(gfx::SettingsRenderer::kAcross, gfx::SettingsRenderer::kBottomLength);
    {
        gfx::SettingsRenderer renderer(card.get());
        renderer.draw_in(picture, touch);
        for (const bool below : {false, true}) renderer.clear({below, true, true, {0, 0, 0, 1}, 1});
        for (Told one : keeper.told) {
            if (one.clear) {
                renderer.clear(*one.clear);
                continue;
            }
            one.settings.changed = ~0u;
            renderer.draw(one.settings, one.draw);
        }
    }
    for (const auto& [from, which] : {std::pair{picture, ""}, std::pair{touch, "_touch"}}) {
        gfx::Image out;
        if (!card->read(from, &out) || !out.upright().save_png(std::string(pictures) + "/elevator_" + name + which + ".png")) check(false, "a picture is saved");
    }
}

CEntity& who() { return *game_entities().m_player.get(); }
Vector3 at() { return who().place.place(); }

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
CEntity* one_called(const char* name) {
    CEntity* const its = game_entities().find(StringId(name), 0xFF);
    return its && !its->is_going ? its : nullptr;
}
float has(const char* item) { return static_cast<const CInventoryComponent*>(who().way(Way::kInventory))->amount(StringId(item)); }
CLifeComponent& life() { return *dynamic_cast<CLifeComponent*>(who().way(Way::kLife)); }
void put(Vector3 to, float facing = 1) { who().put_at(ground_under(who(), to)), who().place.take_angles({0, facing * 1.5707964f, 0}); }

const CIngameMenu& menu() { return *static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get()); }
std::string kept_start() {
    String start("");
    g_game->m_checkpoint_board.get(StringId("PLAYER").hash(), StringId("StartPoint"), &start);
    return start.c_str();
}
void enter(const char* start) { g_game->ask_for_scenario(String("c10_samus"), String("s000_surface"), String(start), StringId("samus"), 0, String(""), String("")); }

SDL_Joystick* pad = nullptr;
void press_a(bool on) {
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[0][0]), on);
    SDL_UpdateJoysticks();
}
void press_b(bool on) {
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[1][0]), on);
    SDL_UpdateJoysticks();
}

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
    static bool deaf = false;
    static float y = 0, moved = 0;
    static uint32_t there = 0;
    if (!since) hold = {}, ride = {}, deaf = false, y = at().y, moved = 0, there = 0;
    press_a(since < 40 && since % 8 == 0 && menu().m_message.m_is_open);
    look_at_ride();
    if (is_in(from) && usable_of(from)->state() == CUsableComponent::kIsUsed) deaf |= dynamic_cast<CInputComponent*>(who().way(Way::kInput))->is_input_ignored();
    if (is_in(from)) look_at_hold(from);
    if (is_in(from)) moved = std::max(moved, std::fabs(at().y - y));
    if (since == 60 && picture) save(picture);
    if (since == 110 && picture) save((std::string(picture) + "_moves").c_str());
    if (!is_in(to)) return false;
    if (!there) there = since, std::printf("  the other level is there after %u steps; she had moved %.0f\n", since, double(moved));
    if (since < there + 2) return false;
    check_hold(60);
    check(moved > 600, "that is far out of sight");
    check(deaf && ride.steps > 30 && ride.was_seen, "she can't leave it, and the map of the world shows it: " + std::to_string(ride.steps) + " steps");
    check(&from == &kUpper ? ride.down > ride.up * 5 : ride.up > ride.down * 5, "the light runs the way the elevator goes: " + std::to_string(ride.down) + " steps down, " + std::to_string(ride.up) + " up");
    return true;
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

struct Part {
    const char* name;
    uint32_t most;
    bool (*step)(uint32_t since);
};
const Part kParts[] = {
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
        save("asks");
        return true;
    }},
    {"says no", 200, [](uint32_t since) {
        press_b(since < 40 && since % 8 == 0 && menu().m_message.m_is_open);
        if (menu().m_state != CIngameMenu::kPlay || menu().m_is_changing || usable_of(kUpper)->state() != CUsableComponent::kIdle) return false;
        check(is_in(kUpper) && !menu().m_elevator.get(), "at no she stays, and the HUD is there again after " + std::to_string(since) + " steps");
        return true;
    }},
    {"walks off", 200, [](uint32_t since) { return walks_off(since, kUpper, 1); }},
    {"walks onto it again", 300, [](uint32_t since) { return walks_onto(since, kUpper); }},
    {"rides down", 900, [](uint32_t since) { return rides(since, kUpper, kLower, "ride"); }},
    {"arrives", 500, [](uint32_t since) { return arrives(since, kLower, "arrival"); }},
    {"walks off below", 200, [](uint32_t since) { return walks_off(since, kLower, -1); }},
    {"walks onto it below", 300, [](uint32_t since) {
        if (!since) {                                // it is on a pillar, and she fell beside it
            const Vector3 there = one_called(kLower.platform)->place.place();
            put({there.x - 150, there.y + 200, 0});
        }
        return walks_onto(since, kLower);
    }},
    {"rides up", 900, [](uint32_t since) { return rides(since, kLower, kUpper, "rides_back"); }},
    {"arrives above", 500, [](uint32_t since) { return arrives(since, kUpper, nullptr); }},
    {"a save", 100, [](uint32_t since) {
        if (!since) check(g_game->save(String("AProbe"), String("[MANTAIN]"), true, {}), "the game is saved");
        if (since < 60) return false;
        check(g_game->read_profile_file(String("profile0"), true) && g_game->go_on_from_save(), "and goes on from its files");
        return true;
    }},
    {"after Continue", 300, [](uint32_t since) {
        if (since < 100 || !is_in(kUpper)) return false;
        const CEntity* const start = one_called(kUpper.start);
        std::printf("  she is at %.0f %.0f, the start point at %.0f %.0f\n", double(at().x), double(at().y), double(start->place.place().x), double(start->place.place().y));
        check(std::hypot(start->place.place().x - at().x, start->place.place().y - at().y) < 100 && has_all(), "she stands at the elevator, with all of it");
        push(1, 0);
        return true;
    }},
};

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        enter("StartPoint0");
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame < kPut || !game_entities().m_player.get()) return;
    // In play the seal has drained it by then, which isn't ported.
    if (CEntity* const pool = one_called("LE_HazarousPool")) game_entities().delete_later(*pool);
    static size_t now = 0;
    static uint32_t began = kPut;
    if (now == std::size(kParts)) return;
    const Part& part = kParts[now];
    if (std::getenv("MSR_TRACE") && (frame - began) % 10 == 0)
        std::printf("%u %s %u: %s %.1f %.1f %s energy %.0f\n", frame, part.name, frame - began, std::to_string(menu().m_state).c_str(), double(at().x), double(at().y), actions_of(who()).c_str(), double(life().m_life));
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
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-elevator-in-play-" + std::to_string(std::random_device()()));
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        saving().keep_in(saves.get());
        build_classes();
        if (!files->sets_read || !load_tunables(files->devices)) return std::fprintf(stderr, "the dump's files can't be read\n"), 1;
        SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0"), SDL_SetHint(SDL_HINT_JOYSTICK_MFI, "0");   // none of the ones on the desk
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
        PcInput input{ControlSettings{}};
        SDL_VirtualJoystickDesc what;
        SDL_INIT_INTERFACE(&what);
        what.type = SDL_JOYSTICK_TYPE_GAMEPAD, what.naxes = SDL_GAMEPAD_AXIS_COUNT, what.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD) || !input.start()) return std::fprintf(stderr, "SDL has no gamepads: %s\n", SDL_GetError()), 1;
        const SDL_JoystickID id = SDL_AttachVirtualJoystick(&what);
        pad = id ? SDL_OpenJoystick(id) : nullptr;
        if (!pad) return std::fprintf(stderr, "SDL has no made-up gamepad: %s\n", SDL_GetError()), 1;
        for (const auto trigger : {SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER}) SDL_SetJoystickVirtualAxis(pad, trigger, SDL_JOYSTICK_AXIS_MIN);
        MadeUpInput looks{{}};
        run_game(kFrames, input, *files, nullptr, &looks);
        saving().keep_in(nullptr);
        SDL_CloseJoystick(pad);
        SDL_DetachVirtualJoystick(id);
    }
    std::filesystem::remove_all(folder);
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != 29 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 29 && !wrong ? 0 : 1;
}
