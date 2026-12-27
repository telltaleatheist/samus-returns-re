// The game itself, without a window, with the first Metroid: Samus comes to where its introduction begins, which ours passes over, and it is there. Its script begins
// the fight with that: the door locks, it flies along the paths of its first preset, the camera holds the two in view, missiles take its life and it goes on to its other presets, and it hurts Samus as she touches it. When she is put outside its
// place the fight is over, the door can be opened and it goes back to its idle path; when she comes back it begins again, and the Metroid has gained life meanwhile.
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
#include "game/camera/boss_camera.h"
#include "game/camera/camera_component.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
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
#include "game/world/ai_path_following.h"
#include "game/world/alpha_ai.h"
#include "game/world/door_life.h"
#include "game/world/ai_navigation.h"
#include "game/world/character_movement.h"
#include "game/world/collision_component.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/level_loading.h"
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

constexpr uint32_t kAsk = 60, kPut = 200, kSteps = 1180;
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

CEntity* thing(const char* name) {
    const auto* const level = static_cast<const Scenario*>(game_entities().m_scenario);
    return level ? level->find(StringId(name)) : nullptr;
}

void stands_at(CEntity& samus, float x, float y) { samus.put_at(ground_under(samus, {x, y, samus.place.place().z})); }

struct Alpha {
    CEntity* own = nullptr;
    CAlphaAIComponent* ai = nullptr;
    CLifeComponent* life = nullptr;
    explicit operator bool() const { return ai && life; }
    Vector3 at() const { return own->place.place(); }
};

Alpha alpha() {
    for (const CSpawnGroupComponent* const group : groups())
        for (const CSpawnPointComponent* const each : group->m_points)
            if (each->entity->name == StringId("SP_Alpha_001"))
                if (CEntity* const one = each->m_last.get()) return {one, dynamic_cast<CAlphaAIComponent*>(one->way(Way::kAI)), life_of(*one)};
    return {};
}

// A shot at a part of it.
HitResult shoot(const Alpha& it, uint32_t kinds, const char* part) {
    auto* const colliders = dynamic_cast<CCollisionComponent*>(it.own->way(Way::kCollision));
    Hit hit;
    hit.m_damage = 100, hit.m_kinds = kinds;
    hit.m_by = game_entities().m_player.get();
    hit.m_touched = colliders ? colliders->find_kind(StringId(part)) : nullptr;
    check(hit.m_touched, std::string("it has a ") + part);
    return it.life->hit(hit);
}

bool door_is(CDoorLifeComponent::State state) {
    const CEntity* const door = thing("Door013");
    const auto* const life = door ? dynamic_cast<const CDoorLifeComponent*>(door->way(Way::kLife)) : nullptr;
    return life && life->state() == state;
}

const CBossCameraCtrl* fight_camera() {
    const CCameraComponent* const camera = game_camera(game_entities());
    return camera ? dynamic_cast<const CBossCameraCtrl*>(camera->first()) : nullptr;
}

// The path of the level that it follows, or null.
const char* path_of(const Alpha& it) {
    const auto* const navigation = navigation_of(*it.own);
    const auto* const follows = navigation ? dynamic_cast<const FollowingMode*>(navigation->mode()) : nullptr;
    return follows && follows->m_follow.path && *follows->m_follow.path && follows->m_at >= 0 ? (*follows->m_follow.path)->name.c_str() : nullptr;
}

bool fight_is_on(const Alpha& it) { return it.ai->m_fights && door_is(CDoorLifeComponent::State::kLocked) && fight_camera() && fight_camera()->boss() == it.own; }
bool fight_is_off(const Alpha& it) { return !it.ai->m_fights && door_is(CDoorLifeComponent::State::kClosed) && !fight_camera(); }

