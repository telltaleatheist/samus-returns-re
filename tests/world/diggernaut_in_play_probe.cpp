// The game itself, without a window, with the Diggernaut of Area 7. Samus shoots its door open and walks in, and the scene in which it comes plays to its end. Only missiles, the Plasma Beam and beams with the weapon boost
// count, and not at its drills. Once its head's life is used up it goes down and lies stunned, with the drills of its arms on the floor; she is too slow, and it gets up again. The next time she rolls into a drill and lays bombs: it
// loses that arm, and the next stage begins. Then it loses the other one, and in the last stage it is only stunned. It doesn't attack yet. The argument is what the random numbers begin with, moves when she comes, and says which
// arm goes first.
#include "by_keys.h"

#include <cstring>

#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/cutscene.h"
#include "game/world/diggernaut_ai.h"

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

// Its head's life is used up, and it lies on the floor.
bool goes_down(const Machine& it, uint32_t since, const char* down, const char* picture) {
    static bool seen = false;
    keeps_her_well();
    if (since == 0) {
        press(kNone), seen = false;
        stands_at(her(), it.at().x + 700, kGround);
        hits(it, kMissile, "head", 1e5f);
    }
    seen |= begins(plays(*it.own), down);
    if (since == 45) save(std::string(picture) + "_falls");
    if (!it.ai->is_stunned() || !takes_bombs(it)) return false;
    save(picture);
    std::printf("  stunned: %u steps until its drills are open, %s\n", since, plays(*it.own));
    check(seen, std::string("it goes down with ") + down);
    return true;
}

bool loses_arm(uint32_t since, bool left) {
    static Machine it;
    static bool seen = false;
    if (since == 0) it = machine(), seen = false;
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
    if (since < gone + 200) return false;
    save(left ? "diggernaut_lost_left" : "diggernaut_lost_right");
    check(begins(plays(*it.own), "relax") && it.life->life() == it.life->most(), "then it stands again, and has lost none of its own life");
    return true;
}

