// The game itself, without a window, with the first drivel of Area 1, in the room of the Bomb: it flies along its path to the end and back. When Samus is under the path it screams, comes to be over her and lets drops of acid
// fall, which hurt her. One that misses her goes off at the ground. Missiles kill it: those hits are made up. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card. The dump is MSR_DUMP's;
// saves go into a folder made for this.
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
#include "game/graphics/model_in_pass.h"
#include "game/math/angles.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/actor_class.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/animation_component.h"
#include "game/world/drivel_ai.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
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

constexpr uint32_t kAsk = 60, kPut = 200, kSteps = 1700;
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

struct Drivel {
    CEntity* own = nullptr;
    CDrivelAIComponent* ai = nullptr;
    const CAIAttackComponent* attacks = nullptr;
    CLifeComponent* life = nullptr;
    explicit operator bool() const { return ai && attacks && life; }
    Vector3 at() const { return own->place.place(); }
    bool bombs() const { return attacks->m_attack == &ai->m_bomb; }
};

CSpawnPointComponent* point_of(const char* name) {
    for (const CSpawnGroupComponent* const group : groups())
        for (CSpawnPointComponent* const each : group->m_points)
            if (each->entity->name == StringId(name)) return each;
    return nullptr;
}
CEntity* made_by(const char* point) {
    const CSpawnPointComponent* const its = point_of(point);
    return its ? its->m_last.get() : nullptr;
}
Drivel drivel_of(const char* point) {
    CEntity* const one = made_by(point);
    if (!one) return {};
    return {one, dynamic_cast<CDrivelAIComponent*>(one->way(Way::kAI)), dynamic_cast<const CAIAttackComponent*>(one->way(Way::kAIAttack)), life_of(*one)};
}

// A drop that falls now, the one that came first.
const CEntity* drop_now() {
    static const StringId kDrop("drivelacidbomb");
    for (const CEntity* const each : game_entities().m_stepped.m_entities)
        if (each->actor_class && each->actor_class->name == kDrop && !each->is_going) return each;
    return nullptr;
}

constexpr float kFloor = 4400, kLow = 4900;          // under the first half of its path, and how high that is
constexpr float kBeside = 700, kUnder = 1400;        // where she stands: by its path, whose end is at 850, and under it
void stands_at(CEntity& samus, float x) { samus.put_at(ground_under(samus, {x, kLow, samus.place.place().z})); }

enum class Leg { kPatrols, kFollows, kMisses, kDies, kDone } leg = Leg::kPatrols;
uint32_t began = kPut;
void next(uint32_t frame) { leg = Leg(int(leg) + 1), began = frame + 1; }

// How far a place is from the line of a path.
float off_path(const LevelPath& path, const Vector3& at) {
    float least = 1e9f;
    const auto& line = path.lines[0];
    for (size_t i = 0; i + 1 < line.size(); ++i) {
        const float x = line[i + 1].x - line[i].x, y = line[i + 1].y - line[i].y, along = std::clamp(((at.x - line[i].x) * x + (at.y - line[i].y) * y) / (x * x + y * y), 0.0f, 1.0f);
        least = std::min(least, std::hypot(at.x - line[i].x - along * x, at.y - line[i].y - along * y));
    }
    return least;
}

// She isn't under its path: it flies along it, to one end and back.
void patrols(uint32_t frame, CEntity& samus, const Drivel& it) {
    static float most = 0, least = 1e9f, farthest_off = 0, fastest = 0, before = 0;
    static bool bombed = false, back = false;
    static float seen_before = 0, widest = 0;       // how far round its model goes in a step
    static uint32_t late = 0;                        // steps in which that isn't yet where it is
    const uint32_t step = frame - began;
    if (CEntity* const other = made_by("Drivel_002"); other && !other->is_going) game_entities().delete_later(*other);   // whose path goes over her
    if (step == 0) return stands_at(samus, kBeside);
    if (!it) return step > 100 ? (check(false, "there is a drivel"), leg = Leg::kDone, void()) : void();
    const LevelPath* const path = it.ai->choose_path();
    if (!path || path->lines.empty()) return check(false, "it has a path"), leg = Leg::kDone, void();
    const float x = it.at().x;
    if (before > 0) fastest = std::max(fastest, std::abs(x - before));
    before = x, least = std::min(least, x), most = std::max(most, x), farthest_off = std::max(farthest_off, off_path(*path, it.at())), bombed = bombed || it.bombs() || drop_now();
    back = back || x < most - 300;
    if (step == 60) save("patrols");
    const float is = it.own->place.angles().y, seen = static_cast<CModelUpdaterComponent*>(it.own->way(Way::kModelUpdater))->drawn_model()->m_place.angles().y;
    if (step > 60) {
        widest = std::max(widest, std::abs(within_half_turn(seen - seen_before)));
        if (std::abs(within_half_turn(seen - is)) > 0.2f && ++late % 4 == 1 && late < 20) save("turns_" + std::to_string(late));
    }
    seen_before = seen;
    if (!back && step < 700) return;
    std::printf("  %u: it went from %.0f to %.0f, %.1f in one step at most and %.1f off its path; its path is from %.0f to %.0f\n", frame, double(least), double(most), double(fastest), double(farthest_off), double(path->lines[0].front().x), double(path->lines[0].back().x));
    check(back && most - least > 800 && farthest_off < 30, "it flies along its path, and turns round at its end");
    std::printf("  it is seen to turn by at most %.3f in one step, and in %u steps isn't yet seen to look where it does\n", double(widest), late);
    check(late > 8 && widest < 1.0f, "it turns at once, but is seen to do so bit by bit");
    check(!bombed, "and lets nothing fall while she isn't under it");
    next(frame);
}

