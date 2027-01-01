// The game itself, without a window, with the hornoads of the first level. She stands past the end of the path of one, and it goes to and fro on it; she stands on the path, and it jumps at her and
// hurts her; from behind she shoots it, it cries out and turns, and dies by her shots. Then she stands between two that share a path: each jumps once she is near enough to it, and neither waits for the other.
// With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card. The dump is MSR_DUMP's; saves go into a folder made for this.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>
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
#include "game/graphics/held_model.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/balance_file.h"
#include "game/world/actor_class.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/animation_component.h"
#include "game/world/character_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/hornoad_ai.h"
#include "game/world/input_component.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/scenario.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/start_point.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kSteps = 1100;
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

std::vector<CSpawnGroupComponent*> groups() {
    static const StringId kGroup("SPAWNGROUP");
    std::vector<CSpawnGroupComponent*> all;
    if (const Scenario* const level = static_cast<const Scenario*>(game_entities().m_scenario))
        for (const EntityHandle& each : level->m_actors)
            if (CEntity* const one = each.get())
                if (auto* const its = dynamic_cast<CSpawnGroupComponent*>(one->part(kGroup))) all.push_back(its);
    return all;
}

std::string actions_of(const CEntity& of) {
    std::string all;
    if (const auto* const its = dynamic_cast<const CAnimationComponent*>(of.way(Way::kAnimation)); its && its->m_tree)
        for (const CAnimatedNode* const node : its->m_tree->m_animated)
            if (node->m_runs && node->m_playing.m28) all += (all.empty() ? "" : " ") + std::string(node->m_playing.m28->name.c_str());
    return all;
}

struct Hornoad {
    CEntity* own = nullptr;
    CHornoadAIComponent* ai = nullptr;
    const CAIAttackComponent* attacks = nullptr;
    CLifeComponent* life = nullptr;
    explicit operator bool() const { return ai && attacks && life; }
    Vector3 at() const { return own->place.place(); }
    bool to_left() const { return own->place.angles().y < 0; }
    bool jumps() const { return attacks->m_attack == &ai->m_jump; }
};

// The one that the point of this name made.
Hornoad hornoad_of(const char* point) {
    for (const CSpawnGroupComponent* const group : groups())
        for (const CSpawnPointComponent* const each : group->m_points)
            if (each->entity->name == StringId(point))
                if (CEntity* const one = each->m_last.get())
                    return {one, dynamic_cast<CHornoadAIComponent*>(one->way(Way::kAI)), dynamic_cast<const CAIAttackComponent*>(one->way(Way::kAIAttack)), life_of(*one)};
    return {};
}

void stands_at(CEntity& samus, float x, float y) { samus.put_at(ground_under(samus, {x, y, samus.place.place().z})); }

enum class Leg { kPatrols, kJumps, kDies, kTwo, kDone } leg = Leg::kPatrols;
uint32_t began = kPut;

void next(uint32_t frame) { leg = Leg(int(leg) + 1), began = frame + 1; }

