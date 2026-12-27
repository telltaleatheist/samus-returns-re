// The game itself, without a window, with the first gravitt of the first level, in the passage where only the Morph Ball has room. Made, it comes out of the ground; as Samus is far off it digs itself in again at
// its place. With the ball in its passage it comes out, leaps at her with its claws and hurts her. A beam sends it into its shell and does it no harm, missiles kill it: those hits are made up, `first_level` has her shoot.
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
#include "game/world/gravitt_ai.h"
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

struct Gravitt {
    CEntity* own = nullptr;
    CGravittAIComponent* ai = nullptr;
    const CAIAttackComponent* attacks = nullptr;
    const CEnemyMovement* moves = nullptr;
    CLifeComponent* life = nullptr;
    explicit operator bool() const { return ai && attacks && moves && life; }
    Vector3 at() const { return own->place.place(); }
    bool claws() const { return attacks->m_attack == &ai->m_claws; }
    bool lies() const { return action_has(*own, "Buried"); }
};

// The one that the point of this name made.
Gravitt gravitt_of(const char* point) {
    for (const CSpawnGroupComponent* const group : groups())
        for (const CSpawnPointComponent* const each : group->m_points)
            if (each->entity->name == StringId(point))
                if (CEntity* const one = each->m_last.get())
                    return {one, dynamic_cast<CGravittAIComponent*>(one->way(Way::kAI)), dynamic_cast<const CAIAttackComponent*>(one->way(Way::kAIAttack)), dynamic_cast<const CEnemyMovement*>(one->way(Way::kMovement)), life_of(*one)};
    return {};
}

constexpr float kFloor = -4100, kStands = 126.6f, kLies = 42;   // the floor of the ball's passage, Samus's place above a floor, and the ball's
constexpr float kBefore = 9850, kInside = 11060;     // before the passage, and in it

enum class Leg { kGoesDown, kComesOut, kClaws, kHides, kDies, kDone } leg = Leg::kGoesDown;
uint32_t began = kPut;
void next(uint32_t frame) { leg = Leg(int(leg) + 1), began = frame + 1; }

// The stick down for a moment, and once more: she becomes the ball.
void curls(CEntity& samus, uint32_t since) {
    auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput));
    if (!input || since >= 13) return;
    const uint32_t at = since % 8;
    const InputEvent how = at == 0 ? InputEvent::kPressed : at < 4 ? InputEvent::kHeld : InputEvent::kReleased;
    if (at > 4) return;
    for (const uint64_t key : {kInputStickY, kInputStickYFull}) input->m_listener.take({key, how, 0.0f, at < 4 ? -1.0f : 0.0f});
}

// It is made out of the ground and comes out at once, as the level says. She is too far off: it walks for a while, goes back to where it was, and digs itself in.
void goes_down(uint32_t frame, CEntity& samus, const Gravitt& it) {
    static float home = 0, farthest = 0;
    static bool attacked = false, came = false;
    const uint32_t step = frame - began;
    if (step == 1) samus.put_at({kBefore, kFloor + kStands, samus.place.place().z});
    if (step >= 40) curls(samus, step - 40);
    if (!it) return step > 100 ? (check(false, "there is a gravitt"), leg = Leg::kDone, void()) : void();
    if (!came) came = true, home = it.at().x, check(plays_action(*it.own, "buriedtorelax"), "made, it comes out of the ground");
    farthest = std::max(farthest, std::abs(it.at().x - home)), attacked = attacked || it.claws();
    if ((step < 100 || !plays_action(*it.own, "buried")) && step < 500) return;
    std::printf("  %u: from %.0f it went %.0f far; it lies at %.0f, \"%s\"\n", frame, double(home), double(farthest), double(it.at().x), actions_of(*it.own).c_str());
    check(it.lies() && farthest > 300 && std::abs(it.at().x - home) < 30, "with her out of its reach it walks off, comes back to its place and digs itself in");
    check(!attacked && &samus == game_entities().m_second_player.get(), "without an attack; and she is the ball meanwhile");
    save("buried");
    next(frame);
}

