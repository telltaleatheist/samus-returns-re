// The game itself, without a window, in the first level: before a door with a missile's shield Samus fires a plain shot, which does nothing, a missile, which breaks the
// shield, and a plain shot again, which opens the door. The eyes of the Spazer Beam's door shut and open, and it breaks: its gun isn't ported, so these hits are given by
// hand. Both are gone as the level is entered again. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card. The dump is MSR_DUMP's; saves
// go into a folder made for this.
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
#include "game/collision/collider.h"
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
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/actor_class.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/door_life.h"
#include "game/world/door_shield_life.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/input_component.h"
#include "game/world/life_component.h"
#include "game/world/scenario.h"
#include "game/world/start_point.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kLooks = kPut + 320, kAgain = kLooks + 170, kThere = kAgain + 100, kSteps = kThere + 60;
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

std::string actions_of(const CEntity& of) {
    std::string all;
    if (const auto* const its = dynamic_cast<const CAnimationComponent*>(of.way(Way::kAnimation)); its && its->m_tree)
        for (const CAnimatedNode* const node : its->m_tree->m_animated)
            if (node->m_runs && node->m_playing.m28) all += (all.empty() ? "" : " ") + std::string(node->m_playing.m28->name.c_str());
    return all;
}

// What a player's button does: pressed, held, released.
void press(CEntity& samus, uint64_t key, uint32_t since, uint32_t last = 2) {
    if (auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput)); input && since <= last)
        input->m_listener.take({key, since == 0 ? InputEvent::kPressed : since == last ? InputEvent::kReleased : InputEvent::kHeld, 0.0f, 1.0f});
}

constexpr uint32_t kSettles = 40, kShot = 1, kMissile = 2, kOpens = 3, kPart = 90;
const char* const kShield = "LE_MissileShield_Door_002";
const char* const kEyes = "LE_SpazerShield_Door_012";
constexpr Vector3 kBefore{9000, -4100, 0};

// Who was put into the level under this name, or null once it is gone.
CEntity* one_called(const char* name) {
    const auto* const level = static_cast<const Scenario*>(game_entities().m_scenario);
    if (level)
        for (const EntityHandle& each : level->m_actors)
            if (each.get() && each.get()->name == StringId(name) && !each.get()->is_going) return each.get();
    return nullptr;
}

bool is_open(const char* door) {
    CEntity* const its = one_called(door);
    return its && static_cast<const CDoorLifeComponent*>(its->way(Way::kLife))->state() == CDoorLifeComponent::State::kOpen;
}

// Before a door with a missile's shield: a plain shot, a missile, and a plain shot again.
void shoots_shield(uint32_t step, CEntity& samus) {
    static const char* const kDoor = "Door002";
    CEntity* const shield = one_called(kShield);
    if (step == 0) return samus.put_at(ground_under(samus, kBefore)), samus.place.take_angles({0, 1.5707964f, 0});
    if (step < kSettles) return;
    const uint32_t part = (step - kSettles) / kPart + 1, since = (step - kSettles) % kPart;
    if (part == kMissile && since < 30) press(samus, kInputR, since, 29);
    if (part <= kOpens) press(samus, kInputY, part == kMissile ? since - 12 : since);
    if (since % 6 == 0 || (part == kMissile && since > 12 && since < 24)) save("shield_" + std::to_string(part) + "_" + std::to_string(since));
    if (shield && part == kMissile && since % 6 == 0) {
        const auto& its = *static_cast<const CDoorShieldLifeComponent*>(shield->way(Way::kLife));
        std::printf("  %u: \"%s\", goes in %.2f, gone in %.2f, its first color %.2f\n", since, actions_of(*shield).c_str(), double(its.m_goes_in), double(shield->seconds_left),
                    double(shield->way(Way::kModelUpdater)->drawn_model()->model()->m_materials[0].m_mix[0][3]));
    }
    if (part == kShot && since == 0) check(shield && one_called(kDoor), "a shield is before the door");
    if (part == kShot && since == kPart - 1) check(shield && shield->seconds_left < 0 && !is_open(kDoor), "a plain shot does the shield no harm, and its door stays shut");
    if (part == kMissile && since == kPart - 1) check(!shield && !is_open(kDoor), "a missile breaks it, and it is gone, with the door still shut");
    if (part == kOpens && since == kPart - 1) check(is_open(kDoor), "a plain shot opens the door then");
}