// She is under it.
void follows(uint32_t frame, CEntity& samus, const Drivel& it) {
    static bool screams = false, followed = false, early = false;
    static float energy = 0, at_drop = 0, begins = 0, lost = 0;
    static uint32_t fell = 0;
    const uint32_t step = frame - began;
    if (!it) return check(false, "it lives"), leg = Leg::kDone, void();
    if (step == 0) return stands_at(samus, kUnder);
    if (step == 1) energy = life_of(samus)->life();
    const std::string plays = actions_of(*it.own);
    if (!screams && plays.starts_with("scream")) screams = true, save("screams");
    if (plays == "follow" && !followed) followed = true, save("follows");
    const CEntity* const drop = drop_now();
    if (!fell && drop) fell = frame, at_drop = std::abs(it.at().x - samus.place.place().x), begins = drop->place.place().y, early = !it.bombs();
    if (fell && frame == fell + 1) save("drop");
    lost = std::max(lost, energy - life_of(samus)->life());
    if (!(lost > 0) && step < 500) return;
    save("hurts");
    std::printf("  %u: \"%s\"; the drop came at %u from %.0f high, with her %.0f off, and takes %.0f\n", frame, plays.c_str(), fell, double(begins), double(at_drop), double(lost));
    check(screams && followed, "it screams as it sees her, and comes to be over her");
    check(fell && !early && at_drop <= 101, "there it lets a drop fall, by its attack");
    check(lost > 0 && frame < fell + 40, "which hurts her");
    next(frame);
}

// She goes aside as the next one falls.
void misses(uint32_t frame, CEntity& samus, const Drivel& it) {
    static EntityHandle drop;
    static Vector3 last;
    static float energy = 0;
    static uint32_t fell = 0;
    const uint32_t step = frame - began;
    if (!it) return check(false, "it lives"), leg = Leg::kDone, void();
    if (step == 0) life_of(samus)->set_life(life_of(samus)->most(), false);
    if (step < 60) return;
    if (step == 60) stands_at(samus, kUnder), energy = life_of(samus)->life();
    if (!fell) {
        if (const CEntity* const one = drop_now()) fell = frame, drop = EntityHandle(const_cast<CEntity*>(one)), last = one->place.place(), samus.put_at({samus.place.place().x + 400, samus.place.place().y, samus.place.place().z}), energy = life_of(samus)->life();
        else if (step > 500) check(false, "another falls"), next(frame);
        return;
    }
    if (const CEntity* const one = drop.get(); one && !one->is_going && frame < fell + 100) return void(last = one->place.place());
    std::printf("  %u: it is gone %u steps later at %.0f %.0f\n", frame, frame - fell, double(last.x), double(last.y));
    check(last.y < kFloor + 160 && last.y > kFloor - 10, "one that misses her goes off at the ground");
    check(life_of(samus)->life() == energy, "and does her no harm");
    next(frame);
}

// Missiles that hit it, made up.
void dies(uint32_t frame, CEntity& samus, const Drivel& it) {
    static EntityHandle handle;
    static uint32_t died = 0;
    static int hits = 0;
    const uint32_t step = frame - began;
    life_of(samus)->set_life(life_of(samus)->most(), false);
    if (step == 0) handle = EntityHandle(it.own);
    if (died && !handle.get()) return check(frame > died + 5, "it is gone when the action of its death is over"), next(frame);
    if (step > 400) return check(false, "it dies and goes"), next(frame);
    if (!it || died || step % 20 != 10) return;
    Hit one{};
    one.m_by = &samus, one.m_kinds = kMissile, one.m_damage = 20;
    const float before = it.life->life();
    const HitResult answer = it.life->hit(one);
    if (!hits++) std::printf("  a hit of 20 leaves it %.0f of %.0f\n", double(it.life->life()), double(before)), check(answer == HitResult::kHurt && it.life->life() < before, "missiles hurt it");
    if (it.life->is_dead()) died = frame, check(true, "and kill it"), save("dies");
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s010_area1"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;       // the game would restart first
    }
    CEntity* const samus = frame >= kPut ? game_entities().m_player.get() : nullptr;
    if (!samus) return;
    if (frame == kPut) g_renderer = &keeper;
    const Drivel it = drivel_of("Drivel_001");
    if (leg == Leg::kPatrols) patrols(frame, *samus, it);
    else if (leg == Leg::kFollows) follows(frame, *samus, it);
    else if (leg == Leg::kMisses) misses(frame, *samus, it);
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
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-drivel-in-play-" + std::to_string(std::random_device()()));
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
    if (right != 12 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 12 && !wrong ? 0 : 1;
}