// She is in the passage.
void comes_out(uint32_t frame, CEntity& samus, const Gravitt& it) {
    static uint32_t out = 0;
    const uint32_t step = frame - began;
    if (!it) return check(false, "it lives"), leg = Leg::kDone, void();
    if (step == 0) return samus.put_at({kInside, kFloor + kLies, samus.place.place().z});
    if (!out && !plays_action(*it.own, "buried")) out = frame, check(plays_action(*it.own, "buriedtorelax"), "it comes out as she is near, by the action that the level's script names");
    if (out && (frame - out) % 6 == 0) save("comes_out_" + std::to_string(frame - out));
    if ((!out || frame < out + 24) && step < 100) return;
    check(out && !it.lies(), "and is out");
    next(frame);
}

void claws(uint32_t frame, CEntity& samus, const Gravitt& it) {
    static float energy = 0, from = 0, off = 0, fastest = 0, before = 0;
    static uint32_t at = 0, hurt = 0;
    const uint32_t step = frame - began;
    if (!it) return check(false, "it lives"), leg = Leg::kDone, void();
    const auto plays = [&](const char* action) { return actions_of(*it.own) == std::string("right") + action; };   // she is to its right
    if (!at) {
        energy = life_of(samus)->life();
        if (it.claws()) at = frame, before = from = it.at().x, off = samus.place.place().x - from, check(plays("attack"), "it uses its claws, by the action for it");
        else if (step > 300) check(false, "it attacks"), next(frame);
        return;
    }
    fastest = std::max(fastest, it.at().x - before), before = it.at().x;
    if (!hurt && life_of(samus)->life() < energy) hurt = frame, save("claws_hurt");
    if (frame == at + 6 || frame == at + 12 || frame == at + 18) save("claws_" + std::to_string(frame - at));
    if (it.claws() && frame < at + 120) return;
    std::printf("  it claws at %u from %.0f, with her %.0f off, and is at %.0f after %u steps, %.0f in one at most; she loses %.0f\n", at, double(from), double(off), double(it.at().x), frame - at, double(fastest), double(energy - life_of(samus)->life()));
    check(off > 100 && it.at().x > from + 100 && fastest > 15, "it leaps at her along the ground");
    check(hurt, "and hurts her");
    next(frame);
}

// A beam's hit and a missile's, made up both.
void hides(uint32_t frame, CEntity& samus, const Gravitt& it) {
    static float life = 0;
    const uint32_t step = frame - began;
    if (!it) return check(false, "it lives"), leg = Leg::kDone, void();
    life_of(samus)->set_life(life_of(samus)->most(), false);
    const auto plays = [&](const char* action) { return actions_of(*it.own) == std::string("right") + action; };
    const auto hit = [&](uint32_t kinds) {
        Hit one{};
        one.m_by = &samus, one.m_kinds = kinds, one.m_damage = 20;
        return it.life->hit(one);
    };
    if (step == 20) {
        life = it.life->life();
        const HitResult answer = hit(kPowerBeam);
        check(answer == HitResult::kNoHarm && it.life->life() == life && plays("block"), "a beam does it no harm: it hides in its shell");
    } else if (step == 30) {
        save("hides");
        const HitResult answer = hit(kMissile);
        std::printf("  a missile takes %.0f of its %.0f\n", double(life - it.life->life()), double(life));
        check(answer == HitResult::kHurt && it.life->life() < life, "a missile hurts it even so");
        next(frame);
    }
}

void dies(uint32_t frame, CEntity& samus, const Gravitt& it) {
    static EntityHandle handle;
    static uint32_t died = 0;
    const uint32_t step = frame - began;
    if (step == 0) handle = EntityHandle(it.own);
    if (died && !handle.get()) return check(frame > died + 5, "it is gone when the action of its death is over"), next(frame);
    if (step > 300) return check(false, "it dies"), next(frame);
    if (!it || died || step % 20) return;
    Hit one{};
    one.m_by = &samus, one.m_kinds = kMissile, one.m_damage = 30;
    it.life->hit(one);
    if (it.life->is_dead()) died = frame, check(!it.claws(), "more of them kill it");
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
    if (frame == kPut) g_renderer = &keeper, script::call("Game.SetItemAmount", {"Samus", "ITEM_MORPH_BALL", 1.0f});
    const Gravitt it = gravitt_of("Gravitt_001");
    if (leg == Leg::kGoesDown) goes_down(frame, *samus, it);
    else if (leg == Leg::kComesOut) comes_out(frame, *samus, it);
    else if (leg == Leg::kClaws) claws(frame, *samus, it);
    else if (leg == Leg::kHides) hides(frame, *samus, it);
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
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-gravitt-in-play-" + std::to_string(std::random_device()()));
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