// The Spazer Beam's gun isn't hers in this game: the hits on the eyes are given by hand.
void hits_eyes(uint32_t step, CEntity& samus) {
    if (step == 0) return samus.put_at(ground_under(samus, {-18950 - 350, 5400, 0})), samus.place.take_angles({0, 1.5707964f, 0});
    if (step < kSettles) return;
    const uint32_t since = step - kSettles;
    CEntity* const it = one_called(kEyes);
    auto* const its = it ? dynamic_cast<CDoorSpazerBeamLifeComponent*>(it->way(Way::kLife)) : nullptr;
    const auto lids = [&] {
        int shut = 0;
        for (const char* const lid : {"C01_EyeLid_Ch", "C02_EyeLid_Ch", "C03_EyeLid_Ch"}) shut += it->way(Way::kModelUpdater)->drawn_model()->model()->find_id(name_hash(lid))->m_shown;
        return shut;
    };
    const auto hits = [&](const char* eye) {
        for (const auto& row : dynamic_cast<CCollisionComponent*>(it->way(Way::kCollision))->m_rows)
            if (row.m_kind == StringId(eye)) {
                Hit hit;
                hit.m_by = &samus, hit.m_touched = row.m_collider.get(), hit.m_kinds = CTunableSpazerBeam::s_tunable.source.kinds, hit.m_damage = 50;
                return its->hit(hit);
            }
        return HitResult::kNothing;
    };
    static float life = 0;
    static HitResult answers[3];
    if (since == 0) {
        check(its, "a door with three eyes is there");
        if (its) life = its->m_life, std::printf("  %d of its eyes are shut, %.0f left; a shot of the Spazer Beam is of the kinds %x\n", lids(), double(life), CTunableSpazerBeam::s_tunable.source.kinds);
        save("eyes_open");
    }
    if (!its && since < 60) return;
    if (since == 1) answers[0] = hits("eye1");
    if (since == 3) check(answers[0] == HitResult::kHurt && lids() == 1 && its->m_life == life, "a hit on one eye shuts it and does no harm"), save("one_shut");
    if (since == 20) check(lids() == 0, "it opens again");
    if (since >= 21 && since < 60 && since % 9 == 3) for (const char* const eye : {"eye1", "eye2", "eye3"}) hits(eye);
    if (its && since % 9 == 4) std::printf("  %u: %.0f left, \"%s\"\n", since, double(its->m_life), actions_of(*it).c_str());
    if (since >= 21 && since < 90 && since % 3 == 0) save("eyes_" + std::to_string(since));
    if (since == 24) check(its->m_life == life - 50 && lids() == 3, "three at once do");
    const auto* const effects = it ? dynamic_cast<const CFXComponent*>(it->way(Way::kFX)) : nullptr;
    if (since == 24) check(effects && effects->m_hurt_model, "it is lit up then");
    if (since == 48) check(effects && effects->m_dissolving && effects->m_dissolving->m_object.m_on, "without life it dissolves");
    if (since == 120) check(!it, "and break it at last"), save("eyes_gone");
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    const auto asks = [&game] { game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String("")); };
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        game.ask_for_mode(String("INGAME"));
        asks();
        game.m_skip_recovery_once = true;       // the game would restart first
    }
    CEntity* const samus = frame >= kPut ? game_entities().m_player.get() : nullptr;
    if (frame == kPut) g_renderer = &keeper;
    if (frame == kAgain) asks();
    // Who is far off only begins to play as she comes near.
    if (frame == kThere && samus) check(one_called(kShield), "as the level is entered again a shield is there while she is far off"), samus->put_at(ground_under(*samus, kBefore));
    if (frame == kSteps - 2) check(samus && !one_called(kShield) && one_called("Door002") && !one_called(kEyes), "but gone once she comes near, and so are the eyes");
    if (!samus || frame >= kAgain) return keeper.told.clear();
    if (frame < kLooks) shoots_shield(frame - kPut, *samus);
    else hits_eyes(frame - kLooks, *samus);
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
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-door-shields-in-play-" + std::to_string(std::random_device()()));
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
    if (right != 14 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 14 && !wrong ? 0 : 1;
}