const Part kParts[] = {
    {"to its door", 900, [](uint32_t since) {
        if (since == 0) crt::seed_random(first_number);
        if (since < 60 + 17 * first_number) return press(kNone), false;
        since -= 60 + 17 * first_number;
        const bool open = its_door_is(Door::kOpen);
        press(since < 4 ? std::vector{kLeft} : open ? std::vector{kLeft} : since % 130 > 20 && since % 130 < 115 ? std::vector{kFires} : kNone);
        if (!g_cutscenes.plays()) return false;
        press(kNone);
        check(true, "she comes through the door, and the scene begins");
        return true;
    }},
    {"it comes", 1500, [](uint32_t since) {
        static uint32_t there = 0;
        if (since % 60 == 0) save("diggernaut_comes_" + std::to_string(since));
        if (!there && machine() && machine().own->on) there = since;
        if (g_cutscenes.plays()) return false;
        const Machine it = machine();
        check(since > 600 && it, "the scene plays to its end, and the machine is there");
        std::printf("  the scene: %u steps, the machine from %u on; she at %.0f %.0f, it at %.0f %.0f\n", since, there, double(here().x), double(here().y), double(it.at().x), double(it.at().y));
        return true;
    }},
    {"the fight begins", 120, [](uint32_t) {
        const Machine it = machine();
        if (!it.ai->m_fights || !fight_camera()) return false;
        check(its_door_is(Door::kClosed) && fight_camera()->boss() == it.own, "the fight is on: the door behind her is shut, and the camera is the fight's");
        const CEntity* const item = thing("LE_PowerUp_Powerbomb");
        check(it.ai->own()->m_presets == 3 && it.ai->m_preset == 0 && !it.ai->is_stunned() && (!item || !item->on), "it is in the first of three stages, and the Power Bomb behind it is hidden");
        return true;
    }},
    {"what counts", 60, [](uint32_t since) {
        const Machine it = machine();
        keeps_her_well();
        if (since == 0) {
            hits(it, kMissile, "head", 0);
            check(it.ai->m_head_life == it.ai->settings().head_life(0), "its head begins with the life of the first stage");
            const Took missile = hits(it, kMissile, "head"), super = hits(it, game::kSuperMissile, "head"), plasma = hits(it, kPlasmaBeam, "head"), charged = hits(it, kPlasmaBeam | kChargeBeam, "head"),
                       boosted = hits(it, kPlasmaBeam | kWeaponBoost, "head");
            std::printf("  a missile takes %.1f, a Super Missile %.1f, a Plasma Beam %.1f, charged %.1f, boosted %.1f\n", double(missile.head), double(super.head), double(plasma.head), double(charged.head), double(boosted.head));
            check(missile.head > 0 && super.head > 0 && plasma.head > 0 && charged.head > 0 && boosted.head > 0 && missile.result == HitResult::kHurt, "missiles and the Plasma Beam wear its head, each by its own factor");
            check(missile.life + super.life + plasma.life == 0, "and take none of the machine's own life");
            const Took power = hits(it, kPowerBeam, "head"), ice = hits(it, kIceBeam, "head"), wave = hits(it, kWaveBeam, "head"), screw = hits(it, kSpinAttack, "head"), bomb = hits(it, kBomb, "head");
            check(power.head + ice.head + wave.head + screw.head + bomb.head == 0 && ice.result == HitResult::kCannotBeHurt, "other beams, the Screw Attack and a bomb do nothing");
            const Took left = hits(it, kMissile, "drillleft"), right = hits(it, kMissile, "drillright");
            check(left.head + right.head == 0 && left.result == HitResult::kCannotBeHurt, "nor does a missile at its drills");
            save("diggernaut_whole");
        }
        return since == 30;
    }},
    {"she shoots", 1500, [](uint32_t since) {
        // Its head can be touched only while its laser turns, which isn't ported: that attack's action is started here.
        constexpr uint32_t kEach = 80, kShots = 18, kStands = 3;
        const Machine it = machine();
        keeps_her_well();
        static float before = 0;
        static uint32_t in_vain = 0, in = 0, weak = 0, beams = 0;
        const uint32_t step = since % kEach, shot = since / kEach;
        const bool open = shot >= kStands, beam = shot >= 9;
        if (step == 0) it.ai->m_head_life = before = 2000;
        if (since == 12 * kEach) script::call("Game.OnPrimaryGunsPropertiesChanged");   // as an item's script does: until now it was the Power Beam
        if (open && !begins(plays(*it.own), "attackrotatinglaserstage1")) start_action(*it.own, "attackrotatinglaserstage1");
        if (step < 43) stands_at(her(), it.at().x + 380 + 20 * float(shot % 6) + 7 * float(first_number), kGround);
        std::vector<SDL_Scancode> keys{kFreely, kLeft, kUp};
        if (!beam) keys.push_back(kMissiles);
        if (step == 41) keys.push_back(kFires);
        press(step < 3 ? kNone : keys);
        const bool hurt = it.ai->m_head_life < before;
        static bool shown = false;
        if (hurt && !std::exchange(shown, true)) save("diggernaut_hit"), std::printf("  she at %.0f %.0f: %.0f less\n", double(here().x), double(here().y), double(before - it.ai->m_head_life));
        if (step == kEach - 1) (!open ? in_vain : shot >= 12 ? beams : beam ? weak : in) += hurt;
        if (since < kEach * kShots - 1) return false;
        press(kNone);
        std::printf("  %u of 3 missiles while it stands, %u of 6 while its laser turns, %u of 3 shots of the Power Beam, %u of 6 of the Plasma Beam\n", in_vain, in, weak, beams);
        check(in_vain == 0 && in > 2, "a missile that she fires wears its head while its laser turns, and flies through it before that");
        check(weak == 0 && beams > 2, "and so does a shot of her Plasma Beam, but none of the Power Beam");
        start_action(*it.own, "relax");
        return true;
    }},
    {"it is stunned", 600, [](uint32_t since) { return goes_down(machine(), since, "stunstage1init", "diggernaut_stunned"); }},
    {"she is too slow", 1200, [](uint32_t since) {
        const Machine it = machine();
        static bool seen = false;
        static float lay = 0;
        keeps_her_well();
        if (since == 5) {
            const Took missile = hits(it, kMissile, "head");
            check(missile.head == 0 && missile.result == HitResult::kCannotBeHurt, "stunned, nothing hurts its head");
        }
        if (it.ai->is_stunned()) return lay = it.ai->m_stunned_for, false;
        seen |= begins(plays(*it.own), "stunend");
        if (!begins(plays(*it.own), "relax")) return false;
        std::printf("  it lay for %.1f seconds\n", double(lay));
        check(seen && it.ai->m_preset == 0 && !it.ai->m_lost_left && !it.ai->m_lost_right, "it gets up again, with both arms and still in the first stage");
        check(it.ai->m_head_life == it.ai->settings().head_life_again(0) && it.ai->m_head_life < it.ai->settings().head_life(0), "and its head has less life than at first");
        return true;
    }},
    {"it is stunned again", 600, [](uint32_t since) { return goes_down(machine(), since, "stunstage1init", "diggernaut_stunned_again"); }},
    {"an arm", 900, [](uint32_t since) { return loses_arm(since, first_left()); }},
    {"in the second stage", 600, [](uint32_t since) { return goes_down(machine(), since, first_left() ? "stunstage2initright" : "stunstage2initleft", "diggernaut_stunned_2"); }},
    {"the other arm", 900, [](uint32_t since) { return loses_arm(since, !first_left()); }},
    {"in the last stage", 1500, [](uint32_t since) {
        const Machine it = machine();
        static bool down = false, up = false;
        keeps_her_well();
        if (since == 0) stands_at(her(), it.at().x + 700, kGround), hits(it, kMissile, "head", 1e5f);
        if (it.ai->is_stunned() && since == 150) down = begins(plays(*it.own), "finalstun"), save("diggernaut_stunned_3");
        if (since < 150 || it.ai->is_stunned()) return false;
        up |= begins(plays(*it.own), "finalstunend");
        if (!begins(plays(*it.own), "relax")) return false;
        check(down && up && it.ai->m_last_stuns == 1 && it.ai->m_preset == 2 && !it.life->is_dead(), "without arms it is stunned too, and gets up again");
        check(it.ai->m_fights && fight_camera(), "and the fight goes on");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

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
    if (static bool has_all = false; game_entities().m_player.get() && !std::exchange(has_all, true))   // at once: without the suits the heat kills her
    for (const auto& [item, how_many] : std::initializer_list<std::pair<const char*, float>>{{"ITEM_WEAPON_MISSILE_MAX", 200.0f}, {"ITEM_WEAPON_MISSILE_CURRENT", 200.0f}, {"ITEM_WEAPON_CHARGE_BEAM", 1.0f},
                                                                                                {"ITEM_WEAPON_PLASMA_BEAM", 1.0f}, {"ITEM_VARIA_SUIT", 1.0f}, {"ITEM_GRAVITY_SUIT", 1.0f}, {"ITEM_MORPH_BALL", 1.0f}, {"ITEM_WEAPON_BOMB", 1.0f}})
            script::call("Game.SetItemAmount", {"Samus", item, how_many});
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
    return play(9500, 26);
}
