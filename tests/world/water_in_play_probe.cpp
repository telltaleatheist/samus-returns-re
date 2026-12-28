// The game itself, without a window, in the second level: Samus runs into a pool. It slows her, she runs with her actions for water, and out of it all is as it was; with the Gravity
// Suit none of that. Then she is held in a hot room and in the lava on its floor, with and without the suits, and loses energy or doesn't.
// With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card. The dump is MSR_DUMP's; saves go into a folder made for this.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>
#include <string_view>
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
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/life_component.h"
#include "game/world/movement.h"
#include "game/world/start_point.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kSteps = 720;
constexpr int kAcross = gfx::SettingsRenderer::kAcross, kLength = gfx::SettingsRenderer::kTopLength;
const char* const pictures = std::getenv("MSR_PICTURES");
int right = 0, wrong = 0;
std::string wrong_ones;

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
    if (!good) wrong_ones += "WRONG: " + what + "\n";
}

struct Told {
    gfx::DrawSettings settings;
    gfx::Draw draw;
};
struct Keeper : gfx::Renderer {
    std::vector<Told> told;
    void draw(const gfx::DrawSettings& settings, const gfx::Draw& draw) override { told.push_back({settings, draw}); }
} keeper;

// The level alone.
void save(const std::string& name) {
    if (!pictures) return;
    keeper.told.clear();
    reset_drawing(*g_frame_drawing->m_drawer);
    g_frame_drawing->m_drawer->tell_frame();
    g_frame_drawing->m_scene->m_passes[kPassWorld]->draw();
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
    if (!card->read(picture, &out) || !out.upright().save_png(std::string(pictures) + "/" + name + ".png")) check(false, "a picture is saved");
}

std::string actions_of(const CEntity& of) {
    std::string all;
    if (const auto* const its = dynamic_cast<const CAnimationComponent*>(of.way(Way::kAnimation)); its && its->m_tree)
        for (const CAnimatedNode* const node : its->m_tree->m_animated)
            if (node->m_runs && node->m_playing.m28) all += (all.empty() ? "" : " ") + std::string(node->m_playing.m28->name.c_str());
    return all;
}


void push(CEntity& who, float x) {
    if (auto* const input = dynamic_cast<CInputComponent*>(who.way(Way::kInput)))
        for (const uint64_t key : {kInputStickX, kInputStickXFull}) input->m_listener.take({key, InputEvent::kHeld, 0.0f, x});
}
void has(const char* suit, bool it) { script::call("Game.SetItemAmount", {"Samus", suit, it ? 1.0f : 0.0f}); }

// A moheek goes along the pool's walls and rams her: thrown up, she neither turns nor runs in the water.
void takes_out_moheeks() {
    for (CEntity* const one : game_entities().m_stepped.m_entities)
        if (one && one->on && std::string_view(one->name.c_str()).find("moheekwall") != std::string_view::npos) one->turn(false);
}

// She runs off the start into the pool beside it, turns in it, and runs back to its edge.
float on_land = 0;
void runs_into_water(uint32_t step, CEntity& samus, bool suit) {
    constexpr uint32_t kRuns = 40, kTurns = 80, kEnds = 125;
    static float before = 0, in_water = 0;
    static bool acts = false, above = false;
    const std::string name = suit ? "suit" : "water";
    const float x = samus.place.place().x;
    if (step == 0) has("ITEM_GRAVITY_SUIT", suit), samus.put_at(ground_under(samus, {6450, 6200, 0})), in_water = 0, acts = false, above = true;
    takes_out_moheeks();
    if (step >= kRuns) push(samus, step < kTurns ? 1.0f : -1.0f);
    const bool under = g_game->m_waters > 0, runs = plays_action(samus, "run") || plays_action(samus, "waterrun");
    if (step > kRuns && step < kTurns && !under && runs) on_land = std::max(on_land, std::abs(x - before));
    if (step > kTurns && under && runs) in_water = std::max(in_water, std::abs(x - before));
    acts |= plays_action(samus, "waterrun");
    if (above && under) std::printf("  %s: into it at step %u, \"%s\"\n", name.c_str(), step, actions_of(samus).c_str()), above = false;
    if (step == kRuns + 26 || step == kEnds - 20) save(name + "_" + std::to_string(step));
    before = x;
    if (step == kEnds) {
        std::printf("  %s: %d waters, slowed by %d, at most %.1f a step on land and %.1f in it\n", name.c_str(), g_game->m_waters, g_game->m_slowed_by, double(on_land), double(in_water));
        check(g_game->m_waters == 1 && g_game->m_slowed_by == !suit, suit ? "with the Gravity Suit the pool is water, and doesn't slow her" : "the pool is water, and slows her");
        check(acts == !suit, suit ? "she runs as on land" : "she runs as in water");
        check(suit ? in_water > 0.9f * on_land : in_water > 0.5f * on_land && in_water < 0.7f * on_land, suit ? "as fast too" : "at 0.6 of her speed");
    }
    if (step == kEnds + 1) samus.put_at(ground_under(samus, {6450, 6200, 0}));
    if (step == kEnds + 4) check(g_game->m_waters == 0 && g_game->m_slowed_by == 0, "out of it neither is left");
}

