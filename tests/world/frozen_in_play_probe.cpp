// The game itself, without a window, in the first level: Samus shoots a hornoad and a gullugg with the Ice Beam. Each freezes at the first hit and loses no life by it, stands still, thaws after its time and
// goes on; after a charged shot that is longer, and it doesn't hurt her who touches it. Then one is shot until it dies frozen, and is gone at once.
// She stands on a frozen hornoad, and one blow kills it. Of each that dies so five pieces of ice fly off, and are gone after two seconds.
// With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card. The dump is MSR_DUMP's; saves go into a folder made for this.
#include <algorithm>
#include <cmath>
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
#include "game/engine/blackboard.h"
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
#include "game/graphics/model_object.h"
#include "game/script/script_host.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/balance_file.h"
#include "game/world/actor_class.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
#include "game/world/fx_component.h"
#include "game/world/gun_component.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/movement.h"
#include "game/world/scenario.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/start_point.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kSteps = 3000;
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

// One of that kind that lives, the nearest to that place.
CEntity* nearest(const char* kind, float x, float y) {
    CEntity* best = nullptr;
    float least = 0;
    for (const CSpawnGroupComponent* const group : groups())
        for (const CSpawnPointComponent* const each : group->m_points)
            if (CEntity* const one = each->m_last.get(); one && one->actor_class && one->actor_class->name == StringId(kind) && frozen_of(*one) && !life_of(*one)->is_dead()) {
                const Vector3 at = one->place.place();
                const float far = std::hypot(at.x - x, at.y - y);
                if (!best || far < least) best = one, least = far;
            }
    return best;
}

void aims_and_fires(CEntity& samus, const CEntity& it, uint32_t step, bool fires) {
    auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput));
    const Vector3 her = samus.place.place(), its = it.place.place();
    const float x = its.x - her.x, y = its.y + 30 - (her.y + 110), far = std::hypot(x, y);
    input->m_listener.take({kInputL, step == 1 ? InputEvent::kPressed : InputEvent::kHeld, 0.0f, 1.0f});
    for (const uint64_t key : {kInputStickX, kInputStickXFull}) input->m_listener.take({key, InputEvent::kHeld, 0.0f, x / far});
    for (const uint64_t key : {kInputStickY, kInputStickYFull}) input->m_listener.take({key, InputEvent::kHeld, 0.0f, y / far});
    constexpr uint32_t kFires = 20, kEvery = 16;
    if (fires && step >= kFires && (step - kFires) % kEvery < 3) input->m_listener.take({kInputY, static_cast<InputEvent>((step - kFires) % kEvery + 1), 0.0f, 1.0f});
}

void takes_ice_beam(CEntity& samus) {
    static_cast<CInventoryComponent*>(samus.way(Way::kInventory))->set(StringId("ITEM_WEAPON_ICE_BEAM"), 1);
    auto& guns = *static_cast<CGunComponent*>(samus.way(Way::kGun));
    Blackboard none;
    guns.player_is_reset(none);
    guns.next_gun();
}

std::vector<CEntity*> pieces() {
    static const StringId kPiece("ice_casquery");
    std::vector<CEntity*> all;
    for (CEntity* const one : game_entities().m_stepped.m_entities)
        if (one && one->actor_class && one->actor_class->name == kPiece && !one->is_going) all.push_back(one);
    return all;
}

int shapes_seen(const CEntity& piece) {
    int seen = 0;
    const auto* const its = dynamic_cast<const CModelUpdaterComponent*>(piece.way(Way::kModelUpdater));
    ModelObject* const model = its && its->m_held ? its->m_held->m_object.m_item->model() : nullptr;
    for (const char* const name : {"OB_TrozoCarne01", "OB_TrozoCarne03", "OB_TrozoCarne05", "OB_TrozoCarne06"})
        if (const ObjectMeshId* const part = model ? model->find_id(StringId(name).hash()) : nullptr) seen += part->m_shown;
    return seen;
}

