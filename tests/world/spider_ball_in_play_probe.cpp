// The game itself, without a window, in Area 1. Samus takes the Spider Ball where it lies, is the ball, and with its button held rolls from the floor up a wall; let go, it falls. Then she falls
// along the wall of the shaft below the last save station, holds on to it, and climbs by the stick alone: up the wall, along the underside of the ledge that hangs over it, round the ledge's edge and on to its top.
// The dust that it leaves and its glow are looked for. It prints what is so on the way. With MSR_PICTURES, a folder, pictures of it are saved there, which asks the graphics card. The dump is MSR_DUMP's; saves go into a folder made for this.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>

#include "app/run_game.h"
#include "check.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/graphics/draw.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/drawer.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/scene.h"
#include "game/graphics/world_drawer.h"
#include "game/engine/fades.h"
#include "game/input/inputs.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/widget_event.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/actor_class.h"
#include "game/world/ball_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading.h"
#include "game/world/player_life.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"
#include "new_item_page.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kFrames = 1150;
int right = 0, wrong = 0;
std::string wrong_ones;

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
    if (!good) wrong_ones += "WRONG: " + what + "\n";
}

struct Nothing : gfx::Renderer {
    void draw(const gfx::DrawSettings&, const gfx::Draw&) override {}
} nothing;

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
    if (!card->read(picture, &out) || !out.upright().save_png(std::string(pictures) + "/spider_" + std::to_string(frame) + ".png")) check(false, "a picture is saved");
}

CEntity& who() { return *game_entities().m_player.get(); }
bool is_ball() { return &who() == game_entities().m_second_player.get(); }
Vector3 at() { return who().place.place(); }
CInventoryComponent& items() { return *dynamic_cast<CInventoryComponent*>(who().way(Way::kInventory)); }

bool is_seen(const char* effect) {
    auto* const effects = dynamic_cast<CFXComponent*>(who().way(Way::kFX));
    const HeldEffect* const its = effects ? effects->effect(StringId(effect)) : nullptr;
    return its && its->m_object.m_on;
}

// What a player presses, by the keys that the settings have for it from the start.
PcInput* keys = nullptr;
std::array<bool, kControlCount> wants{};
void push(float x, float y) { wants[kCircleRight] |= x > 0, wants[kCircleLeft] |= x < 0, wants[kCircleUp] |= y > 0, wants[kCircleDown] |= y < 0; }
void send_keys() {
    static std::array<bool, kControlCount> before{};
    for (size_t i = 0; i < wants.size(); ++i) {
        if (wants[i] == before[i]) continue;
        SDL_Event event{};
        event.key.type = wants[i] ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        event.key.scancode = SDL_GetScancodeFromName(ControlSettings{}.keys[i][0].c_str()), event.key.down = wants[i];
        keys->handle_event(event);
    }
    before = std::exchange(wants, {});
}

enum class Leg { kTakes, kIsBall, kRollsUp, kLetsGo, kCatchesWall, kClimbs, kUnderLedge, kRoundEdge, kOnTop, kDone } leg = Leg::kTakes;
uint32_t began = kPut;
void next(uint32_t frame) {
    const Vector3 now = at();
    std::printf("  %u: leg %d is over, at %.0f, %.0f\n", frame, int(leg), double(now.x), double(now.y));
    leg = Leg(int(leg) + 1), began = frame + 1;
}