// She is past its path's left end: it can't reach her, and goes to and fro.
void patrols(uint32_t frame, CEntity& samus, const Hornoad& it) {
    static float left = 0, right_end = 0, from = 0, to = 0;
    static uint32_t turns = 0;
    static bool was_left = true, turning = false, attacked = false;
    const uint32_t step = frame - began;
    constexpr uint32_t kGoes = 32, kLooks = kGoes + 4;
    if (step == 0) return stands_at(samus, -750, 2100);     // it is awake only once it was in the picture
    if (step == kGoes) return stands_at(samus, -1234, 2100);
    if (step < kLooks) return;
    if (!it) return check(false, "there is a hornoad"), leg = Leg::kDone, void();
    const float x = it.at().x;
    if (step == kLooks) {
        left = it.ai->path_end(true).value_or(0), right_end = it.ai->path_end(false).value_or(0);
        check(right_end - left > 600 && x < right_end && x > left && it.to_left(), "it has a path, and looks to the left");
        if (const auto* const moves = dynamic_cast<const CCharacterMovement*>(it.own->way(Way::kMovement))) std::printf("  its half width: %.4f\n", double(moves->half_side()));   // as `ways_real` has it
        check(!it.ai->m_reached, "and can't reach her past its end");
        save("patrols");
    }
    attacked = attacked || it.jumps();
    if (const bool now = plays_action(*it.own, "turn180"); now != turning) {
        turning = now;
        std::printf("  %u: %s turning at %.0f, its path from %.0f to %.0f\n", frame, now ? "begins" : "ends", double(x), double(left), double(right_end));
        if (now) (it.to_left() ? from : to) = x, save(it.to_left() ? "turns_left_end" : "turns_right_end");
        else check(it.to_left() != was_left, "it has turned round"), was_left = it.to_left(), ++turns;
    }
    if (turns < 2 && step < 400) return;
    check(turns == 2 && !attacked, "it goes to and fro, and doesn't attack");
    const auto its_way = [](float to_end) { return to_end > 0 && to_end < 175; };                                  // 175: the way before the end that its tree names
    check(its_way(from - left) && its_way(right_end - to), "it turns before each end of its path, when it has gone past the place that its tree names");
    next(frame);
}

// She is before it, on its path.
void jumps(uint32_t frame, CEntity& samus, const Hornoad& it) {
    static float energy = 0, taken = 0, from = 0;
    static uint32_t at = 0;
    static bool to_left = false;
    const uint32_t step = frame - began;
    if (!it) return check(false, "it lives"), leg = Leg::kDone, void();
    if (step == 0) return stands_at(samus, it.at().x - 400, it.at().y + 60), energy = life_of(samus)->life(), void();
    if (!at) {
        if (it.jumps()) at = frame, from = it.at().x, to_left = it.to_left(), check(it.ai->m_reached && plays_action(*it.own, it.ai->m_jump.action(*it.own).c_str()), "it attacks her, by the action of its jump"), save("jump_begins");
        else if (step > 90) check(false, "it attacks her"), next(frame);
        return;
    }
    if (!(taken > 0) && life_of(samus)->life() < energy) taken = energy - life_of(samus)->life(), save("jump_hurts");
    if (frame == at + 13 || frame == at + 18) save("jumps_" + std::to_string(frame - at));
    if (it.jumps() && frame < at + 120) return;
    const float far = it.at().x - from;
    std::printf("  it jumps at %u from %.0f to %.0f in %u steps; she loses %.1f\n", at, double(from), double(it.at().x), frame - at, double(taken));
    check(to_left && far < -200 && far > -520, "it goes to where it looked, as far as a jump carries it");
    check(taken > 0, "and hurts her");
    save("jump_ends");
    next(frame);
}