// From the step in which the creature is gone; true once the pieces are, too.
bool pieces_fly(uint32_t since, const Vector3& from, const std::string& name) {
    static float highest = 0, lowest = 0, widest = 0;
    const std::vector<CEntity*> all = pieces();
    if (since == 0) {
        bool good = all.size() == 5;
        for (const CEntity* const each : all) {
            const Vector3 at = each->place.place();
            good = good && shapes_seen(*each) == 1 && std::hypot(at.x - from.x, at.y - from.y) < 200;
        }
        check(good, name + ": five pieces of ice are where it was, each of one shape"), highest = lowest = from.y, widest = 0;
    }
    for (const CEntity* const each : all) {
        const Vector3 at = each->place.place();
        highest = std::max(highest, at.y), lowest = std::min(lowest, at.y), widest = std::max(widest, std::abs(at.x - from.x));
    }
    for (const uint32_t shown : {2, 6, 12, 20})
        if (since == shown) save(name + "_pieces_" + std::to_string(shown));
    constexpr uint32_t kLast = 70;                   // how far up they go is by chance, and may be little
    if (!all.empty() && since < kLast) return false;
    std::printf("  %s: its pieces were gone after %u steps, went %.0f up, %.0f down and %.0f to a side\n", name.c_str(), since, double(highest - from.y), double(from.y - lowest), double(widest));
    check(all.empty() && since > 55 && highest > from.y + 10 && lowest < from.y - 300 && widest > 200, name + ": they fly off, fall, and are gone after two seconds");
    return true;
}

struct Place {
    const char* kind;
    float x, y;                                      // near it
    float off;                                       // where she stands, from it
    bool touches;                                    // she can reach it
};
constexpr Place kPlaces[] = {{"hornoad", -750, 2100, -450, true}, {"gullugg", -18950, 5400, -380, false}};
// A creature isn't stepped in each of the game's steps, so what it does comes up to four of them late.
constexpr uint32_t kWakes = 40, kLongest = 560;
uint32_t which = 0, began = kPut;

void next(uint32_t frame) { ++which, began = frame + 1; }