void go_on(uint32_t frame) {
    static const StringId kSpider("ITEM_SPIDER_BALL");
    static float floor_y = 0;
    const uint32_t since = frame - began;
    const auto* const ball = is_ball() ? dynamic_cast<const CMorphBallMovement*>(who().way(Way::kMovement)) : nullptr;
    const Vector3 up = ball ? Vector3{-ball->kept_touch.m_contact.m_toward.x, -ball->kept_touch.m_contact.m_toward.y, 0} : Vector3{0, 0, 0};
    const bool holds = ball && ball->moves_as == BallWay::kHolds;
    if (since > 700) {
        check(false, "leg " + std::to_string(int(leg)) + " ends");
        return next(frame);
    }
    if (std::getenv("MSR_TELL") && frame % 10 == 0) std::printf("    %u: %.0f, %.0f way %d up %.2f %.2f\n", frame, double(at().x), double(at().y), ball ? int(ball->moves_as) : 0, double(up.x), double(up.y));
    switch (leg) {
        case Leg::kTakes: {
            if (!since) {
                CEntity* const item = game_entities().m_scenario->find(StringId("LE_PowerUp_SpiderBall"));
                if (!item) return check(false, "the Spider Ball lies there"), leg = Leg::kDone, void();
                const Vector3 there = item->place.place();
                check(items().amount(kSpider) == 0, "she comes without the Spider Ball");
                who().put_at({there.x, there.y + 110, at().z});
            }
            const auto& menu = *static_cast<const CIngameMenu*>(static_cast<const IngameMode*>(g_game->find_mode(String("INGAME")))->m_menu.get());
            wants[new_page_is_read(menu) ? kB : kA] = since % 16 < 2;   // it answers the message, and leaves the page for what is new
            if (since < 60 || items().amount(kSpider) < 1 || g_game->is_paused() || is_on_new_page(menu)) return;
            check(items().amount(kSpider) == 1, "she takes it and has it");
            items().set(StringId("ITEM_MORPH_BALL"), 1);
            who().put_at({14000, 4400, at().z});
            return next(frame);
        }
        case Leg::kIsBall:
            if (since > 40 && ((since - 40) % 60 < 4 || ((since - 40) % 60 >= 8 && (since - 40) % 60 < 12))) push(0, -1);
            if (!ball || since < 120) return;
            check(true, "she is the ball");
            floor_y = at().y;
            return next(frame);
        case Leg::kRollsUp:
            wants[kL] = true;
            up.x < -0.7f && since > 5 ? push(0, 1) : push(1, 0);
            if (since == 1) save(frame);
            if (since == 6) check(is_seen("transformation") && is_seen("transformation_glow"), "it glows as it becomes the Spider Ball"), save(frame);
            if (at().y < floor_y + 170) return;
            check(holds && up.x < -0.7f, "with the button held it rolls from the floor up a wall");
            return next(frame);
        case Leg::kLetsGo:
            if (since < 40) return;
            save(frame);
            check(ball && !holds && at().y < floor_y + 170, "let go it falls");
            who().put_at({2958, 6900, at().z});
            return next(frame);
        case Leg::kCatchesWall:
            wants[kL] = since > 5;
            if (since < 20) return;
            check(holds && up.x > 0.7f, "falling along a wall it takes hold of it");
            floor_y = at().y;
            return next(frame);
        case Leg::kClimbs:
            wants[kL] = true;
            push(0, 1);
            if (since == 40) check(is_seen("rolldust"), "dust is seen as it climbs"), save(frame);
            if (!holds || up.y > -0.7f) return;
            check(at().y > floor_y + 400, "it climbs to the ledge that hangs over the shaft");
            return next(frame);
        case Leg::kUnderLedge:
            wants[kL] = true;
            push(1, 0);
            if (since == 15) save(frame);
            if (!holds || up.y < -0.7f) return;
            check(at().x > 3100, "goes along under that");
            return next(frame);
        case Leg::kRoundEdge:
            wants[kL] = true;
            push(0, 1);
            if (!holds || up.y < 0.9f) return;
            check(true, "round its edge");
            return next(frame);
        case Leg::kOnTop:
            if (since < 90) return push(-1, 0);
            check(!is_seen("rolldust"), "and the dust is over");
            check(ball && !holds && ball->on_ground && at().y > 7600 && at().x < 3200, "and is on its top, where the way to the save station goes on");
            return next(frame);
        case Leg::kDone: return;
    }
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s010_area1"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;       // the game would restart first
    }
    if (frame < kPut || !game_entities().m_player.get()) return;
    if (frame == kPut) g_renderer = &nothing;
    if (leg == Leg::kDone) return;
    if (auto* const life = dynamic_cast<CLifeComponent*>(who().way(Way::kLife))) life->set_life(life->most(), false);
    for (const EntityPointer& each : game_entities().m_scenario->m_inside)   // a hit of theirs makes it let go
        if (each.get() && each.get()->actor_class && each.get()->actor_class->name == StringId("gullugg")) each.get()->turn(false);
    go_on(frame);
    send_keys();
}

}  // namespace

// The run asks this one each step what is pressed; here it looks instead.
msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput& input) { keys = &input, at_step(frame); }

int main() {
    if (pictures && !start_unseen()) return 1;
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-spider-ball-in-play-" + std::to_string(std::random_device()()));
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
    if (right != 14 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 14 && !wrong ? 0 : 1;
}
