// The game itself, without a window, in Area 2. A moto walks to and fro on its ground while Samus is far off, charges as she stands before it, and hurts her. A rock icicle hangs still until she is under
// it, falls a second later, and breaks on the ground. Samus is put where she is needed. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card. The dump is MSR_DUMP's; saves go
// into a folder made for this.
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
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/draw.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/drawer.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/scene.h"
#include "game/graphics/world_drawer.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/actor_class.h"
#include "game/world/animation_component.h"
#include "game/world/entity_lists.h"
#include "game/world/enemy_movement.h"
#include "game/world/life_component.h"
#include "game/world/moto_ai.h"
#include "game/world/rock_icicle.h"
#include "game/world/start_point.h"
#include "game/world/scenario.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kFrames = 2200;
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
void save(const std::string& name) {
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
    if (!card->read(picture, &out) || !out.upright().save_png(std::string(pictures) + "/" + name + ".png")) check(false, "a picture is saved");
}

void save_some(uint32_t since) { if (since % 6 == 0) save("charge_" + std::to_string(since)); }

std::string actions_of(const CEntity& of) {
    std::string all;
    if (const auto* const its = dynamic_cast<const CAnimationComponent*>(of.way(Way::kAnimation)); its && its->m_tree)
        for (const CAnimatedNode* const node : its->m_tree->m_animated)
            if (node->m_runs && node->m_playing.m28) all += (all.empty() ? "" : " ") + std::string(node->m_playing.m28->name.c_str());
    return all;
}

CEntity& who() { return *game_entities().m_player.get(); }
Vector3 at() { return who().place.place(); }

// The one of that kind nearest to x of those in play.
CEntity* nearest(const char* kind, float x) {
    CEntity* found = nullptr;
    for (const EntityPointer& each : game_entities().m_scenario->m_inside) {
        CEntity* const one = each.get();
        if (!one || !one->actor_class || one->actor_class->name != StringId(kind)) continue;
        if (!found || std::abs(one->place.place().x - x) < std::abs(found->place.place().x - x)) found = one;
    }
    return found;
}

// Samus stands there from now on, not falling.
void put_her(float x, float from_y) {
    who().put_at(ground_under(who(), {x, from_y, at().z}));
    static_cast<CMovementComponent*>(who().way(Way::kMovement))->set_speed({0, 0, 0});
}

enum class Leg { kWalks, kCharges, kHangs, kFalls, kDone } leg = Leg::kWalks;
uint32_t began = kPut;
void next(uint32_t frame) { leg = Leg(int(leg) + 1), began = frame + 1; }

constexpr Vector2 kMoto{3100, 5850}, kIcicle{1600, 1900};   // where they are made
constexpr float kAside = 900;

