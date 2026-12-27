// The game itself, without a window, with a moheek of the first level that goes up and down a wall and along the floor below. Out of its reach she sees it turn at each end of its way; next to its
// wall it rams her and hurts her;
// frozen it stands still, and goes on along its path as it thaws; and it dies by her shots. The hit that freezes it is made up: `frozen_in_play` has her shoot.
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
#include "game/tunables/balance_file.h"
#include "game/world/actor_class.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/animation_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
#include "game/world/input_component.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/moheek_ai.h"
#include "game/world/scenario.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/start_point.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kSteps = 1900;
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

struct Moheek {
    CEntity* own = nullptr;
    CMoheekAIComponent* ai = nullptr;
    const CAIAttackComponent* attacks = nullptr;
    const CEnemyMovement* moves = nullptr;
    CLifeComponent* life = nullptr;
    explicit operator bool() const { return ai && attacks && moves && life; }
    Vector3 at() const { return own->place.place(); }
    bool rams() const { return attacks->m_attack == &ai->m_ram; }
    bool turns() const { return plays_action(*own, "turn180"); }
};

// The one that the point of this name made.
Moheek moheek_of(const char* point) {
    for (const CSpawnGroupComponent* const group : groups())
        for (const CSpawnPointComponent* const each : group->m_points)
            if (each->entity->name == StringId(point))
                if (CEntity* const one = each->m_last.get())
                    return {one, dynamic_cast<CMoheekAIComponent*>(one->way(Way::kAI)), dynamic_cast<const CAIAttackComponent*>(one->way(Way::kAIAttack)), dynamic_cast<const CEnemyMovement*>(one->way(Way::kMovement)), life_of(*one)};
    return {};
}

void stands_at(CEntity& samus, float x, float y) { samus.put_at(ground_under(samus, {x, y, samus.place.place().z})); }

enum class Leg { kGoes, kRams, kFrozen, kDies, kDone } leg = Leg::kGoes;
uint32_t began = kPut;
float wall = 0;                                      // where it is on its wall, which goes straight up

void next(uint32_t frame) { leg = Leg(int(leg) + 1), began = frame + 1; }

// She is out of its reach, and it goes up its wall and down again, around the corner and along the floor, and back.
void goes(uint32_t frame, CEntity& samus, const Moheek& it) {
    static Vector3 turned_at[2];
    static uint32_t turns = 0;
    static bool turning = false, attacked = false, left = false;
    const uint32_t step = frame - began;
    constexpr uint32_t kLooks = 10;
    if (step == 0) return stands_at(samus, 5000, 2900);
    if (step < kLooks) return;
    if (!it) return check(false, "there is a moheek"), leg = Leg::kDone, void();
    const GroundPath& path = it.ai->m_path;
    const uint32_t on = it.moves->walk.m_line;
    if (step == kLooks) {
        wall = it.at().x;
        check(path.lines() == 2 && on == 1 && std::abs(path.line(1).from.x - wall) < 60, "its path is the floor and its wall, and it is on the wall");
        check(!it.ai->m_reached, "and she is out of its reach");
        save("goes");
    }
    left = left || (on == 1 && it.at().y > path.line(1).from.y + 150 && std::abs(it.at().x - wall) > 0.5f), attacked = attacked || it.rams();
    if (const bool now = it.turns(); now != turning) {
        if (turning = now; now) {
            std::printf("  %u: turns at %.0f %.0f\n", frame, double(it.at().x), double(it.at().y));
            if (turns < 2) turned_at[turns] = it.at();
            ++turns;
        }
    }
    if ((turns < 2 || turning || on != 1 || it.at().y < path.line(1).from.y + 250) && step < 1200) return;
    std::printf("  %u: its path is from %.0f %.0f over %.0f %.0f to %.0f %.0f\n", frame, double(path.line(0).from.x), double(path.line(0).from.y), double(path.line(1).from.x), double(path.line(1).from.y),
                double(path.line(1).to.x), double(path.line(1).to.y));
    check(turns == 2 && std::abs(turned_at[0].y - path.line(1).to.y) < 60 && std::abs(turned_at[1].x - path.line(0).from.x) < 60, "it turns at each end of its way, up the wall and, around the corner, along the floor");
    check(!left && !attacked, "and never leaves them, nor attacks");
    next(frame);
}

