// The game itself, without a window, in the first level: Samus is short of energy and missiles and shoots a hornoad; what it drops falls and lies there, she goes near, and it comes to her and she has more of
// what it gives. The HUD counts down with the hit that makes her short of energy, and up with what she takes; then she fires a missile, and it counts that too. That by chance nothing falls is taken from this hornoad. Its Aeion, which she can't use, fades as she is near. The dump is MSR_DUMP's; saves go into a folder made for this.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>

#include "app/run_game.h"
#include "check.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/menus/ingame_menu.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/tunables/world_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/drop_component.h"
#include "game/world/entity_lists.h"
#include "game/world/flying_drops.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/life_component.h"
#include "game/world/scenario.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/special_energy_component.h"
#include "game/world/start_point.h"
#include "platform/fs/storages.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kSteps = 1100;
constexpr float kFewLife = 30, kFewMissiles = 2, kFewAeion = 240;
int right = 0, wrong = 0;
std::string wrong_ones;

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
    if (!good) wrong_ones += "WRONG: " + what + "\n";
}

// The creature that the point of this name made.
CEntity* creature_of(const char* point) {
    static const StringId kGroup("SPAWNGROUP");
    const auto* const level = static_cast<const Scenario*>(game_entities().m_scenario);
    if (!level) return nullptr;
    for (const EntityHandle& each : level->m_actors) {
        CEntity* const one = each.get();
        const auto* const group = one ? dynamic_cast<const CSpawnGroupComponent*>(one->part(kGroup)) : nullptr;
        if (!group) continue;
        for (const CSpawnPointComponent* const its : group->m_points)
            if (its->entity->name == StringId(point)) return its->m_last.get();
    }
    return nullptr;
}

bool is_aeion(const FlyingDrop& its) { return its.m_kind == DropKind::kAeion || its.m_kind == DropKind::kBigAeion; }

const FlyingDrop* fallen(bool aeion = false) {
    for (const FlyingDrop& each : flying_drops().m_drops)
        if (each.m_used && is_aeion(each) == aeion) return &each;
    return nullptr;
}

float missiles_of(const CEntity& samus) {
    const auto* const items = static_cast<const CInventoryComponent*>(samus.way(Way::kInventory));
    return items ? items->amount(CTunableDroppableBillboard::s_tunable.missile_current) : -1;
}

void stands_at(CEntity& samus, float x, float y) { samus.put_at(ground_under(samus, {x, y, samus.place.place().z})); }

void shoots_at(CEntity& samus, const CEntity& it, uint32_t step) {
    auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput));
    if (!input) return;
    const Vector3 her = samus.place.place(), its = it.place.place();
    const float x = its.x - her.x, y = its.y + 40 - (her.y + 110), far = std::sqrt(x * x + y * y);
    input->m_listener.take({kInputL, step == 1 ? InputEvent::kPressed : InputEvent::kHeld, 0.0f, 1.0f});
    for (const uint64_t key : {kInputStickX, kInputStickXFull}) input->m_listener.take({key, InputEvent::kHeld, 0.0f, x / far});
    for (const uint64_t key : {kInputStickY, kInputStickYFull}) input->m_listener.take({key, InputEvent::kHeld, 0.0f, y / far});
    if (step >= 30 && step % 12 < 3) input->m_listener.take({kInputY, static_cast<InputEvent>(step % 12 + 1), 0.0f, 1.0f});
}

const CIngameMenu* play_menu() { return static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get()); }

// The number and the counter itself.
bool hud_shows(float energy) {
    const CIngameMenu* const menu = play_menu();
    const CText* const text = menu ? menu->m_energy.m_text.get() : nullptr;
    if (!text || menu->m_state != CIngameMenu::kPlay || menu->m_is_changing || menu->m_energy.m_shown != energy) return false;
    char digits[8];
    std::snprintf(digits, sizeof digits, "%02d", int(std::ceil(energy)) % 100);
    return std::string(text->m_given.begin(), text->m_given.end()) == digits;
}

// The missiles' number is there, and stands out while a shot would use one up.
bool hud_shows_missiles(float missiles, bool readied) {
    const CIngameMenu* const menu = play_menu();
    const CText* const text = menu ? menu->m_ammo[0].m_text.get() : nullptr;
    if (!text || !text->m_own.m_enabled || menu->m_ammo[0].m_shown != missiles) return false;
    return std::string(text->m_given.begin(), text->m_given.end()) == std::to_string(int(missiles)) && text->m_own.m_color.a == (readied ? 1.0f : 0.6f);
}

