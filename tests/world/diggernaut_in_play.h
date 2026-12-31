// The Diggernaut of Area 7 in the game itself, without a window, and what the tests of it have in common: Samus shoots its door open and walks in, and the scene in which it comes plays to its end. Its head's life is used up,
// it goes down, and she takes an arm of it with her bombs. A test's argument is what the random numbers begin with, moves when she comes, and says which arm goes first.
#pragma once
#include "by_keys.h"

#include <cstring>

#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/cutscene.h"
#include "game/world/diggernaut_ai.h"
#include "game/world/fx_component.h"
#include "game/world/samus_model.h"

namespace {

using Door = CDoorLifeComponent::State;
constexpr float kGround = -7600;

uint32_t first_number = 0;

struct Machine {
    CEntity* own = nullptr;
    CManicMinerBotAIComponent* ai = nullptr;
    CLifeComponent* life = nullptr;
    explicit operator bool() const { return ai && life; }
    Vector3 at() const { return own->place.place(); }
    CCollisionComponent& colliders() const { return dynamic_cast<CCollisionComponent&>(*own->way(Way::kCollision)); }
};

Machine machine() {
    for (const CSpawnGroupComponent* const group : groups())
        for (const CSpawnPointComponent* const each : group->m_points)
            if (CEntity* const one = each->m_last.get())
                if (auto* const ai = dynamic_cast<CManicMinerBotAIComponent*>(one->way(Way::kAI))) return {one, ai, life_of(*one)};
    return {};
}

bool its_door_is(Door state) {
    const CEntity* const door = thing("DoorManicMinerBot");
    const auto* const life = door ? dynamic_cast<const CDoorLifeComponent*>(door->way(Way::kLife)) : nullptr;
    return life && life->state() == state;
}

const char* plays(const CEntity& one) {
    const Action* const action = animation_of(one)->action_in("FullBody");
    return action ? action->name.c_str() : "";
}
bool begins(const char* one, const char* with) { return std::strncmp(one, with, std::strlen(with)) == 0; }

// What a hit of 100 takes from its head, and from its life.
struct Took {
    float head = 0, life = 0;
    HitResult result{};
};
Took hits(const Machine& it, uint32_t kinds, const char* part, float damage = 100) {
    Hit hit;
    hit.m_damage = damage, hit.m_kinds = kinds, hit.m_by = &her();
    hit.m_touched = it.colliders().find_kind(StringId(part));
    if (!hit.m_touched) check(false, std::string("it has a ") + part);
    const float head = it.ai->m_head_life, life = it.life->life();
    const HitResult result = it.life->hit(hit);
    return {head - it.ai->m_head_life, life - it.life->life(), result};
}

Collider& drill(const Machine& it, bool left) {
    for (Collider* const each : it.colliders().all_of_kind(StringId("drillstundownin")))
        if (each->m_name == StringId(left ? "drillleftstundownin" : "drillrightstundownin")) return each->find_bounds(), *each;
    std::printf("no such drill\n"), std::exit(1);
}

bool takes_bombs(const Machine& it) { return it.ai->is_stunned() && action_has(*it.own, "Manic Miner Bot Allow Bomb Damage"); }
bool first_left() { return first_number != 2; }
void keeps_her_well() { life_of(her())->m_most = 999, life_of(her())->set_life(999, false); }
const std::vector<SDL_Scancode> kNone;

// She rolls up on the floor in that drill, and lays bombs there.
void bombs_in(const Machine& it, bool left, uint32_t since) {
    keeps_her_well();
    if (!is_ball()) return press(since % 16 < 8 ? std::vector{kDown} : kNone);
    const Bounds2 box = drill(it, left).m_bounds;
    if (since % 12 == 0) stands_at(her(), (box.least.x + box.most.x) / 2, kGround);
    press(since % 8 < 4 ? std::vector{kFires} : kNone);
}

// Its head can be touched only while one of its first two lasers turns.
bool laser_turns(const Machine& it) {
    const char* const now = plays(*it.own);
    return begins(now, "attackrotatinglaserstage") && !std::strstr(now, "init") && !std::strstr(now, "end");
}

// Its head's life is used up, and it lies on the floor. Unless it is kept from attacking, that is as soon as its laser turns.
[[maybe_unused]] bool goes_down(const Machine& it, uint32_t since, const char* down, const char* picture) {
    static bool seen = false;
    static uint32_t hit_at = 0;
    constexpr uint32_t kNotYet = ~0u;
    keeps_her_well();
    if (since == 0) press(kNone), seen = false, hit_at = kNotYet;
    if (hit_at == kNotYet) {
        if (!it.ai->m_no_attacks && !laser_turns(it)) return false;
        hit_at = since;
        stands_at(her(), it.at().x + 700, kGround);
        hits(it, kMissile, "head", 1e5f);
    }
    seen |= begins(plays(*it.own), down);
    if (since == hit_at + 45) save(std::string(picture) + "_falls");
    if (!it.ai->is_stunned() || !takes_bombs(it)) return false;
    save(picture);
    std::printf("  stunned: %u steps until its drills are open, %s\n", since - hit_at, plays(*it.own));
    check(seen, std::string("it goes down with ") + down);
    return true;
}

[[maybe_unused]] bool loses_arm(uint32_t since, bool left) {
    static Machine it;
    static bool seen = false, stands = false, flashed = false;
    if (since == 0) it = machine(), seen = stands = flashed = false;
    if (it.ai->is_stunned()) return bombs_in(it, left, since), false;
    static uint32_t gone = 0;
    if (!seen) {
        seen = true, gone = since;
        press(kNone);
        const int32_t stage = left == first_left() ? 1 : 2;
        std::printf("  after %u steps: %s, stage %d, head %.0f\n", since, plays(*it.own), it.ai->m_preset, double(it.ai->m_head_life));
        check((left ? it.ai->m_lost_left : it.ai->m_lost_right) && (it.ai->m_lost_left && it.ai->m_lost_right) == (stage == 2), std::string("a bomb of hers in the drill takes its ") + (left ? "left" : "right") + " arm, and only that");
        check(begins(plays(*it.own), left ? "stun2leftarm" : "stun2rightarm") && it.ai->m_preset == stage && it.ai->m_head_life == it.ai->settings().head_life(stage), "it shows that, and the next stage begins with a head that is whole");
    }
    keeps_her_well();
    if (since == gone + 20) save(left ? "diggernaut_loses_left" : "diggernaut_loses_right");
    stands |= begins(plays(*it.own), "relax");
    if (const auto* const effects = dynamic_cast<const CFXComponent*>(it.own->way(Way::kFX)); effects && effects->m_struck_left > 0 && !std::exchange(flashed, true)) save(left ? "diggernaut_flashes_left" : "diggernaut_flashes_right");
    if (since < gone + 200) return false;
    save(left ? "diggernaut_lost_left" : "diggernaut_lost_right");
    check(flashed && stands && it.life->life() == it.life->most(), "then it flashes and stands again, and has lost none of its own life");
    return true;
}

const Part kToItsDoor = {"to its door", 900, [](uint32_t since) {
    if (since == 0) crt::seed_random(first_number);
    if (since < 60 + 17 * first_number) return press(kNone), false;
    since -= 60 + 17 * first_number;
    const bool open = its_door_is(Door::kOpen);
    press(since < 4 ? std::vector{kLeft} : open ? std::vector{kLeft} : since % 130 > 20 && since % 130 < 115 ? std::vector{kFires} : kNone);
    if (!g_cutscenes.plays()) return false;
    press(kNone);
    check(true, "she comes through the door, and the scene begins");
    return true;
}};

// The level's script changes her body for a simpler one before the scene. Only the Gravity Suit's model has that one: in another she would have none.
bool has_simpler_body() {
    static const StringId kUsual("C01_Body_Ch"), kSimpler("C01_Combat_Ch");
    const HeldModel* const model = dynamic_cast<CSamusModelUpdaterComponent*>(her().way(Way::kModelUpdater))->m_held;
    ModelObject* const drawn = model && model->m_object.m_shown ? model->m_object.m_item->model() : nullptr;
    const ObjectMeshId* const usual = drawn ? drawn->find_id(kUsual.hash()) : nullptr;
    const ObjectMeshId* const simpler = drawn ? drawn->find_id(kSimpler.hash()) : nullptr;
    return usual && simpler && !usual->m_shown && simpler->m_shown;
}

const Part kItComes = {"it comes", 1500, [](uint32_t since) {
    static uint32_t there = 0;
    if (since % 60 == 0) save("diggernaut_comes_" + std::to_string(since));
    if (!there && machine() && machine().own->on) there = since;
    if (g_cutscenes.plays()) return false;
    const Machine it = machine();
    check(since > 600 && it, "the scene plays to its end, and the machine is there");
    check(has_simpler_body(), "she is seen in it, in the simpler body that the level's script gives her");
    std::printf("  the scene: %u steps, the machine from %u on; she at %.0f %.0f, it at %.0f %.0f\n", since, there, double(here().x), double(here().y), double(it.at().x), double(it.at().y));
    return true;
}};

extern const uint32_t kSteps;                       // the test's own, as its parts are
extern const int kChecks;

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        for (const char* const pool : {"entity_LE_HazarousPool_001_enabled", "entity_LE_HazarousPool_002_enabled"})   // both seals are open
            game.m_board.set(GameObject::blackboard_section_of(StringId("s070_area7")).hash(), StringId(pool), false);
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s070_area7"), String("ST_SG_ManicMiner"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame == kPut) g_renderer = &keeper;
    if (static bool has_all = false; game_entities().m_player.get() && !std::exchange(has_all, true)) {   // at once: without the suits the heat kills her
        for (const auto& [item, how_many] : std::initializer_list<std::pair<const char*, float>>{{"ITEM_WEAPON_MISSILE_MAX", 200.0f}, {"ITEM_WEAPON_MISSILE_CURRENT", 200.0f}, {"ITEM_WEAPON_CHARGE_BEAM", 1.0f},
                                                                                                {"ITEM_WEAPON_PLASMA_BEAM", 1.0f}, {"ITEM_VARIA_SUIT", 1.0f}, {"ITEM_GRAVITY_SUIT", 1.0f}, {"ITEM_MORPH_BALL", 1.0f}, {"ITEM_WEAPON_BOMB", 1.0f}})
            script::call("Game.SetItemAmount", {"Samus", item, how_many});
        dynamic_cast<CSamusModelUpdaterComponent*>(her().way(Way::kModelUpdater))->choose_model();   // an item alone doesn't change what she wears
    }
    static size_t now = 0;
    static uint32_t began = kPut;
    keeper.told.clear();
    if (frame < kPut || !game_entities().m_player.get() || now == parts.size()) return;
    const Part& part = parts[now];
    const bool late = frame - began >= part.most;
    if (late) {
        check(false, std::string(part.name) + ": it takes too long");
        std::printf("  she at %.0f %.0f\n", double(here().x), double(here().y));
        if (!machine()) now = parts.size();          // the others need it
    }
    if (!late && !part.step(frame - began)) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    now = std::min(now + 1, parts.size()), began = frame + 1;
}

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    void(&alpha), void(&fight_is_on);                // of the first Metroid's
    return play(kSteps, kChecks);
}
