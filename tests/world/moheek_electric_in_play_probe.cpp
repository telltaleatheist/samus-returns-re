// The game itself, without a window, with a moheek of Area 1 that goes round a platform: it goes along all four sides, and when Samus stands on top it electrifies them all, which hurts her and ends with its attack. The next comes
// after a rest, and she who isn't on the platform is safe. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card. The dump is MSR_DUMP's; saves go into a folder made for this.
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
#include "game/graphics/shared_effects.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/actor_class.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity_lists.h"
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

constexpr uint32_t kAsk = 60, kPut = 200, kSteps = 700;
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
    bool electrifies() const { return attacks->m_attack == &ai->m_electricity; }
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

constexpr float kHerX = -10100, kHerY = 1900;       // over its platform

enum class Leg { kGoesRound, kElectrifies, kRests, kAgain, kDone } leg = Leg::kGoesRound;
uint32_t began = kPut;
void next(uint32_t frame) { leg = Leg(int(leg) + 1), began = frame + 1; }

const ElectricGround& ground() { return shared_effects().m_electric_ground; }
bool is_electric(const Moheek& it) {                 // the collider along its path
    auto* const its = dynamic_cast<CCollisionComponent*>(it.own->way(Way::kCollision));
    const Collider* const electric = its ? its->find(StringId("electrify")) : nullptr;
    return electric && electric->m8A;
}

// It is made on top of its platform, and she comes down there behind it.
void goes_round(uint32_t frame, CEntity& samus, const Moheek& it) {
    if (frame == began) samus.put_at({kHerX, kHerY, samus.place.place().z});
    if (!it) return frame > began + 100 ? (check(false, "there is a moheek"), leg = Leg::kDone, void()) : void();
    static float lowest = 1e9f, highest = -1e9f;
    lowest = std::min(lowest, it.at().y), highest = std::max(highest, it.at().y);
    if (!it.electrifies() && frame < began + 400) return;
    std::printf("  %u: it was between %.0f and %.0f high; %u lines, %u corners\n", frame, double(lowest), double(highest), it.ai->m_path.lines(), it.ai->m_electric.m_surface);
    check(it.ai->m_path.m_closed && it.ai->m_path.lines() == 4 && it.ai->m_electric.m_surface == 5 && it.ai->m_electric.m_outline.m_corners.size() == 10, "its path goes all round its platform, and so does what it can electrify");
    check(lowest < 1600 && highest > 1700, "it goes along the platform's underside and up its side");
    check(it.electrifies() && it.at().y > 1600, "and once she is near it begins its attack");
    check(ground().m_taken && ground().m_count == 0 && !is_electric(it), "at first the ground does nothing");
    next(frame);
}

void electrifies(uint32_t frame, CEntity& samus, const Moheek& it) {
    static float energy = 0;
    static uint32_t lit = 0, hurt = 0;
    static size_t places = 0;
    if (!it) return check(false, "it lives"), leg = Leg::kDone, void();
    if (energy == 0) energy = life_of(samus)->life();
    if (!lit && ground().m_count) lit = frame, places = ground().m_count, check(plays_action(*it.own, "attackspecial") && is_electric(it), "then the ground sparks and hurts");
    if (!hurt && life_of(samus)->life() < energy) hurt = frame, check(lit && frame <= lit + 3, "she who stands there is hurt at once");
    if (lit && (frame == lit + 1 || frame == lit + 5 || frame == lit + 12)) save("electric_" + std::to_string(frame - lit));
    if (it.electrifies() && frame < began + 200) return;
    std::printf("  %u: sparks from %u on at %zu places, she lost %.0f at %u\n", frame, lit, places, double(energy - life_of(samus)->life()), hurt);
    check(lit && hurt && places == 25, "it had sparks all around, 35 apart");
    check(!ground().m_taken && ground().m_count == 0 && !is_electric(it), "when the attack is over so is that");
    next(frame);
}

void rests(uint32_t frame, CEntity& samus, const Moheek& it) {
    if (!it) return check(false, "it lives"), leg = Leg::kDone, void();
    life_of(samus)->set_life(life_of(samus)->most(), false);
    if (!it.electrifies() && frame < began + 600) return;
    std::printf("  %u: again after %u steps, with her %.0f off\n", frame, frame - began, double(std::abs(samus.place.place().x - it.at().x)));
    check(it.electrifies() && frame > began + 85, "it waits for 3 seconds at least before the next");
    next(frame);
}

void again(uint32_t frame, CEntity& samus, const Moheek& it) {
    static bool lit = false;
    if (!it) return check(false, "it lives"), leg = Leg::kDone, void();
    lit = lit || is_electric(it);
    if (it.electrifies() && frame < began + 200) return;
    check(lit && life_of(samus)->life() == life_of(samus)->most(), "beside the platform she isn't hurt");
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
    CEntity* const samus = frame >= kPut ? game_entities().m_player.get() : nullptr;
    if (!samus) return;
    if (frame == kPut) g_renderer = &keeper;
    const Moheek it = moheek_of("MoheekPlat_001");
    if (leg == Leg::kGoesRound) goes_round(frame, *samus, it);
    else if (leg == Leg::kElectrifies) electrifies(frame, *samus, it);
    else if (leg == Leg::kRests) rests(frame, *samus, it);
    else if (leg == Leg::kAgain) again(frame, *samus, it);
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
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-moheek-electric-in-play-" + std::to_string(std::random_device()()));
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
    if (right != 11 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 11 && !wrong ? 0 : 1;
}
