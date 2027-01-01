// The game itself, without a window, in the first level: with L held Samus aims a little above a hornoad and fires, and turns to it and hits it; then too far above it, and doesn't.
// Her laser is seen meanwhile: it goes to that hornoad, is away after the shot and comes back; straight ahead it ends at a wall; and it is gone as L is let go.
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
#include "game/sound/game_sounds.h"
#include "game/tunables/balance_file.h"
#include "game/world/actor_class.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/input_component.h"
#include "game/world/life_component.h"
#include "game/world/scenario.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/start_point.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kSteps = 1300;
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

// Whom the point of this name in the level made.
CEntity* made_by(const char* point) {
    const auto* const level = static_cast<const Scenario*>(game_entities().m_scenario);
    if (!level) return nullptr;
    for (const EntityHandle& each : level->m_actors)
        if (const auto* const group = each.get() ? dynamic_cast<const CSpawnGroupComponent*>(each.get()->part(StringId("SPAWNGROUP"))) : nullptr)
            for (const CSpawnPointComponent* const one : group->m_points)
                if (one->entity->name == StringId(point)) return one->m_last.get();
    return nullptr;
}

// So far above it the shot would pass, and what comes of it.
struct Turn {
    const char* name;
    float above;
    bool turns;
} constexpr kTurns[] = {{"beside", 27, true}, {"too_far_off", 80, false}};
uint32_t turn = 0, began = kPut;

// The angle, from ahead, at which a line from her muzzle passes so far above all of it that can be hit.
float angle_above(const CEntity& it, const Vector3& from, float above) {
    float angle = -2;
    for (const auto& row : dynamic_cast<const CCollisionComponent*>(it.way(Way::kCollision))->m_rows) {
        Collider& its = *row.m_collider;
        if (!(its.m_layers & kHittableEnemy)) continue;
        its.find_bounds();
        for (const float x : {its.m_bounds.least.x, its.m_bounds.most.x}) {
            const float across = x - from.x, up = its.m_bounds.most.y - from.y;
            angle = std::max(angle, std::atan2(up, across) + std::asin(above / std::hypot(across, up)));
        }
    }
    return angle;
}

// Her laser, or null while none is seen. Its length is its size along itself.
const EffectObject* laser_of(const CEntity& samus) {
    HeldEffect* const its = dynamic_cast<CFXComponent*>(samus.way(Way::kFX))->effect(StringId("lasertarget"));
    return its && its->m_object.m_on ? &its->m_object : nullptr;
}
float length_of(const EffectObject* laser) { return laser ? const_cast<EffectObject*>(laser)->m_place.scale().x : 0; }

void next(uint32_t frame) { ++turn, began = frame + 1; }

