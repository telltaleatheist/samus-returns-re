// The game itself, without a window, with two creatures of the second level of Area 4. An acid tsumuri leaves acid behind it wherever it goes, which hurts Samus who stands in it and goes from its beginning on; when a shot hits
// it, it runs. A stronger moto charges at her, and when she gets behind it, it turns round and charges again, twice. Its front keeps shots off: those hits are made up. With MSR_PICTURES, a folder, pictures are saved there,
// which asks the graphics card. The dump is MSR_DUMP's; saves go into a folder made for this.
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
#include "game/combat/damage_source.h"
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
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/actor_class.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/continuous_drool.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/scenario.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/start_point.h"
#include "game/world/trail_collision.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kSteps = 3500;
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

CEntity* made_by(const char* point) {
    for (const CSpawnGroupComponent* const group : groups())
        for (CSpawnPointComponent* const each : group->m_points)
            if (each->entity->name == StringId(point)) return each->m_last.get();
    return nullptr;
}
void stands_at(CEntity& samus, float x, float high) { samus.put_at(ground_under(samus, {x, high, samus.place.place().z})); }
float off(const Vector3& a, const Vector3& b) { return std::hypot(a.x - b.x, a.y - b.y); }

enum class Leg { kLeaves, kTouches, kRuns, kHits, kTurns, kGuards, kDone } leg = Leg::kLeaves;
uint32_t began = kPut + 60;
void next(uint32_t frame) { leg = Leg(int(leg) + 1), began = frame + 1; }
void gives_up(const char* what) { check(false, what), leg = Leg::kDone; }

Hit shot(CEntity& samus) {
    Hit one{};
    one.m_by = &samus, one.m_kinds = kPowerBeam, one.m_damage = 5;
    return one;
}

// The acid tsumuri goes along a rock at 340 to 1240, over its top and under it.
constexpr float kRock = 900, kOverRock = 4300;
struct Tsumuri {
    CEntity* own = made_by("TsumuriAlt_008");
    CContinuousDroolComponent* drool = nullptr;
    CTrailCollision* trail = nullptr;                // the newest
    Tsumuri() {
        for (uint32_t i = 0; own && i < own->parts.size(); ++i)
            if (auto* const its = dynamic_cast<CContinuousDroolComponent*>(own->parts[i])) drool = its;
        if (drool && drool->m_trail) trail = dynamic_cast<CTrailCollision*>(drool->m_trail->way(Way::kCollision));
    }
    explicit operator bool() const { return drool; }
    Vector3 at() const { return own->place.place(); }
    Vector3 corner(uint32_t number) const {          // of the trail, in the level
        const Vector2 its = trail->m_line.m_corners.begin()[number].at;
        return {trail->m_began.x + its.x, trail->m_began.y + its.y, 0};
    }
    float length() const {
        float all = 0;
        for (uint32_t i = 1; i < trail->m_line.m_corners.size(); ++i) all += off(corner(i - 1), corner(i));
        return all;
    }
};

void leaves(uint32_t frame, CEntity& samus, const Tsumuri& it) {
    static EntityHandle first;
    static float longest = 0, off_end = 0;
    static uint32_t made_anew = 0;
    static bool begun = false;
    const uint32_t step = frame - began;
    if (step == 0) stands_at(samus, kRock, kOverRock);
    if (step > 900) return gives_up("its trail ends, and another one is made");
    if (!it || !it.trail) return;
    if (!begun) begun = true, first = it.drool->m_trail;
    if (first.get() == it.drool->m_trail.get() && it.drool->m_leaves) {
        longest = std::max(longest, it.length());
        off_end = std::max(off_end, off(it.corner(it.trail->m_line.m_corners.size() - 1), it.at()));
    }
    if (step % 40 == 20) save("leaves_" + std::to_string(step));
    if (first.get() != it.drool->m_trail.get() && !made_anew) made_anew = frame;
    if (!made_anew || first) return;
    std::printf("  %u: the trail was %.0f long at most, its end %.1f from the tsumuri; another one was made at %u\n", frame, double(longest), double(off_end), made_anew);
    check(longest > 350 && off_end < 10, "it leaves acid wherever it goes, right up to where it was a step ago");
    check(frame - made_anew < 200, "that goes again, and there is another trail");
    next(frame);
}

