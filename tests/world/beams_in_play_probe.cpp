// The game itself, without a window, in the first level: each of the five beams is given to Samus and she fires it, plain and charged. It says how many shots fly, with
// which look, and whether their pictures grow. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card. The dump is MSR_DUMP's; saves
// go into a folder made for this.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <random>
#include <string>
#include <vector>

#include "app/run_game.h"
#include "check.h"
#include "game/combat/guns.h"
#include "game/combat/shots.h"
#include "game/engine/blackboard.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/graphics/draw.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/drawer.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/entity_lists.h"
#include "game/world/gun_component.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/scenario.h"
#include "game/world/start_point.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kSettles = 40, kEach = 60, kSteps = kPut + kSettles + 10 * kEach + 2;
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

void press(CEntity& samus, uint64_t key, InputEvent what) {
    if (auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput))) input->m_listener.take({key, what, 0.0f, 1.0f});
}

constexpr Vector3 kFrom{8600, -4100, 0};              // no creature comes near her there

struct Fired {
    const char* name;
    const char* item;                                // what she must have for it, or null
    Beam beam;
    int shots;
    bool grows;                                      // its pictures do
};
constexpr Fired kFired[] = {{"power", nullptr, Beam::kPower, 1, false}, {"ice", "ITEM_WEAPON_ICE_BEAM", Beam::kIce, 1, false}, {"wave", "ITEM_WEAPON_WAVE_BEAM", Beam::kWave, 1, true},
                            {"spazer", "ITEM_WEAPON_SPAZER_BEAM", Beam::kSpazer, 3, true}, {"plasma", "ITEM_WEAPON_PLASMA_BEAM", Beam::kPlasma, 3, true}};

// She finds it. The one she fires is the best of the first group, or of the second the ice beam's when that is chosen.
void takes_beam(CEntity& samus, const Fired& which) {
    auto& guns = *static_cast<CGunComponent*>(samus.way(Way::kGun));
    auto& has = *static_cast<CInventoryComponent*>(samus.way(Way::kInventory));
    for (const Fired& each : kFired)
        if (each.item) has.set(StringId(each.item), 0);
    Blackboard none;
    guns.player_is_reset(none);                      // the power beam
    if (which.item) has.set(StringId(which.item), 1);
    script::call("Game.OnPrimaryGunsPropertiesChanged");   // as an item's script does
    if (which.beam == Beam::kIce) guns.next_gun();
    check(guns.in_use() && (which.item ? guns.in_use()->m_item == StringId(which.item) : guns.in_use()->m_item.empty()), std::string("she fires the beam: ") + guns.in_use()->m_name.c_str());
}

void fires_beam(uint32_t step, CEntity& samus, const Fired& which, bool charged) {
    const std::string name = std::string(which.name) + (charged ? "_charged" : "");
    if (step == 0) samus.put_at(ground_under(samus, kFrom)), samus.place.take_angles({0, 1.5707964f, 0}), takes_beam(samus, which);
    auto& guns = *static_cast<CGunComponent*>(samus.way(Way::kGun));
    if (charged && step == 9) guns.fill_charge();
    if (step >= 10 && step <= 12) press(samus, kInputY, step == 10 ? InputEvent::kPressed : step == 11 ? InputEvent::kHeld : InputEvent::kReleased);
    if (step < 10) return;
    static int most, first_across, last_across;
    static uint32_t looks;
    if (step == 10) most = 0, first_across = last_across = 0, looks = 0;
    int fly = 0;
    for (const Shot& shot : g_shots.m_shots) {
        if (!shot.m_flies || shot.m_beam != which.beam) continue;
        ++fly, looks |= 1u << shot.m_look;
        last_across = shot.m_pictures[0].m_across;
        if (!first_across) first_across = last_across;
    }
    most = std::max(most, fly);
    if (step >= 11 && step < 26) save(name + "_" + std::to_string(step));
    if (step + 1 < kEach) return;
    std::printf("  %s: %d at once, the first picture from %d to %d\n", name.c_str(), most, first_across, last_across);
    check(most == which.shots && looks == (charged ? 2u : 1u), name + ": as many shots as the beam has fly");
    check(which.grows ? last_across > first_across : last_across == first_across && first_across > 0, name + (which.grows ? ": they grow" : ": they stay as large as they are"));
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
    if (frame == kPut) g_renderer = &keeper;
    if (frame >= kPut + kSettles && samus) {
        const uint32_t since = frame - kPut - kSettles, which = since / kEach;
        if (which < 2 * std::size(kFired)) fires_beam(since % kEach, *samus, kFired[which % std::size(kFired)], which >= std::size(kFired));
    } else if (frame == kPut && samus) {
        samus->put_at(ground_under(*samus, kFrom));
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
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-beams-in-play-" + std::to_string(std::random_device()()));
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
    if (right != 31 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 31 && !wrong ? 0 : 1;
}