// Its bar: as long as she can have, and yellow for what she has.
bool hud_shows_aeion(float amount, float most) {
    const CIngameMenu* const menu = play_menu();
    CSprite* const now = menu ? menu->m_aeion_bar.m_now[1].get() : nullptr;
    const CSprite* const line = menu ? menu->m_aeion_bar.m_line.get() : nullptr;
    constexpr float kLongest = 0.4375f, kStep = kLongest / 140;
    if (!now || !line) return false;
    const Placement& seen = now->on_stage();
    return seen.m_enabled && seen.m_visible && seen.m_color.a > 0.9f && std::fabs(now->m_own.m_size.x - amount / 2200 * kLongest) < kStep &&
           std::fabs(line->m_own.m_size.x - most / 2200 * kLongest) < kStep;
}

enum class Leg { kKills, kLies, kTakes, kFires, kAeion, kDone } leg = Leg::kKills;
uint32_t began = kPut;

void next(uint32_t frame, bool good) { leg = good ? Leg(int(leg) + 1) : Leg::kDone, began = frame + 1; }

void kills(uint32_t frame, CEntity& samus) {
    const uint32_t step = frame - began;
    if (step == 0) return stands_at(samus, -750, 2100);     // it is awake only once it was in the picture
    if (step == 32) {
        check(hud_shows(life_of(samus)->life()), "the HUD has her energy");
        Hit hit;
        hit.m_damage = life_of(samus)->life() - kFewLife;
        life_of(samus)->lose_to(hit);
        static_cast<CInventoryComponent*>(samus.way(Way::kInventory))->set(CTunableDroppableBillboard::s_tunable.missile_current, kFewMissiles);
        script::call("guicallbacks.OnPlayerSecondaryGunsChanged");   // as whatever takes them does
        CEntity* const it = creature_of("Hornoad_003");
        CDropComponent* const drops = it ? drop_of(*it) : nullptr;
        if (!drops) return check(false, "there is a hornoad that may drop something"), next(frame, false);
        drops->m_usual.m_nothing = -1, drops->m_usual.m_missile = 0;
        return stands_at(samus, -1234, 2100);
    }
    if (step == 60) check(!hud_shows(kFewLife) && play_menu()->m_energy.m_shown < 99, "it counts down after a hit");
    if (step < 36) return;
    if (const FlyingDrop* const its = fallen()) {
        std::printf("  %u: a drop of kind %d, %.0f of it, at %.0f, %.0f\n", frame, int(its->m_kind), double(its->m_amount), double(its->m_at.x), double(its->m_at.y));
        check(!creature_of("Hornoad_003") || life_of(*creature_of("Hornoad_003"))->is_dead(), "what the hornoad drops falls once it is dead");
        check(its->m_amount > 0 && (its->m_kind == DropKind::kLife || its->m_kind == DropKind::kBigLife || its->m_kind == DropKind::kMissile), "it is of what she is short of");
        check(fallen(true) && fallen(true)->m_fades, "and Aeion that fades");
        stands_at(samus, 100, 2100);
        return next(frame, true);
    }
    if (step > 500) return check(false, "something falls"), next(frame, false);
    if (const CEntity* const it = creature_of("Hornoad_003"); it && !life_of(*it)->is_dead()) shoots_at(samus, *it, step - 35);
}

// She stays farther away than drops come from.
void lies(uint32_t frame, CEntity& samus) {
    static Vector3 at{};
    const uint32_t step = frame - began;
    const FlyingDrop* const its = fallen();
    if (!its) return check(false, "it stays while she is away"), next(frame, false);
    if (step == 0) at = its->m_at;
    if (step < 60) return;
    check(hud_shows(kFewLife), "it is down at what she has left");
    std::printf("  %u: it is at %.0f, %.0f, after %.2f seconds\n", frame, double(its->m_at.x), double(its->m_at.y), double(its->m_age));
    check(std::hypot(its->m_at.x - at.x, its->m_at.y - at.y) > 10 && life_of(samus)->life() == kFewLife && missiles_of(samus) == kFewMissiles, "it has flown out, and she has no more yet");
    stands_at(samus, its->m_at.x - 300, its->m_at.y + 60);
    next(frame, true);
}

void takes(uint32_t frame, CEntity& samus) {
    static DropKind kind{};
    static float amount = 0, first = 0, nearest = 1e9f;
    static uint32_t taken = 0;
    const FlyingDrop* const its = fallen();
    if (its) {
        const Vector3 her = samus.place.place();
        const float far = std::hypot(its->m_at.x - her.x, its->m_at.y - her.y);
        if (first == 0) first = far;
        kind = its->m_kind, amount = its->m_amount, nearest = std::min(nearest, far);
        if (frame > began + 200) check(false, "it comes to her"), next(frame, false);
        return;
    }
    if (!taken) taken = frame;
    if ((fallen(true) || !hud_shows(life_of(samus)->life())) && frame < taken + 90) return;
    const float life = life_of(samus)->life(), missiles = missiles_of(samus);
    std::printf("  %u: it came from %.0f away to %.0f; she has %.0f energy and %.0f missiles\n", taken, double(first), double(nearest), double(life), double(missiles));
    check(first > 200 && nearest < first - 50, "it comes to her");
    check(!fallen(true), "the Aeion is gone");
    check(kind == DropKind::kMissile ? missiles == kFewMissiles + amount && life == kFewLife : life == kFewLife + amount && missiles == kFewMissiles, "she has more by just what it gives");
    check(hud_shows(life) && life > kFewLife, "and the HUD has counted up to it");
    next(frame, true);
}