// She is put on the trail's beginning, once the tsumuri is far from there.
void touches(uint32_t frame, CEntity& samus, const Tsumuri& it) {
    static float energy = 0, far = 0;
    static uint32_t put = 0;
    if (frame - began > 900) return gives_up("she stands in the acid");
    if (!it) return;
    if (!put) {
        if (!it.trail || it.trail->m_age < 1 || !it.drool->m_leaves || it.length() < 250 || std::abs(it.at().y - it.corner(0).y) > 5 || it.at().y < 4230) return;
        const Vector3 there = it.corner(0);
        stands_at(samus, there.x, there.y + 60);
        return put = frame, energy = life_of(samus)->life(), void();
    }
    if (frame == put + 6) save("touches");
    if (energy == life_of(samus)->life() && frame < put + 40) return;
    far = off(samus.place.place(), it.at());
    std::printf("  %u: she is %.0f from it and loses %.0f\n", frame, double(far), double(energy - life_of(samus)->life()));
    check(energy > life_of(samus)->life() && far > 200, "the acid hurts her, far behind the tsumuri");
    next(frame);
}

void runs(uint32_t frame, CEntity& samus, const Tsumuri& it) {
    static HitResult answer{};
    static uint32_t hit = 0, ran = 0;
    static float gone = 0, walks = 0, speed = 0;
    static Vector3 last{0, 0, 0};
    if (frame - began > 900) return gives_up("it runs when it is hit");
    if (!it) return;
    const std::string plays = actions_of(*it.own);
    const float step = off(it.at(), last);
    last = it.at();
    if (!hit) {
        if (frame - began < 60 || plays != "walk" || std::abs(it.at().x - 790) > 150) return void(walks = std::max(walks, frame - began > 5 && plays == "walk" ? step : 0));
        Hit one = shot(samus);
        return hit = frame, answer = life_of(*it.own)->hit(one), void();
    }
    if (plays == "run") ++ran, gone += step, speed = std::max(speed, it.trail ? it.trail->m_goes_at : 0);
    if (ran == 12) save("runs");
    if (!ran || plays == "run") return;
    std::printf("  %u: hit at %u (%d), it ran for %u steps and %.0f; walking at most %.1f a step; the acid then goes at %.0f\n", frame, hit, int(answer), ran, double(gone), double(walks), double(speed));
    check(answer == HitResult::kHurt && plays == "walk" && gone > 380 && gone < 440, "when it is hit it runs, as far as its tree says, and walks on");
    check(gone / float(ran) > walks * 1.3f && speed > 300, "faster than it walks, and its acid goes faster too");
    next(frame);
}

// The stronger moto goes from -4520 to -2870, over a hill.
constexpr float kHill = -3300, kOverHill = 6300, kBehind = 300;
struct Seen {                                        // its actions, one after the other
    std::string all, now;
    bool step(const CEntity& of) {
        const std::string plays = actions_of(of);
        if (plays == now) return false;
        all += (all.empty() ? "" : " ") + plays, now = plays;
        return true;
    }
};
float side_of(CEntity& it) { return it.place.angles().y > 0 ? 1.0f : -1.0f; }