void freezes(uint32_t frame, CEntity& samus, const Place& from, bool charged) {
    static EntityHandle handle;
    static float life = 0, energy = 0;
    static Vector3 at;
    static uint32_t froze = 0, thaws = 0, thawed = 0, moved = 0;
    static float ahead = 0;                          // of its time, as it is first seen frozen: a creature that is stepped late counts what it missed
    static CFrozenComponent::State was;
    static float most = 0, least = 0;                // sizes of the ice
    static bool is_late = false;
    const std::string name = std::string(from.kind) + (charged ? "_charged" : "");
    const uint32_t step = frame - began;
    if (step == 0) return samus.put_at(ground_under(samus, {from.x, from.y, 0})), froze = thaws = thawed = moved = 0, was = CFrozenComponent::State::kNot, void();
    if (step < kWakes) return;
    if (step == kWakes) {
        CEntity* const it = nearest(from.kind, from.x, from.y);
        if (!it) return check(false, "there is one: " + name), next(frame);
        handle = EntityHandle(it), life = life_of(*it)->life();
        const Vector3 its = it->place.place();
        std::printf("  %s at %.0f %.0f, life %.0f\n", from.kind, double(its.x), double(its.y), double(life));
        samus.put_at(ground_under(samus, {its.x + from.off, its.y + 60, 0}));
        life_of(samus)->set_life(life_of(samus)->most(), false);
        takes_ice_beam(samus);
        return;
    }
    if (!froze && !from.touches) {                   // of those that fly there, the one that the pictures show too
        const Vector3 her = samus.place.place();
        constexpr float kAbove = 250;
        if (CEntity* const one = nearest(from.kind, her.x, her.y + kAbove)) handle = EntityHandle(one), life = life_of(*one)->life();
    }
    CEntity* const it = handle.get();
    if (!it || step > kLongest) return check(false, name + ": it lives, and all comes in time"), next(frame);
    CFrozenComponent& ice = *frozen_of(*it);
    const Vector3 now = it->place.place();
    if (charged && (step - kWakes) % 16 == 3 && !froze) static_cast<CGunComponent*>(samus.way(Way::kGun))->fill_charge();
    aims_and_fires(samus, *it, step - kWakes, !froze);
    if (!from.touches) life_of(samus)->set_life(life_of(samus)->most(), false);   // several gulluggs fly there, and would kill her in time
    if (ice.m_state != was) {
        std::printf("  %u: %d after %.3f s of the one before, at %.1f %.1f, angle %.2f, \"%s\", life %.1f\n", frame, int(ice.m_state), double(ice.m_for), double(now.x), double(now.y),
                    double(it->place.angles().y), actions_of(*it).c_str(), double(life_of(*it)->life()));
        was = ice.m_state;
        if (!froze && ice.is_frozen()) froze = frame, at = now, ahead = ice.m_for, energy = life_of(samus)->life();
        else if (froze && ice.m_state == CFrozenComponent::State::kThaws) thaws = frame, save(name + "_thaws");
        else if (froze && !ice.is_frozen()) thawed = frame, save(name + "_thawed");
        if (thawed == frame) check(!ice.m_ice[0] && !ice.m_ice[1] && least < most - 0.01f, name + ": the ice melted, and is gone");
        if (froze == frame) check(life_of(*it)->life() == life, name + ": the shot that freezes it doesn't hurt it");
    }
    if (froze == frame) {
        auto* const effects = dynamic_cast<CFXComponent*>(it->way(Way::kFX));
        check(ice.m_ice[0] && !ice.m_ice[1] == !charged && effects && effects->effect(StringId("Frozen")), name + ": ice is on it, and the effect of the cold");
        most = 0, least = 100, is_late = false;
    }
    if (froze && ice.m_ice[0]) {
        const float size = ice.m_ice[0]->m_object.m_place.scale().x;
        most = std::max(most, size), least = std::min(least, size);
    }
    if (froze && frame == froze + 2) save(name + "_frozen");
    static const StringId kMelts("generic/ice_unfreeze_02.wav");
    static bool melts = false;
    melts = frame != froze && (melts || (ice.is_frozen() && sounds_heard_of(kMelts)));
    constexpr float kLate = 0.12f;
    const bool thaws_now = ice.m_state == CFrozenComponent::State::kThaws;
    if (froze && !is_late && (thaws_now || ice.m_state == CFrozenComponent::State::kInFrame) && ice.m_for > (thaws_now ? ice.m_thaw_seconds : ice.m_seconds) - kLate) is_late = true, save(name + "_late");
    if (froze && !thawed && (now.x != at.x || now.y != at.y)) moved = moved ? moved : frame, at = now;
    if (charged && from.touches && froze && !thawed && frame == froze + 30) samus.put_at(ground_under(samus, {now.x - 60, now.y + 60, 0}));
    if (charged && from.touches && froze && !thawed && frame == froze + 60) check(life_of(samus)->life() == energy, name + ": it doesn't hurt her who touches it"), samus.put_at(ground_under(samus, {now.x + from.off, now.y + 60, 0}));
    if (!thawed || frame < thawed + 40) return;
    std::printf("  %s: frozen at %u, thaws at %u, thawed at %u, moved at %u\n", from.kind, froze, thaws, thawed, moved);
    const float seconds = float(thawed - froze) / 30, all = std::max(ice.m_seconds, ice.m_thaw_seconds) + (charged ? ice.m_seconds_charged - ice.m_seconds : 0);
    std::printf("  %.3f s of %.3f\n", double(seconds), double(all));
    check(melts && !sounds_heard_of(kMelts), name + ": it is heard as it melts, and not after");
    check(!moved && seconds + ahead > all - 0.05f && seconds < all + 0.4f, name + ": it stands still, and thaws after its time");
    check(now.x != at.x || now.y != at.y, name + ": then it goes on");
    next(frame);
}

void dies(uint32_t frame, CEntity& samus, const Place& from) {
    static EntityHandle handle;
    static float life = 0;
    static uint32_t dead = 0, gone = 0;
    static Vector3 was;
    const std::string name = from.kind;
    if (gone) return pieces_fly(frame - gone, was, name + "_shot") ? gone = 0, next(frame) : void();
    const uint32_t step = frame - began;
    if (step == 0) {
        CEntity* const it = nearest(from.kind, from.x, from.y);
        if (!it) return check(false, "there is another " + name), next(frame);
        handle = EntityHandle(it), life = 30, dead = 0;
        life_of(*it)->set_life(life, false);          // not all of its life, which takes a while
        const Vector3 its = it->place.place();
        return samus.put_at(ground_under(samus, {its.x + from.off, its.y + 60, 0}));
    }
    CEntity* const it = handle.get();
    if (dead && !it) return check(frame <= dead + 8, name + ": dead, it is gone at once"), gone = frame, pieces_fly(0, was, name + "_shot"), void();
    if (!it || step > kLongest) return check(false, name + ": it dies by her shots"), next(frame);
    was = it->place.place();
    aims_and_fires(samus, *it, step, !dead);
    if (life_of(*it)->life() == life) return;
    std::printf("  %u: life %.1f, from %.1f, frozen %d\n", frame, double(life_of(*it)->life()), double(life), int(frozen_of(*it)->m_state));
    life = life_of(*it)->life();
    if (life_of(*it)->is_dead()) dead = frame, check(is_frozen(*it), name + ": it dies frozen");
}