void moto(uint32_t frame) {
    static float least = 0, most = 0, energy = 0, from = 0, fastest = 0, last = 0;
    static int turns = 0;
    static bool charges = false, right_before = false;
    static uint32_t charged_at = 0;
    const uint32_t since = frame - began;
    static EntityHandle handle;
    if (since == 60 && leg == Leg::kWalks) handle = EntityHandle(nearest("moto", kMoto.x));
    CEntity* const it = handle.get();
    auto* const ai = it ? dynamic_cast<CMotoAIComponent*>(it->way(Way::kAI)) : nullptr;
    if (leg == Leg::kWalks) who().put_at({kMoto.x - kAside, kMoto.y + 300, at().z});
    if (since < 60 && leg == Leg::kWalks) return;
    if (!ai) return since > 200 ? (check(false, "there is a moto"), leg = Leg::kHangs, began = frame + 1, void()) : void();
    const float x = it->place.place().x;
    const bool right = it->place.angles().y > 0;
    if (since == 60 && leg == Leg::kWalks) least = most = x, right_before = right, save("moto");
    if (leg == Leg::kWalks) {
        least = std::min(least, x), most = std::max(most, x);
        if (right != right_before) ++turns, right_before = right;
        if (since < 660 && turns < 3) return;
        std::printf("  %u: it went from %.0f to %.0f, turned %d times, plays \"%s\"; its path has %u points\n", frame, double(least), double(most), turns, actions_of(*it).c_str(), ai->m_path.m_points.size());
        check(most - least > 100 && turns > 1, "with her far off it walks to and fro");
        last = x;
        return next(frame);
    }
    const float side = right ? 1.0f : -1.0f;
    if (!charges && (since == 0 || (since % 120 == 0 && std::abs(x - at().x) > 500))) {
        const float there = x + side * 250;
        put_her(there, it->place.place().y + 100), energy = life_of(who())->life();
    }
    const std::string plays = actions_of(*it);
    if (since % 20 == 0) std::printf("  %u: at %.0f, she at %.0f, \"%s\"\n", frame, double(x), double(at().x), plays.c_str());
    if (!charges && plays.find("attackcharge") != std::string::npos) charges = true, charged_at = frame, from = x, save("charge_begins");
    if (charges) fastest = std::max(fastest, std::abs(x - last)), save_some(frame - charged_at);
    last = x;
    const float lost = energy - life_of(who())->life();
    if (!(lost > 0) && since < 700) return;
    std::printf("  %u: it charged at %u from %.0f to %.0f, at most %.1f a step, and took %.0f\n", frame, charged_at, double(from), double(x), double(fastest), double(lost));
    save("charge_hits");
    check(charges, "with her before it it charges");
    check(fastest > 8, "quickly");
    check(lost > 0, "and hurts her");
    next(frame);
}

void icicle(uint32_t frame) {
    static EntityHandle handle;
    static float home = 0, lowest = 0;
    static uint32_t left_at = 0;
    static bool broke = false;
    const uint32_t since = frame - began;
    if (leg == Leg::kHangs) {
        who().put_at({kIcicle.x + kAside, kIcicle.y - 100, at().z});
        if (since < 60) return;
        CEntity* const it = nearest("rockicicle", kIcicle.x);
        const auto* const ai = it ? dynamic_cast<const CRockIcicleAIComponent*>(it->way(Way::kAI)) : nullptr;
        if (!ai) return since > 200 ? (check(false, "there is an icicle"), leg = Leg::kDone, void()) : void();
        if (since == 60 || !handle.get()) handle = EntityHandle(it), home = lowest = it->place.place().y;
        if (since < 150) return;
        std::printf("  it hangs at %.0f, %.0f, over the ground at %.0f, \"%s\"\n", double(it->place.place().x), double(home), double(ai->m_ground.y), actions_of(*it).c_str());
        check(it->place.place().y == home && home - ai->m_ground.y > 100, "with her far off it hangs still");
        return next(frame);
    }
    CEntity* const it = handle.get();
    const bool lives = it && it->on && !it->is_going;
    if (since == 0) put_her(kIcicle.x + 60, home - 50);
    if (lives) {
        const float y = it->place.place().y;
        if (since == 20) save("icicle_hangs");
        if (!left_at && y < home - 5) left_at = since;
        if (left_at && (since - left_at) % 5 == 0) save("icicle_" + std::to_string(since - left_at));
        lowest = std::min(lowest, y);
        broke = broke || actions_of(*it).find("in") == 0;
        if (since % 15 == 0) std::printf("  %u: at %.0f, \"%s\"\n", since, double(y), actions_of(*it).c_str());
        if (since < 400) return;
    }
    std::printf("  it left after %u steps, fell to %.0f, broke %d, gone after %u\n", left_at, double(lowest), broke, since);
    check(left_at > 25 && left_at < 90, "with her under it it falls a second later");
    check(home - lowest > 100, "to the ground");
    check(!lives, "and breaks there");
    next(frame);
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s020_area2"), String("ST_CheckPoint_007"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;       // the game would restart first
    }
    if (frame < kPut || !game_entities().m_player.get() || leg == Leg::kDone) return;
    if (frame == kPut) g_renderer = &nothing;
    leg < Leg::kHangs ? moto(frame) : icicle(frame);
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
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-moto-in-play-" + std::to_string(std::random_device()()));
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
    if (right != 9 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 9 && !wrong ? 0 : 1;
}