void hits(uint32_t frame, CEntity& samus, CEntity* it) {
    static Seen seen;
    static float energy = 0;
    if (frame == began) stands_at(samus, kHill, kOverHill), energy = life_of(samus)->life();
    if (frame - began > 900) return gives_up("the moto charges at her");
    if (!it) return;
    if (seen.step(*it)) save("moto_" + seen.now);
    if (seen.now != "attackchargehit") energy = life_of(samus)->life();
    if (energy == life_of(samus)->life()) return;
    std::printf("  %u: %s; she loses %.0f\n", frame, seen.all.c_str(), double(energy - life_of(samus)->life()));
    check(seen.all.ends_with("attackchargeinit attackcharge attackchargehit"), "a stronger moto charges at her, and hits her");
    next(frame);
}

// Whenever it charges, she is put behind it.
void turns(uint32_t frame, CEntity& samus, CEntity* it) {
    static Seen seen;
    static uint32_t begins = 0;
    static float before = 0;
    static int sides = 0;
    if (frame - began > 1500) return gives_up("it turns twice");
    if (!it) return;
    const float side = side_of(*it), x = it->place.place().x;
    if (!begins) {
        if ((frame - began) % 150 == 0) stands_at(samus, x + side * 350, kOverHill);
        if (actions_of(*it) != "attackchargeinit" || std::abs(x + 3700) > 450) return;
        begins = frame, before = side;
    }
    if (side != before) ++sides, before = side;
    if (seen.step(*it)) {
        save("turns_" + std::to_string(frame - begins) + "_" + seen.now);
        if (seen.now == "attackcharge") stands_at(samus, x - side * kBehind, kOverHill);
    }
    if (!seen.all.ends_with("walk") && frame - begins < 400) return;
    std::printf("  %u: %s; %d times it looked to the other side\n", frame, seen.all.c_str(), sides);
    check(seen.all.starts_with("attackchargeinit attackcharge attackchargeturn attackcharge attackchargeturn attackcharge attackchargetowalk"), "past her it turns round and charges again, twice, and then it walks on");
    check(sides >= 2, "each time to the other side");
    next(frame);
}

void guards(uint32_t frame, CEntity& samus, CEntity* it) {
    if (frame - began > 600) return gives_up("shots from both sides");
    if (!it || actions_of(*it) != "walk") return;
    const float x = it->place.place().x, side = side_of(*it);
    Hit one = shot(samus);
    one.m_contact.m_says = Contact::kAt | Contact::kNormal;
    one.m_contact.m_at = {x + side * 80, it->place.place().y + 60, 0}, one.m_contact.m_normal = {side, 0, 0};
    const HitResult front = life_of(*it)->hit(one);
    Hit other = shot(samus);
    other.m_contact.m_says = Contact::kAt | Contact::kNormal;
    other.m_contact.m_at = {x - side * 80, it->place.place().y + 60, 0}, other.m_contact.m_normal = {-side, 0, 0};
    const HitResult behind = life_of(*it)->hit(other);
    std::printf("  %u: from the front %d, from behind %d\n", frame, int(front), int(behind));
    check(front == HitResult::kNoHarm && behind == HitResult::kHurt, "shots at its front do it no harm, those from behind do");
    next(frame);
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s050_area5"), String("ST_SaveStation_002"), StringId("samus"), 0, String(""), String(""));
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
    if (frame == kPut) g_renderer = &keeper, stands_at(*samus, kRock, kOverRock);
    if (frame < kPut + 60) return keeper.told.clear();
    if (frame == began) life_of(*samus)->set_life(899, true);
    CEntity* const moto = leg >= Leg::kHits ? made_by("MotoStr_002") : nullptr;
    if (leg == Leg::kLeaves) leaves(frame, *samus, {});
    else if (leg == Leg::kTouches) touches(frame, *samus, {});
    else if (leg == Leg::kRuns) runs(frame, *samus, {});
    else if (leg == Leg::kHits) hits(frame, *samus, moto);
    else if (leg == Leg::kTurns) turns(frame, *samus, moto);
    else if (leg == Leg::kGuards) guards(frame, *samus, moto);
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
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-acid-tsumuri-in-play-" + std::to_string(std::random_device()()));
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
