// The game itself, without a window, with the plants of Area 1 that hurt: Samus among them, and how the scenery's models of the plants move then. That the Lightning Armor keeps them
// off is made up. And the landmark for the floor of a Metroid's arena, and the Teleport Station, which its cutscene finds. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>
#include <vector>

#include <SDL3/SDL_stdinc.h>

#include "app/run_game.h"
#include "check.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/graphics/draw.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/drawer.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/flat_objects.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_motion.h"
#include "game/graphics/scene_objects.h"
#include "game/reflection/class.h"
#include "game/resource/model.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/alpha_ai.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/scenario.h"
#include "game/world/scene_model_animation.h"
#include "game/world/start_point.h"
#include "game/world/teleporter_component.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

// The clock goes on as soon as the game waits.
static uint64_t now_ns = 0;
extern "C" uint64_t SDLCALL msr_test_ticks() { return now_ns; }
extern "C" void SDLCALL msr_test_delay(uint64_t ns) { now_ns += ns; }

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kSteps = 700;
constexpr int kChecks = 9;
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

CEntity* one_called(const char* name) {
    if (const auto* const level = static_cast<const Scenario*>(game_entities().m_scenario))
        for (const EntityHandle& each : level->m_actors)
            if (CEntity* const one = each.get(); one && one->name == StringId(name)) return one;
    return nullptr;
}

// She walks into the room of the Teleport Station: its cutscene is passed over, and finds the station.
void finds_station(uint32_t since, CEntity& samus) {
    const CEntity* const trigger = one_called("TG_Intro_TeleporterArea01");
    CEntity* const station = one_called("LE_Teleporter_01_01");
    const auto* const usable = station ? dynamic_cast<const CTeleporterUsableComponent*>(station->part(StringId("USABLE"))) : nullptr;
    if (since == 0) check(trigger && usable && !usable->was_found(), "the Teleport Station isn't found yet");
    if (!trigger || !usable) return;
    constexpr uint32_t kGoesIn = 60;
    if (since < kGoesIn) samus.put_at({trigger->place.place().x - 700, trigger->place.place().y, 0});   // in the room before it
    if (since == kGoesIn) samus.put_at(trigger->place.place());
    static uint32_t found = 0;
    if (!found && usable->was_found()) found = since, std::printf("  found after %u steps\n", found);
    if (since == 260) check(found > kGoesIn, "it is once she comes into its room, as the player does");
}

CEntity* plants() {
    static const StringId kPlants("damageplants");
    if (const auto* const level = static_cast<const Scenario*>(game_entities().m_scenario))
        for (const EntityHandle& each : level->m_actors)
            if (CEntity* const one = each.get(); one && one->actor_class && one->actor_class->name == kPlants) return one;
    return nullptr;
}

// What moves the scenery's model of that name, null without one.
const AnimationPlayer* player_of(const std::string& model) {
    const StringId file(("maps/objects/" + model + "/" + model + ".bcmdl").c_str());
    const auto& objects = static_cast<const WorldObjects&>(*g_frame_drawing->m_scene->m_passes[kPassWorld]->m_layer->m_objects);
    for (uint32_t i = 0; i < objects.m_count; ++i)
        if (const auto* const its = dynamic_cast<const ModelInPass*>(objects.m_all[i]); its && its->m_item->m_file && its->m_item->m_file->name() == file.hash())
            return its->m_item->m_motion ? its->m_item->m_motion->m_player : nullptr;
    return nullptr;
}

// How many of the settings' models that are in the level play what the settings have for that name.
std::pair<int, int> playing(const CCharClassSceneModelAnimationComponent& settings, const char* name) {
    int there = 0, play = 0;
    for (const auto& row : settings.m_rows) {
        const AnimationPlayer* const player = row.m_name == StringId(name) ? player_of(row.m_model.c_str()) : nullptr;
        if (!player || !player->m_main) continue;
        ++there, play += player->m_main->m_animation == row.m_animation->m_animation.m_object.get();
    }
    return {there, play};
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
    static CEntity* its = nullptr;
    static CSceneModelAnimationComponent* part = nullptr;
    static const CCharClassSceneModelAnimationComponent* settings = nullptr;
    static float moved = 0, before = 0;
    if (frame == kPut) {
        its = plants();
        part = its ? dynamic_cast<CSceneModelAnimationComponent*>(its->part(StringId("SCENEANIM"))) : nullptr;
        settings = part ? dynamic_cast<const CCharClassSceneModelAnimationComponent*>(part->settings) : nullptr;
        check(settings && settings->m_rows.size() == 6, "the plants have two animations for each of three models");
        CAlphaAIComponent boss;                       // of the same area: a floor that the scripts of two Metroids name
        boss.add_floor("LM_Alpha_002"), boss.add_ceiling("nowhere");
        check(boss.m_floor && boss.m_floor->name == StringId("LM_Alpha_002") && !boss.m_ceiling, "the floor of a Metroid's arena is a landmark of the level");
        if (!settings) return;
        const Vector3 at = its->place.place();
        std::printf("  %s at %.0f %.0f, with \"%s\"\n", its->name.c_str(), double(at.x), double(at.y), settings->m_at_play.c_str());
        check(settings->m_at_play.empty() && playing(*settings, "default").second == 0, "until she comes they move as their models do by themselves");
    }
    if (!settings) return;
    if (frame >= kPut + 1 && frame < kPut + 60) samus->put_at(its->place.place());
    if (frame == kPut + 40) save("plants");
    if (frame == kPut + 50) {
        const auto [there, play] = playing(*settings, "default");
        std::printf("  %d of %d models play \"%s\"\n", play, there, settings->m_at_play.c_str());
        check(settings->m_at_play == StringId("default") && there > 0 && play == there, "she is among them, and they play their own");
        part->animate("damageblocked");             // what its script says while the Lightning Armor keeps them off, which isn't there yet
        const auto [others, plays] = playing(*settings, "damageblocked");
        std::printf("  %d of %d models play \"%s\"\n", plays, others, settings->m_at_play.c_str());
        check(others == there && plays == others, "and the other one when the script says so");
    }
    if (frame > kPut + 51 && frame < kPut + 100)
        for (const auto& row : settings->m_rows)
            if (const AnimationPlayer* const player = player_of(row.m_model.c_str()); player && player->m_main) {
                moved = std::max(moved, std::abs(player->m_main->m_frame - before)), before = player->m_main->m_frame;
                break;
            }
    if (frame == kPut + 58) save("blocked");
    if (frame == kPut + 100) check(moved > 0, "it goes on from step to step");
    if (frame > kPut + 100) finds_station(frame - kPut - 101, *samus);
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
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-plants-in-play-" + std::to_string(std::random_device()()));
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
    if (right != kChecks || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == kChecks && !wrong ? 0 : 1;
}