void at_step(uint32_t frame) {
    static uint32_t came = 0, away = 0;
    static Vector3 least{0, 0, 0}, most{0, 0, 0};
    static float energy = 0, taken = 0, nearest = 1e9f, farthest = 0;
    static uint32_t unseen = 0;
    GameObject& game = *g_game;
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;       // the game would restart first
    }
    CEntity* const samus = frame >= kPut ? game_entities().m_player.get() : nullptr;
    if (!samus) return;
    const Alpha it = alpha();
    if (frame == kPut) {
        g_renderer = &keeper;
        const CEntity* const place = thing("TG_Intro_Alpha");
        check(place && !it, "there is none before its introduction");
        if (place) samus->put_at(ground_under(*samus, place->place.place()));
    }
    if (!came) {
        if (it) came = frame, most = least = it.at();
        else if (frame == kPut + 200) check(false, "it comes with its introduction");
        return;
    }
    const uint32_t step = frame - came;
    if (step <= 960 && !it) return check(false, "it lives"), came = ~0u, void();
    if (step == 100) {
        const auto* const input = dynamic_cast<const CInputComponent*>(samus->way(Way::kInput));
        check(fight_is_on(it), "its introduction begins the fight: its door is locked, and the fight's camera has come");
        check(input && !input->is_input_ignored(), "its introduction is over, and she can be played");
        check(!it.ai->m_placeholder && it.ai->m_idle_paths.size() == 1 && it.ai->m_preset_paths.size() == 3 && it.ai->m_mine_paths.size() == 3, "its script has told it of its paths, to the last");
        const auto* const its = dynamic_cast<const CCharClassAlphaAIComponent*>(it.ai->own());
        check(its && its->m_type == CCharClassAlphaAIComponent::Type::kNewborn && it.life->life() == 700 && it.life->most() == 700, "it is a newborn with its life");
        most = least = it.at();
    }
    if (step > 100 && step <= 400) {
        const std::string path = path_of(it) ? path_of(it) : "";
        away += (path != "PATH_Alpha001_001" && path != "PATH_Alpha001_002") || !it.ai->m_is_inside || !fight_is_on(it);
        const Vector3 at = it.at();
        least = {std::min(least.x, at.x), std::min(least.y, at.y), 0}, most = {std::max(most.x, at.x), std::max(most.y, at.y), 0};
    }
    if (step == 400) {
        std::printf("  it flew from %.0f to %.0f across and %.0f to %.0f up; %u steps off its paths\n", double(least.x), double(most.x), double(least.y), double(most.y), away);
        check(away == 0 && most.x - least.x > 1000 && most.y - least.y > 100, "it flies along the paths of its first preset, within its place, and the fight goes on");
        check(it.ai->m_ground.m_collider.get() && it.ai->m_ground.m_contact.m_at.y < least.y && it.ai->m_path.lines() > 0, "it knows the ground under it and the path along that");
        stands_at(*samus, least.x - 350, least.y);
    }
    if (step == 500) {
        const HitResult by_missile = shoot(it, kMissile, "core"), by_beam = shoot(it, kPowerBeam, "core");
        std::printf("  a missile gives %d, a beam %d, life %.0f\n", int(by_missile), int(by_beam), double(it.life->life()));
        check(by_beam == HitResult::kCannotBeHurt && by_missile == HitResult::kHurt && it.life->life() == 600 && it.ai->m_preset == 0, "a missile takes its life, a beam doesn't");
        energy = life_of(*samus)->life();
    }
    if (step > 400 && step < 500 && step % 12 == 0) save("alpha_" + std::to_string(step));
    if (step > 520 && step < 700 && !(taken > 0)) {
        if (step % 10 == 0) samus->put_at(it.at());
        taken = energy - life_of(*samus)->life();
        if (taken > 0) save("alpha_hurts"), std::printf("  its touch takes %.1f\n", double(taken));
    }
    if (step > 420 && step < 900 && fight_camera()) {
        const float away = fight_camera()->m_distance;
        nearest = std::min(nearest, away), farthest = std::max(farthest, away);
        unseen += it.own->is_out_of_view() || samus->is_out_of_view();
    }
    if (step == 700) {
        check(taken == 14, "it hurts her as she touches it");
        for (int i = 0; i < 2; ++i) shoot(it, kMissile, "core");
        check(it.life->life() == 400 && it.ai->m_preset == 1, "with less than two thirds of its life it goes on to its second preset");
        for (int i = 0; i < 2; ++i) shoot(it, kMissile, "core");
        check(it.life->life() == 200 && it.ai->m_preset == 2, "and with less than a third to its third");
    }
    if (step == 760) {
        std::printf("  the camera was from %.0f to %.0f away; %u steps in which one of the two wasn't in view\n", double(nearest), double(farthest), unseen);
        check(farthest - nearest > 300 && unseen == 0, "the camera goes away and comes back so that both stay in view");
        samus->put_at(ground_under(*samus, {thing("TG_Intro_Alpha")->place.place().x - 700, samus->place.place().y, samus->place.place().z}));
    }
    if (step == 860) {
        check(!it.ai->m_target_inside && fight_is_off(it), "outside its place the fight is over, and the door is no longer locked");
        check(path_of(it) && std::string(path_of(it)) == "PATH_Alpha001_Idle", "it flies along its idle path again");
        stands_at(*samus, least.x - 350, least.y);
    }
    if (step == 960) {
        std::printf("  it has %.1f of its life\n", double(it.life->life()));
        check(fight_is_on(it), "as she comes back it begins again");
        check(std::fabs(it.life->life() - 233.3f) < 0.5f && it.ai->m_preset == 1, "and it has gained 10 for each second that she was away, so it is at its second preset again");
    }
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
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-alpha-in-play-" + std::to_string(std::random_device()()));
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
    if (right != 23 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 23 && !wrong ? 0 : 1;
}