void carries(uint32_t frame, CEntity& samus, const Place& from) {
    static EntityHandle handle;
    static Vector3 stood, was;
    static uint32_t froze = 0, gone = 0;
    static bool is_ice = false;
    constexpr uint32_t kDrops = 5, kStands = 45, kStays = 65, kBeside = 66, kStrikes = 80;
    const std::string name = from.kind;
    const uint32_t step = frame - began, since = frame - froze;
    if (gone) return pieces_fly(frame - gone, was, name + "_blow") ? gone = 0, next(frame) : void();
    if (step == 0) return samus.put_at(ground_under(samus, {from.x, from.y, 0}));
    if (step < kWakes) return;
    if (step == kWakes) {
        CEntity* const it = nearest(from.kind, from.x, from.y);
        if (!it) return check(false, "there is a third " + name), next(frame);
        handle = EntityHandle(it), froze = 0;
        const Vector3 its = it->place.place();
        life_of(samus)->set_life(life_of(samus)->most(), false);
        return samus.put_at(ground_under(samus, {its.x + from.off, its.y + 60, 0}));
    }
    CEntity* const it = handle.get();
    if (!it && froze) return check(is_ice && since > kStrikes && since < kStrikes + 10, name + ": one blow kills it, frozen, and it is gone at once"), gone = frame, pieces_fly(0, was, name + "_blow"), void();
    if (!it || step > kLongest) return check(false, name + ": it freezes, and a blow kills it"), next(frame);
    const Vector3 its = was = it->place.place(), her = samus.place.place();
    if (!froze) {
        if (step % 16 == 3) static_cast<CGunComponent*>(samus.way(Way::kGun))->fill_charge();
        aims_and_fires(samus, *it, step, true);
        if (is_frozen(*it)) froze = frame;
        return;
    }
    is_ice = is_frozen(*it);
    const auto& moves = *static_cast<const CMovementComponent*>(samus.way(Way::kMovement));
    if (since == kDrops) samus.put_at({its.x, its.y + 250, 0});
    if (since == kStands) {
        std::string layers;
        for (const ColliderRow& row : static_cast<const CCollisionComponent*>(it->way(Way::kCollision))->m_rows) layers += " " + std::string(row.m_name.c_str()) + " " + std::to_string(row.m_collider->m_layers);
        std::printf("  she is at %.1f %.1f, it at %.1f %.1f, in the air %d, its colliders%s\n", double(her.x), double(her.y), double(its.x), double(its.y), moves.in_air, layers.c_str());
        stood = her, save(name + "_stands");
    }
    if (since == kStays) check(!moves.in_air && her.y > its.y + 40 && her.y == stood.y && std::abs(her.x - its.x) < 30, name + ": she stands on it");
    if (since == kBeside + 9) stood = her;
    if (since == kBeside + 11) check(her.x == stood.x && her.x > its.x - 130 && her.x < its.x - 40, name + ": and is stopped by it");
    if (since == kBeside) samus.put_at(ground_under(samus, {its.x - 150, its.y + 60, 0}));
    auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput));
    if (since > kBeside && since < kBeside + 12)
        for (const uint64_t key : {kInputStickX, kInputStickXFull}) input->m_listener.take({key, InputEvent::kHeld, 0.0f, 1.0f});
    if (since >= kStrikes && since < kStrikes + 3) input->m_listener.take({kInputX, static_cast<InputEvent>(since - kStrikes + 1), 0.0f, 1.0f});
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
    if (frame == kPut) g_renderer = &keeper, start_action(*samus, "relax", kOnlyAfter);   // at this start the level's script has her wait as one who uses the ship: so she can't jump, fire or strike
    if (which > 3 * std::size(kPlaces)) return keeper.told.clear();
    const bool is_last = which == 3 * std::size(kPlaces);
    const Place& from = kPlaces[is_last ? 0 : which / 3];
    is_last ? carries(frame, *samus, from) : which % 3 == 2 ? dies(frame, *samus, from) : freezes(frame, *samus, from, which % 3 == 1);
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
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-frozen-in-play-" + std::to_string(std::random_device()()));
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
    if (right != 39 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 39 && !wrong ? 0 : 1;
}