// She stands off from it with L held, aims past it, and fires as soon as her gun points there and it only walks or stands.
void aims_beside(uint32_t frame, CEntity& samus) {
    const uint32_t step = frame - began;
    const Turn& now = kTurns[turn];
    constexpr uint32_t kGoes = 32;
    constexpr float kFar = 420, kNear = 250;
    static float life = 0, angle = 0;
    static uint32_t aims = 0, fired = 0;
    static bool turned = false;
    if (step == 0) return fired = aims = 0, turned = false, samus.put_at(ground_under(samus, {-750, 2100, 0}));
    if (step < kGoes) return;
    CEntity* const it = made_by("Hornoad_003");
    if (!it || step > 500) return check(false, "a hornoad stands or walks before her"), next(frame);
    const float across = it->place.place().x - samus.place.place().x;
    const auto& aim = *static_cast<const CAimComponent*>(samus.way(Way::kAim));
    auto& listener = dynamic_cast<CInputComponent*>(samus.way(Way::kInput))->m_listener;
    if (!fired && (across < kNear || across > kFar + 50))
        return aims = step + 5, samus.put_at(ground_under(samus, {it->place.place().x - kFar, 2100, 0})), samus.place.take_angles({0, 1.5707964f, 0});
    if (step < aims) return;
    if (!fired) {
        AutoAim from;
        aim.place_cone(step == aims ? 0 : angle, from);
        angle = angle_above(*it, from.from, now.above);
    }
    listener.take({kInputL, step == aims ? InputEvent::kPressed : InputEvent::kHeld, 0.0f, 1.0f});
    for (const uint64_t key : {kInputStickX, kInputStickXFull}) listener.take({key, InputEvent::kHeld, 0.0f, std::cos(angle)});
    for (const uint64_t key : {kInputStickY, kInputStickYFull}) listener.take({key, InputEvent::kHeld, 0.0f, std::sin(angle)});
    const float aimed_off = std::remainder(aim.m_free_angle - angle, 6.2831853f);
    if (!fired && step > aims + 10 && std::abs(aimed_off) < 0.02f && (plays_action(*it, "walk") || plays_action(*it, "relax"))) fired = step, life = life_of(*it)->m_life, save(std::string(now.name) + "_before");
    if (!fired) return;
    press(samus, kInputY, step - fired);
    if (step < fired + 6) std::printf("  %u: \"%s\" %.0f from her, asks for %.3f, aims at %.3f, off %.3f, at %s\n", step - fired, actions_of(*it).c_str(), double(across), double(angle), double(aim.m_free_angle), double(aim.m_near.off), aim.m_near.who.get() ? "one" : "none");
    if (step == fired) {
        std::printf("  her laser is %.0f long, and %s\n", double(length_of(laser_of(samus))), aim.m_laser_finds ? "goes to one" : "goes to none");
        check(laser_of(samus) && aim.m_laser_finds == now.turns, now.turns ? "her laser says that the shot will turn to it" : "her laser says that it won't");
    }
    if (step == fired + 3) check(!laser_of(samus), "it goes with the shot");
    static bool hums = false;
    if (step == fired + 1) hums = false;
    hums |= step > fired + 3 && sounds_heard_of(StringId("actors/samus/apuntado_laser.wav")) > 0;
    if (step == fired + 25) check(hums, "it is heard as it comes back");
    if (step == fired + 25) check(laser_of(samus), "and is back later"), save(std::string(now.name) + "_after");
    turned |= aim.m_near.who.get() == it && aim.m_near.off < -0.02f;
    if (step == fired + 3) save(now.name);
    if (step < fired + 40) return;
    std::printf("  %s: %.0f of %.0f left\n", now.name, double(life_of(*it)->m_life), double(life));
    const auto& its = *static_cast<const CCharClassAimComponent*>(aim.settings);
    std::printf("  her file: %.0f wide, %.0f long, %.0f to the edges\n", double(its.auto_aim_width), double(its.auto_aim_length), double(its.auto_aim_cone_length));
    check(turned == now.turns, now.turns ? "aimed freely a little above a hornoad she turns to it as she fires" : "aimed too far above it she doesn't turn");
    check((life_of(*it)->m_life < life) == now.turns, now.turns ? "and the shot hits it" : "and the shot misses it");
    next(frame);
}

// With L held she aims straight ahead, and lets go.
void aims_ahead(uint32_t frame, CEntity& samus) {
    const uint32_t step = frame - began;
    constexpr uint32_t kHolds = 40, kFor = 30;
    if (step == 0) return samus.put_at(ground_under(samus, {-750, 2100, 0}));
    if (step < kHolds) return;
    auto& listener = dynamic_cast<CInputComponent*>(samus.way(Way::kInput))->m_listener;
    const auto& aim = *static_cast<const CAimComponent*>(samus.way(Way::kAim));
    const EffectObject* const laser = laser_of(samus);
    if (step < kHolds + kFor) {
        listener.take({kInputL, step == kHolds ? InputEvent::kPressed : InputEvent::kHeld, 0.0f, 1.0f});
        for (const uint64_t key : {kInputStickX, kInputStickXFull}) listener.take({key, InputEvent::kHeld, 0.0f, 1.0f});
        for (const uint64_t key : {kInputStickY, kInputStickYFull}) listener.take({key, InputEvent::kHeld, 0.0f, 0.0f});
    }
    if (step == kHolds + kFor - 1) {
        AutoAim from;
        aim.place_cone(aim.m_free_angle, from);
        std::printf("  at %.2f it is %.1f long, from %.1f %.1f\n", double(aim.m_free_angle), double(length_of(laser)), double(from.from.x), double(from.from.y));
        check(laser && length_of(laser) > 200 && length_of(laser) < 600, "ahead of her it ends at the wall");
        save("at_wall");
    }
    if (step == kHolds + kFor) check(laser, "it is there until then"), listener.take({kInputL, InputEvent::kReleased, 0.0f, 1.0f});
    if (step == kHolds + kFor + 3) {
        check(!laser, "her laser is gone as L is let go");
        save("let_go");
        next(frame);
    }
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
    if (frame == kPut) g_renderer = &keeper;
    if (turn < std::size(kTurns)) aims_beside(frame, *samus);
    else if (turn == std::size(kTurns)) aims_ahead(frame, *samus);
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
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-near-aim-in-play-" + std::to_string(std::random_device()()));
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
    if (right != 16 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 16 && !wrong ? 0 : 1;
}