void fires(uint32_t frame, CEntity& samus) {
    static float had = 0;
    const uint32_t step = frame - began;
    auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput));
    if (step == 0) had = missiles_of(samus);
    if (step == 0) check(hud_shows_missiles(had, false), "the HUD has her missiles");
    if (step < 60) input->m_listener.take({kInputR, step == 0 ? InputEvent::kPressed : InputEvent::kHeld, 0.0f, 1.0f});
    if (step == 28) check(hud_shows_missiles(had, true), "they stand out once she readies them");
    if (step >= 30 && step < 33) input->m_listener.take({kInputY, static_cast<InputEvent>(step - 29), 0.0f, 1.0f});
    if (step == 58) check(missiles_of(samus) == had - 1 && hud_shows_missiles(had - 1, true), "a shot takes one, on the HUD too");
    if (step == 60) input->m_listener.take({kInputR, InputEvent::kReleased, 0.0f, 1.0f});
    if (step < 90) return;
    check(hud_shows_missiles(had - 1, false), "and they stand back as she puts them away");
    next(frame, true);
}

// One that doesn't fade, now that she has an ability; before that the bar isn't seen.
void takes_aeion(uint32_t frame, CEntity& samus) {
    static uint32_t taken = 0;
    constexpr uint32_t kSeen = 3;
    const uint32_t step = frame - began;
    CSpecialEnergyComponent* const aeion = aeion_of(samus);
    if (!aeion) return check(false, "she has the part for her Aeion"), next(frame, false);
    if (step == 0) {
        check(aeion->most() == 1000 && aeion->amount() == aeion->most(), "a new game gives her all of 1000 Aeion");
        CAbilityComponent* const abilities = abilities_of(samus);
        check(abilities && !hud_shows_aeion(1000, 1000), "without an ability the HUD has no bar of Aeion");
        if (abilities) abilities->unlock_ability("ScanningPulse", true);
        return;
    }
    if (step < kSeen) return;
    if (step == kSeen) {
        check(hud_shows_aeion(1000, 1000), "with one its bar is there and full");
        aeion->use(1000 - kFewAeion);
        check(aeion->amount() == kFewAeion, "what is used up is gone");
        DropAsked asked{};
        asked.kind = DropKind::kAeion, asked.from = &samus, asked.toward = {1, 0, 0}, asked.distance = 100, asked.seconds = 0.2f;
        const Vector3 her = samus.place.place();
        return fly_out_from(asked, {her.x + 250, her.y + 60, her.z});
    }
    if (step == kSeen + 3) check(hud_shows_aeion(kFewAeion, 1000), "the bar goes down at once");
    if (fallen(true)) {
        taken = frame;
        if (step > 200) check(false, "the Aeion comes to her"), next(frame, false);
        return;
    }
    if (frame < taken + 60) return;
    const auto* const items = static_cast<const CInventoryComponent*>(samus.way(Way::kInventory));
    std::printf("  %u: she has %.0f Aeion\n", frame, double(aeion->amount()));
    check(step > kSeen + 5 && aeion->amount() == kFewAeion + CTunableDroppableBillboard::s_tunable.energy_amount, "a drop of Aeion fills up by just what it gives");
    check(items->amount(StringId("ITEM_CURRENT_SPECIAL_ENERGY")) == aeion->amount(), "and her items keep it");
    check(hud_shows_aeion(aeion->amount(), 1000) && play_menu()->m_aeion.m_shown == play_menu()->m_aeion.m_wanted, "and the bar has grown to it");
    next(frame, true);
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
    if (frame == kPut) script::call("Scenario.WriteToBlackboard", {"MeleeTutoPlayed", "b", true});   // the lesson would wait for a blow, where she is put
    if (frame == kPut) script::call("Game.HUDIdleScreenLeave");      // as the script of the ship does once she has left it
    if (leg == Leg::kKills) kills(frame, *samus);
    else if (leg == Leg::kLies) lies(frame, *samus);
    else if (leg == Leg::kTakes) takes(frame, *samus);
    else if (leg == Leg::kFires) fires(frame, *samus);
    else if (leg == Leg::kAeion) takes_aeion(frame, *samus);
}

}  // namespace

// The run asks this one each step what is pressed; here it looks instead.
msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput&) { at_step(frame); }

int main() {
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-drops-in-play-" + std::to_string(std::random_device()()));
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
    if (right != 24 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 24 && !wrong ? 0 : 1;
}