// She is next to its wall.
void rams(uint32_t frame, CEntity& samus, const Moheek& it) {
    static float energy = 0, taken = 0, from = 0, before = 0, fastest = 0;
    static uint32_t at = 0;
    const uint32_t step = frame - began;
    if (!it) return check(false, "it lives"), leg = Leg::kDone, void();
    if (step == 0) return stands_at(samus, 5300, 2900), energy = life_of(samus)->life(), void();
    if (!at) {
        if (it.rams()) at = frame, before = from = it.at().y, check(it.ai->m_reached && plays_action(*it.own, "attackram"), "it rams once it can reach her, by the action for it"), save("ram_begins");
        else if (step > 400) check(false, "it rams"), next(frame);
        return;
    }
    fastest = std::max(fastest, std::abs(it.at().y - before)), before = it.at().y;
    if (!(taken > 0) && life_of(samus)->life() < energy) taken = energy - life_of(samus)->life(), save("ram_hurts");
    if (it.rams() && frame < at + 120) return;
    std::printf("  it rams at %u from %.0f to %.0f in %u steps, %.0f in one at most; she loses %.1f\n", at, double(from), double(it.at().y), frame - at, double(fastest), double(taken));
    check(std::abs(it.at().y - from) > 100 && fastest > 15 && it.moves->walk.m_line >= 0, "it goes along its wall at her, much faster than it walks");
    check(taken > 0, "and hurts her");
    next(frame);
}

// It freezes on its way.
void frozen(uint32_t frame, CEntity& samus, const Moheek& it) {
    static Vector3 at;
    static float moved = 0;
    static uint32_t thawed = 0;
    const uint32_t step = frame - began;
    constexpr uint32_t kFreezes = 30;
    if (!it) return check(false, "it lives"), leg = Leg::kDone, void();
    const float far = std::hypot(it.at().x - at.x, it.at().y - at.y);
    CFrozenComponent* const ice = frozen_of(*it.own);
    if (step == 0) return stands_at(samus, 5000, 2900);
    if (step < kFreezes || !ice) return;
    if (step == kFreezes) {
        Hit hit{};
        hit.m_by = &samus, hit.m_kinds = kIceBeam;
        ice->hit(hit), at = it.at();
        return check(ice->is_frozen(), "it freezes on its way"), save("frozen");
    }
    if (ice->is_frozen()) {
        moved = std::max(moved, far);
        if (step > 700) check(false, "it thaws"), next(frame);
        return;
    }
    if (!thawed) thawed = frame, check(moved < 0.5f, "and stands still while it is so");
    if (far < 60 && frame < thawed + 200) return;
    std::printf("  frozen at %.0f %.0f, thawed at %u, at %.0f %.0f by %u\n", double(at.x), double(at.y), thawed, double(it.at().x), double(it.at().y), frame);
    check(far >= 60 && it.moves->walk.m_line >= 0, "thawed, it goes on along its path");
    next(frame);
}

// She shoots at it.
void dies(uint32_t frame, CEntity& samus, const Moheek& it) {
    static float life = 0;
    static uint32_t hits = 0, died = 0;
    static EntityHandle handle;
    constexpr uint32_t kFires = 70, kEvery = 12;       // it has turned and goes away from her
    const uint32_t step = frame - began;
    life_of(samus)->set_life(life_of(samus)->most(), false);   // it may ram her again meanwhile
    if (step == 0) return stands_at(samus, 5000, 2900), handle = EntityHandle(it.own), life = it ? it.life->life() : 0, void();
    if (died && !handle.get()) return check(hits > 1 && frame > died + 5, "it is gone when the action of its death is over"), next(frame);
    if (!it || step > 600) return check(false, "it dies by her shots"), next(frame);
    auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput));
    const Vector3 her = samus.place.place(), its = it.at();
    const float x = its.x - her.x, y = its.y - (her.y + 110), far = std::sqrt(x * x + y * y);
    if (input && !died) {
        input->m_listener.take({kInputL, step == 1 ? InputEvent::kPressed : InputEvent::kHeld, 0.0f, 1.0f});
        for (const uint64_t key : {kInputStickX, kInputStickXFull}) input->m_listener.take({key, InputEvent::kHeld, 0.0f, x / far});
        for (const uint64_t key : {kInputStickY, kInputStickYFull}) input->m_listener.take({key, InputEvent::kHeld, 0.0f, y / far});
        if (step >= kFires && (step - kFires) % kEvery < 3) input->m_listener.take({kInputY, static_cast<InputEvent>((step - kFires) % kEvery + 1), 0.0f, 1.0f});
    }
    if (it.life->life() >= life) return;
    life = it.life->life(), ++hits;
    std::printf("  %u: a shot leaves it %.0f, \"%s\"\n", frame, double(life), actions_of(*it.own).c_str());
    if (hits == 1) save("shot");
    if (it.life->is_dead()) died = frame, check(life == 0 && !it.rams(), "at none left it dies, and does no more"), save("dies");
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
    const Moheek it = moheek_of("Moheek_032");
    if (leg == Leg::kGoes) goes(frame, *samus, it);
    else if (leg == Leg::kRams) rams(frame, *samus, it);
    else if (leg == Leg::kFrozen) frozen(frame, *samus, it);
    else if (leg == Leg::kDies) dies(frame, *samus, it);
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
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-moheek-in-play-" + std::to_string(std::random_device()()));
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
    if (right != 13 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 13 && !wrong ? 0 : 1;
}
