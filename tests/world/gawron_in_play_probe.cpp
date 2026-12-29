// The game itself, without a window, with a gawron of Area 4 that lies in a ledge: far from Samus it stays there. When she stands beside it, it bursts out of the rock, charges, flies at her and explodes. One that misses her
// explodes at the rock and does her no harm, as near as she is. A missile kills one that charges: that hit is made up. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card. The dump is
// MSR_DUMP's; saves go into a folder made for this.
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
#include "game/graphics/held_effect.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_in_pass.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/actor_class.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/gawron_ai.h"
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

constexpr uint32_t kAsk = 60, kPut = 200, kSteps = 1500;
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

struct Gawron {
    CEntity* own = nullptr;
    CGawronAIComponent* ai = nullptr;
    CLifeComponent* life = nullptr;
    explicit operator bool() const { return ai && life; }
    Vector3 at() const { return own->place.place(); }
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
Gawron gawron_of(const char* point) {
    CEntity* const one = made_by(point);
    if (!one) return {};
    return {one, dynamic_cast<CGawronAIComponent*>(one->way(Way::kAI)), life_of(*one)};
}

// She stands on the ledge that it is under. On the floor below she is out of the shape in which it notices her.
constexpr float kHigh = -2500, kLow = -3200, kAway = 14395, kBeside = 14800, kAside = 15100, kNear = 14830;
void stands_at(CEntity& samus, float x, float high = kHigh) { samus.put_at(ground_under(samus, {x, high, samus.place.place().z})); }

enum class Leg { kHides, kRams, kMisses, kDies, kDone } leg = Leg::kHides;
uint32_t began = kPut + 60;
void next(uint32_t frame) { leg = Leg(int(leg) + 1), began = frame + 1; }
void gives_up(const char* what) { check(false, what), leg = Leg::kDone; }

float off(const Vector3& a, const Vector3& b) { return std::hypot(a.x - b.x, a.y - b.y); }

struct Seen {                                        // of one, from the rock to its end
    std::string all, now;                            // its actions, one after the other
    uint32_t since = 0;                              // when the last of them began
    float highest = -1e9f, fastest = 0;
    Vector3 last{0, 0, 0}, set_off{0, 0, 0}, way{0, 0, 0};
    uint32_t charges = 0, flies = 0, ends = 0;       // steps at which these began
    void step(uint32_t frame, const Gawron& it, const char* name) {
        const std::string plays = actions_of(*it.own);
        if (now.empty()) last = it.at();
        const float gone = off(it.at(), last);
        if (plays != now) {
            all += (all.empty() ? "" : " ") + plays, now = plays, since = frame;
            if (plays == "attackkamikazeinit") charges = frame;
            if (plays == "attackkamikaze") flies = frame;
            if (plays.starts_with("death")) ends = frame;
        }
        if (frame == since + 4) save(std::string(name) + "_" + plays);
        if (it.ai->m_ram.m_flown >= 0 && !ends) {
            if (set_off.x == 0) set_off = last, way = it.ai->m_ram.m_way;
            fastest = std::max(fastest, gone);
        }
        if (!charges) highest = std::max(highest, it.at().y);
        last = it.at();
    }
};

// She is far off: smoke shows where it lies in the ledge, and it stays there.
void hides(uint32_t frame, CEntity& samus, const Gawron& it) {
    static uint32_t hidden = 0;
    static Seen seen;
    if (frame == began) return stands_at(samus, kAway, kLow);
    if (it) seen.step(frame, it, "hides"), hidden += seen.now == "buried";
    if (hidden < 100 && frame < began + 300) return;
    check(it && seen.all == "buriedhidden buriedinit buried" && it.at().x == 15100 && it.at().y == -3000, "far from her it stays in the rock");
    const auto* const effects = it ? dynamic_cast<CFXComponent*>(it.own->way(Way::kFX)) : nullptr;
    const HeldEffect* const tail = effects ? const_cast<CFXComponent*>(effects)->effect(StringId("kamikazeattack")) : nullptr;
    check(tail && !tail->m_object.m_can_be_unseen, "its tail of green smoke goes on where nobody sees it");
    next(frame);
}

// She stands beside it.
void rams(uint32_t frame, CEntity& samus, const Gawron& it) {
    static Seen seen;
    static float energy = 0, lost = 0, off_line = 0, at_end = 0;
    const uint32_t step = frame - began;
    if (step == 0) return stands_at(samus, kBeside);
    if (it) {
        seen.step(frame, it, "rams");
        if (seen.flies && !seen.ends) off_line = std::max(off_line, std::abs((it.at().x - seen.set_off.x) * seen.way.y - (it.at().y - seen.set_off.y) * seen.way.x));
        if (!seen.flies) energy = life_of(samus)->life();
        if (seen.ends == frame) at_end = life_of(samus)->life();
    }
    if (seen.ends) lost = std::max(lost, energy - life_of(samus)->life());
    if (step > 600) return gives_up("it rams her");
    if (!seen.ends || it) return;
    std::printf("  %u: %s; up to %.0f, charges for %u steps, then at most %.0f in one and %.1f off its way; she loses %.0f, %.0f of it by the time it ends\n", frame, seen.all.c_str(), double(seen.highest), seen.flies - seen.charges, double(seen.fastest),
                double(off_line), double(lost), double(energy - at_end));
    check(seen.all == "buried outinit out outend attackkamikazeinit attackkamikaze deathbutnotdrop", "it bursts out of the rock, charges, flies and explodes");
    check(seen.highest > -2670 && seen.highest < -2640, "as high as the level's script says, 350 above where it lay");
    check(seen.flies - seen.charges > 25 && seen.fastest > 80 && off_line < 5, "it charges for a second, and then flies straight and fast");
    check(lost > 0 && lost == energy - at_end, "it hurts her as it hits her, and its explosion takes no more");
    next(frame);
}

// Once it has made up its mind she goes aside, and it hits the ledge. She is put near it just before it explodes.
void misses(uint32_t frame, CEntity& samus, const Gawron& it) {
    static Seen seen;
    static float energy = 0, least = 1e9f, near = 0;
    static bool goes = false;
    const uint32_t step = frame - began;
    if (step == 0) return stands_at(samus, kBeside);
    if (it) {
        seen.step(frame, it, "misses");
        if (seen.charges && !it.ai->m_ram.m_follows && !goes) goes = true, stands_at(samus, kAside), energy = life_of(samus)->life();
        if (goes) least = std::min(least, life_of(samus)->life());
        if (seen.ends == frame) stands_at(samus, kNear), near = off(it.at(), samus.place.place());
    }
    if (step > 600) return gives_up("another one comes, and misses her");
    if (!seen.ends || it) return;
    std::printf("  %u: %s; %.0f from her as it explodes, and she loses %.0f\n", frame, seen.all.c_str(), double(near), double(energy - least));
    check(goes && near > 60 && near < 150 && seen.all.ends_with("attackkamikaze deathbutnotdrop"), "one that misses her explodes at the rock, near her");
    check(least == energy, "and does her no harm by that");
    next(frame);
}

// A missile that hits it while it charges, made up.
void dies(uint32_t frame, CEntity& samus, const Gawron& it) {
    static Seen seen;
    static HitResult answer = HitResult::kNothing;
    const uint32_t step = frame - began;
    if (step == 0) return stands_at(samus, kBeside);
    if (it) {
        seen.step(frame, it, "dies");
        if (seen.charges && frame == seen.charges + 8) {
            Hit one{};
            one.m_by = &samus, one.m_kinds = kMissile, one.m_damage = 100;
            answer = it.life->hit(one);
        }
    }
    if (step > 600) return gives_up("a missile kills it");
    if (!seen.ends || it) return;
    std::printf("  %u: %s\n", frame, seen.all.c_str());
    check(answer == HitResult::kHurt && seen.all.ends_with("attackkamikazeinit death"), "a missile kills it while it charges");
    next(frame);
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s040_area4"), String("ST_ChozoUnlockAreaDNA_Checkpoint_002"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;       // the game would restart first
    }
    CEntity* const samus = frame >= kAsk + 40 ? game_entities().m_player.get() : nullptr;
    if (!samus) return;
    if (static bool given = false; !given) {         // the heat there would kill her
        given = true;
        script::call("Game.SetItemAmount", {"Samus", "ITEM_VARIA_SUIT", 1.0f});
        life_of(*samus)->set_most(899), life_of(*samus)->set_life(899, true);
    }
    if (frame < kPut) return;
    if (frame == kPut) g_renderer = &keeper;
    const Gawron it = gawron_of("Gawron_010");
    if (frame < kPut + 60) return keeper.told.clear();
    if (frame == began) life_of(*samus)->set_life(899, true);
    if (leg == Leg::kHides) hides(frame, *samus, it);
    else if (leg == Leg::kRams) rams(frame, *samus, it);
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
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-gawron-in-play-" + std::to_string(std::random_device()()));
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
    if (right != 10 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 10 && !wrong ? 0 : 1;
}