// She is past the path's end again, and shoots at it.
void dies(uint32_t frame, CEntity& samus, const Hornoad& it) {
    static float life = 0;
    static uint32_t hits = 0, hit_behind = 0, died = 0;
    static bool turned = false;
    static EntityHandle handle;
    constexpr uint32_t kFires = 30, kEvery = 12;
    const uint32_t step = frame - began;
    if (step == 0) return stands_at(samus, -1234, 2100), handle = EntityHandle(it.own), life = it ? it.life->life() : 0, void();
    if (died && !handle.get()) return check(hits > 1 && frame > died + 20, "it is gone when the action of its death is over"), next(frame);
    if (!it || step > 420) return check(false, "it dies by her shots"), next(frame);
    auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput));
    const Vector3 her = samus.place.place(), its = it.at();
    const float x = its.x - her.x, y = its.y + 40 - (her.y + 110), far = std::sqrt(x * x + y * y);
    if (input && !died) {
        input->m_listener.take({kInputL, step == 1 ? InputEvent::kPressed : InputEvent::kHeld, 0.0f, 1.0f});
        for (const uint64_t key : {kInputStickX, kInputStickXFull}) input->m_listener.take({key, InputEvent::kHeld, 0.0f, x / far});
        for (const uint64_t key : {kInputStickY, kInputStickYFull}) input->m_listener.take({key, InputEvent::kHeld, 0.0f, y / far});
        if (step >= kFires && (step - kFires) % kEvery < 3) input->m_listener.take({kInputY, static_cast<InputEvent>((step - kFires) % kEvery + 1), 0.0f, 1.0f});
    }
    if (it.life->life() < life && !hits)
        check(sounds_heard_of(StringId("actors/hornhoad/hornhoad_impact_01.wav")) || sounds_heard_of(StringId("actors/hornhoad/hornhoad_impact_02.wav")), "hurt, it cries out");
    if (it.life->life() < life) {
        life = it.life->life(), ++hits;
        const bool behind = !it.to_left();
        std::printf("  %u: a shot from %s leaves it %.0f, \"%s\"\n", frame, behind ? "behind" : "the front", double(life), actions_of(*it.own).c_str());
        if (hits == 1) save("shot");
        if (behind && !hit_behind && !it.jumps()) hit_behind = frame;
        if (it.life->is_dead()) died = frame, check(life == 0 && (actions_of(*it.own) == "deathinit" || actions_of(*it.own) == "deathbackinit") && !it.jumps(), "at none left it dies, and does no more"), save("dies");
    }
    if (hit_behind && !turned && plays_action(*it.own, "turn180")) turned = true, check(frame <= hit_behind + 3, "shot from behind it turns to her at once"), save("turns_to_her");
    if (died && frame == died + 15) save("lies");
}

// She is between two that share a path.
void two(uint32_t frame, CEntity& samus) {
    static uint32_t jumped[2] = {}, chose[2] = {};
    static float far[2] = {};
    static bool at_once = false;
    const uint32_t step = frame - began;
    if (step == 0) return life_of(samus)->set_life(life_of(samus)->most(), false), stands_at(samus, -19200, 10200);
    if (step < 20) return;
    const Hornoad both[] = {hornoad_of("SP_Hornoad_B_006"), hornoad_of("SP_Hornoad_B_007")};
    if (!both[0] || !both[1]) return check(false, "there are two"), next(frame);
    for (const int i : {0, 1}) {
        if (!chose[i] && both[i].ai->m_chosen) chose[i] = frame, far[i] = std::abs(both[i].at().x - samus.place.place().x);
        if (!jumped[i] && both[i].jumps()) jumped[i] = frame, save("two_" + std::to_string(i));
    }
    if (both[0].jumps() && both[1].jumps() && !at_once) at_once = true, save("two_at_once");
    if (step % 8 == 0 && step <= 96) save("both_" + std::to_string(step));
    if (!at_once && step < 200) return;
    const float reach = both[0].ai->m_jump.m_its->m_most_distance + samus.mC0;
    std::printf("  one chooses at %u, %.0f away, and jumps at %u; the other at %u, %.0f away, and at %u; near enough is %.0f\n", chose[0], double(far[0]), jumped[0], chose[1], double(far[1]), jumped[1], double(reach));
    check(chose[0] && chose[1] && far[0] <= reach && far[1] <= reach, "each chooses its jump once she is near enough to it");
    check(at_once, "and one jumps while the other does");
    next(frame);
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;       // the game would restart first
    }
    CEntity* const samus = frame >= kPut ? game_entities().m_player.get() : nullptr;
    if (!samus) return;
    if (frame == kPut) g_renderer = &keeper;
    const Hornoad it = leg < Leg::kTwo ? hornoad_of("Hornoad_003") : Hornoad{};
    if (leg == Leg::kPatrols) patrols(frame, *samus, it);
    else if (leg == Leg::kJumps) jumps(frame, *samus, it);
    else if (leg == Leg::kDies) dies(frame, *samus, it);
    else if (leg == Leg::kTwo) two(frame, *samus);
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
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-hornoad-in-play-" + std::to_string(std::random_device()()));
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
    if (right != 16 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 16 && !wrong ? 0 : 1;
}
