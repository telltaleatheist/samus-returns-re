// The game itself with the first Metroid, without a window: what `alpha_in_play` and `alpha_dies` share. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
// The dump is MSR_DUMP's; saves go into a folder made for this.
// Such a picture is of the world alone: without the HUD, and without the fades over the screen.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "app/run_game.h"
#include "check.h"
#include "game/camera/boss_camera.h"
#include "game/camera/camera_component.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/engine/saving.h"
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

void at_step(uint32_t frame);                        // the test's own
PcInput* keyboard = nullptr;                         // what the game reads the player's keys from

constexpr uint32_t kAsk = 60, kPut = 200;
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
    std::optional<gfx::ScreenClear> clear;           // or one of these, only for a picture
    std::optional<gfx::PictureCopy> copy;
};
struct Keeper : gfx::Renderer {
    std::vector<Told> told;
    bool for_picture = false;                        // the clears and the copies too, not the draws alone
    void draw(const gfx::DrawSettings& settings, const gfx::Draw& draw) override { told.push_back({settings, draw, {}, {}}); }
    void clear(const gfx::ScreenClear& what) override {
        if (for_picture) told.push_back({{}, {}, what, {}});
    }
    bool copy_picture(const gfx::PictureCopy& what) override {
        if (for_picture) told.push_back({{}, {}, {}, what});
        return for_picture;
    }
} keeper;

// The level alone, over the color that the game clears it to, and with what glows.
void save(const std::string& name) {
    if (!pictures) return;
    keeper.told.clear();
    reset_drawing(*g_frame_drawing->m_drawer);
    g_frame_drawing->m_drawer->tell_frame();
    keeper.for_picture = true;
    gfx::Renderer* const before = std::exchange(g_renderer, &keeper);
    g_frame_drawing->m_scene->m_passes[kPassWorld]->draw();
    g_renderer = before;
    keeper.for_picture = false;
    static gfx::GraphicsCard::Failure failure;
    static const auto card = gfx::GraphicsCard::open(&failure, true);
    if (!card) return check(false, "the graphics card opens");
    static const gfx::GraphicsCard::Picture picture = card->make_picture(kAcross, kLength);
    {
        gfx::SettingsRenderer renderer(card.get());
        renderer.draw_in(picture);
        renderer.clear({false, true, true, {0, 0, 0, 1}, 1});
        for (Told one : keeper.told) {
            if (one.clear) {
                renderer.clear(*one.clear);
                continue;
            }
            if (one.copy) {
                if (!renderer.copy_picture(*one.copy)) check(false, "a picture is copied");
                continue;
            }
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

[[maybe_unused]] void stands_at(CEntity& samus, float x, float y) { samus.put_at(ground_under(samus, {x, y, samus.place.place().z})); }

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
[[maybe_unused]] HitResult shoot(const Alpha& it, uint32_t kinds, const char* part) {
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
[[maybe_unused]] const char* path_of(const Alpha& it) {
    const auto* const navigation = navigation_of(*it.own);
    const auto* const follows = navigation ? dynamic_cast<const FollowingMode*>(navigation->mode()) : nullptr;
    return follows && follows->m_follow.path && *follows->m_follow.path && follows->m_at >= 0 ? (*follows->m_follow.path)->name.c_str() : nullptr;
}

bool fight_is_on(const Alpha& it) { return it.ai->m_fights && door_is(CDoorLifeComponent::State::kLocked) && fight_camera() && fight_camera()->boss() == it.own; }
[[maybe_unused]] bool fight_is_off(const Alpha& it) { return !it.ai->m_fights && door_is(CDoorLifeComponent::State::kClosed) && !fight_camera(); }

}  // namespace

// The run asks this one each step what is pressed; here it looks instead.
msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput& input) { keyboard = &input, at_step(frame); }

int play(uint32_t steps, int checks) {
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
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
        saving().keep_in(saves.get());
        build_classes();
        if (!files->sets_read || !load_tunables(files->devices)) return std::fprintf(stderr, "the dump's files can't be read\n"), 1;
        PcInput input{ControlSettings{}};
        MadeUpInput looks{{}};
        run_game(steps, input, *files, nullptr, &looks);
    }
    std::filesystem::remove_all(folder);
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != checks || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == checks && !wrong ? 0 : 1;
}
