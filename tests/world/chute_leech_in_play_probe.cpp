// The game itself, without a window, in Area 1. A chute leech waits while Samus is far off, jumps as she is near, by the action for the side on which she is, floats down to where it began and jumps again; and
// it jumps when it is hit, too. Then bombs before a fan: a plain one and a power bomb fly to it and are gone, and don't go off; one behind it does. Samus is put where she is needed, the hit is made up, and
// so are the bombs. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card. The dump is MSR_DUMP's; saves go into a folder made for this.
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
#include "game/graphics/held_effect.h"
#include "game/graphics/scene.h"
#include "game/graphics/world_drawer.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/combat/damage_source.h"
#include "game/world/actor_class.h"
#include "game/world/actor_classes.h"
#include "game/world/animation_component.h"
#include "game/world/bomb_fan.h"
#include "game/world/bomb_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/life_component.h"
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

enum class Leg { kWaits, kJumpsRight, kJumpsLeft, kIsHit, kFan, kPowerBomb, kBehind, kOff, kDone } leg = Leg::kWaits;
uint32_t began = kPut;
void next(uint32_t frame) { leg = Leg(int(leg) + 1), began = frame + 1; }

constexpr float kLeech = 3550, kFloor = 927, kFar = 4500;   // where the leech is, and Samus on the floor there, and out of its reach

void leech(uint32_t frame) {
    static Vector3 home{0, 0, 0};
    static float highest = 0, least = 0, most = 0;
    static int jumps = 0;
    static bool up = false;
    const uint32_t since = frame - began;
    CEntity* const it = nearest("chuteleech", kLeech);
    if (since == 0) who().put_at({leg == Leg::kJumpsRight ? kLeech + 250 : leg == Leg::kJumpsLeft ? kLeech - 250 : kFar, kFloor, at().z}), highest = least = most = 0, jumps = 0, up = false;
    if (since > 500) return check(false, "leg " + std::to_string(int(leg)) + " ends"), next(frame);
    if (leg == Leg::kWaits && since < 160) return;
    if (!it) return since > 300 ? (check(false, "there is a chute leech"), leg = Leg::kDone, void()) : void();
    const Vector3 now = it->place.place();
    const auto is_home = [](const Vector3& where) { return std::abs(where.x - home.x) < 1 && std::abs(where.y - home.y) < 1; };   // its actions bring it back within rounding
    if (leg == Leg::kWaits) {
        if (since == 160) home = now, save("waits");
        if (since < 240) return;
        std::printf("  it waits at %.0f, %.0f, \"%s\"\n", double(now.x), double(now.y), actions_of(*it).c_str());
        check(is_home(now) && actions_of(*it) == "spawnrelax", "with her far off it waits where it is");
        return next(frame);
    }
    const bool plays_right = actions_of(*it) == "jumpright", plays_left = actions_of(*it) == "jumpleft";
    if (leg == Leg::kIsHit && since == 200) {
        check(is_home(now) && !plays_right && !plays_left, "she is far off again, and it stays where it is");
        Hit one{};
        one.m_by = &who(), one.m_kinds = kMissile, one.m_damage = 1;
        check(life_of(*it)->hit(one) == HitResult::kHurt, "it is hit");
        highest = 0, jumps = 0, up = false;
    }
    if (leg == Leg::kIsHit && since < 200) return;
    if ((leg == Leg::kJumpsLeft ? plays_left : plays_right) && !up && now.y > home.y + 20) up = true, ++jumps;
    highest = std::max(highest, now.y - home.y), least = std::min(least, now.x - home.x), most = std::max(most, now.x - home.x);
    if (leg == Leg::kJumpsRight && since > 0 && since % 20 == 0) save("right_" + std::to_string(since));
    if (up && is_home(now)) up = false;
    if (leg == Leg::kIsHit ? !jumps || up : jumps < 2) return;
    std::printf("  %u: it jumps %.0f high and floats from %.0f to %.0f beside its place, and is %g, %g off it\n", frame, double(highest), double(least), double(most), double(now.x - home.x), double(now.y - home.y));
    if (leg == Leg::kIsHit) check(highest > 500 && is_home(now), "and jumps, as far off as she is, and is back");
    else check(highest > 500 && (leg == Leg::kJumpsRight ? least < -100 && most > 100 : most > 100 && least < -100), leg == Leg::kJumpsRight ? "with her to its right it jumps by the action for that side, floats down and jumps again" : "and with her to its left by the other");
    next(frame);
}