// Held for a while in a hot room, or in the lava on its floor.
struct Place {
    const char* name;
    Vector3 at;
    const char* suit;
    bool lava, harms;
} constexpr kPlaces[] = {{"heat, no suit", {-8480, 3000, 0}, "", false, true},                  {"heat, Varia Suit", {-8480, 3000, 0}, "ITEM_VARIA_SUIT", false, false},
                         {"lava, Varia Suit", {-8480, 1827, 0}, "ITEM_VARIA_SUIT", true, true}, {"lava, Gravity Suit", {-8480, 1827, 0}, "ITEM_GRAVITY_SUIT", true, false}};
constexpr uint32_t kGoesOut = 4, kHolds = 60, kGoesIn = 135;
void is_held(uint32_t step, CEntity& samus, const Place& in) {
    static float life = 0;
    CLifeComponent& its = *life_of(samus);
    if (step == kGoesOut) {                                          // the suit only once she is out of the lava
        for (const char* const suit : {"ITEM_VARIA_SUIT", "ITEM_GRAVITY_SUIT"}) has(suit, std::string(in.suit) == suit);
        its.set_life(99, true);
        life = its.m_life;
    }
    samus.put_at(step <= kGoesOut ? kPlaces[0].at : in.at);
    dynamic_cast<CMovementComponent*>(samus.way(Way::kMovement))->set_speed({0, 0, 0});
    if (step == kHolds / 2) save(std::string(in.lava ? "lava" : "heat") + (in.harms ? "_harms" : ""));
    if (step != kHolds - 1) return;
    std::printf("  %s: %.1f of %.1f left, %d waters, slowed by %d\n", in.name, double(its.m_life), double(life), g_game->m_waters, g_game->m_slowed_by);
    check((its.m_life < life) == in.harms, std::string(in.name) + (in.harms ? ": it harms her" : ": it doesn't harm her"));
    const bool slows = in.lava && in.harms;
    check(g_game->m_waters == in.lava && g_game->m_slowed_by == slows, in.lava ? slows ? "lava is water too, and slows her" : "lava is water too, and doesn't slow her with that suit" : "a hot room is no water");
}

void next(uint32_t frame, CEntity& samus) {
    const uint32_t step = frame - kPut;
    if (step < 2 * kGoesIn) return runs_into_water(step % kGoesIn, samus, step >= kGoesIn);
    const uint32_t since = step - 2 * kGoesIn;
    if (since < kHolds * std::size(kPlaces)) is_held(since % kHolds, samus, kPlaces[since / kHolds]);
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s010_area1"), String("ST_Teleporter_01_01"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;       // the game would restart first
    }
    CEntity* const samus = frame >= kPut ? game_entities().m_player.get() : nullptr;
    if (!samus) return;
    if (frame == kPut) g_renderer = &keeper;
    next(frame, *samus);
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
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-water-in-play-" + std::to_string(std::random_device()()));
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
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != 17 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 17 && !wrong ? 0 : 1;
}