void fan(uint32_t frame) {
    static EntityHandle bomb;
    static float off = 0, nearest_it = 0, waited = 0;
    static bool went_off = false;
    static uint32_t gone = 0;
    const uint32_t since = frame - began;
    CEntity* const it = nearest("fan", 350);
    who().put_at({350, 2700, at().z});                       // in the air before it, where it is in play and in the picture
    if (since < 60) return;
    auto* const blows = it ? dynamic_cast<CBombFanComponent*>(it->part(StringId("BOMBFAN"))) : nullptr;
    if (!blows) return since > 200 ? (check(false, "there is a fan"), leg = Leg::kDone, void()) : void();
    const Vector3 there = it->place.place();
    if (since == 60) {
        if (leg == Leg::kFan) std::printf("  the fan is at %.0f, %.0f and blows to %.2f, %.2f; its wind is %s\n", double(there.x), double(there.y), double(blows->m_way.x), double(blows->m_way.y), blows->m_wind.c_str());
        auto* const effects = dynamic_cast<CFXComponent*>(it->way(Way::kFX));
        if (leg == Leg::kOff) blows->set_working(false);
        const HeldEffect* const wind = effects ? effects->effect(blows->m_wind) : nullptr;
        if (leg == Leg::kFan) check(wind && wind->m_object.m_on, "its wind is seen"), save("fan");
        const char* const kind = leg == Leg::kPowerBomb ? "powerbomb" : "bomb";
        CEntity* const one = make_entity(game_entities(), kind, g_actor_classes->find(StringId(kind)), kListed | kBeginsPlay | kFromStore | kWaitsForGroup | kInScenario);   // as a gun does
        if (!one) return check(false, "there is a bomb"), next(frame);
        const float before = leg == Leg::kBehind ? -200 : 250;
        one->put_at({there.x + blows->m_way.x * before + blows->m_side.x * 30, there.y + blows->m_way.y * before + blows->m_side.y * 30, 0});
        bomb = EntityHandle(one), off = nearest_it = before, went_off = false, waited = 0, gone = 0;
        return;
    }
    CEntity* const one = bomb.get();
    const auto* const its = one ? dynamic_cast<const CBombMovement*>(one->way(Way::kMovement)) : nullptr;
    const bool lives = its && one->on && !one->is_going;
    if (lives) {
        nearest_it = (one->place.place().x - there.x) * blows->m_way.x + (one->place.place().y - there.y) * blows->m_way.y;
        went_off = went_off || its->m_went_off, waited = std::max(waited, its->m_waited);
        if (since == 63 || since == 70 || since == 86) save("bomb_" + std::to_string(int(leg)) + "_" + std::to_string(since));
        if (since < 200) return;
    }
    if (!gone) gone = since;
    if (since == gone + 5) save("gone_" + std::to_string(int(leg)));
    if (since < gone + 5) return;
    std::printf("  leg %d: the bomb was %.0f before it, and at last %.0f; %u steps; went off %d, waited %.2f\n", int(leg), double(off), double(nearest_it), gone - 60, went_off, double(waited));
    const bool swallowed = !lives && !went_off && nearest_it < 60 && gone < 90;
    if (leg == Leg::kFan) check(swallowed, "a bomb before the fan flies to it and is gone, and doesn't go off");
    else if (leg == Leg::kPowerBomb) check(swallowed, "a power bomb too");
    else if (leg == Leg::kBehind) check(went_off, "one behind it goes off");
    else check(went_off, "and one before it when it is off");
    next(frame);
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s010_area1"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;       // the game would restart first
    }
    if (frame < kPut || !game_entities().m_player.get() || leg == Leg::kDone) return;
    if (frame == kPut) g_renderer = &nothing;
    life_of(who())->set_life(life_of(who())->most(), false);
    leg < Leg::kFan ? leech(frame) : fan(frame);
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
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-chute-leech-in-play-" + std::to_string(std::random_device()()));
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
    if (right != 12 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 12 && !wrong ? 0 : 1;
}
