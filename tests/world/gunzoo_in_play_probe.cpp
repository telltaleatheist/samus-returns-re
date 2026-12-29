// The game itself, without a window, with a gunzoo of Area 6 (s067_area6c): it flies along its rail from end to end while Samus isn't near; once she is, it opens, sweeps the way to her end of the rail with its laser, which hurts her,
// cools and closes. As she comes to its other side meanwhile, it stops, turns and fires that way. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include <algorithm>
#include <set>
#include <string>

#include "used_in_play.h"

#include "game/graphics/held_effect.h"
#include "game/world/ai_attack_component.h"
#include "game/world/enemy_life.h"
#include "game/world/fx_component.h"
#include "game/world/gunzoo.h"
#include "game/world/projectile_movement.h"
#include "game/world/scenario.h"

namespace {

using State = CGunzooLaserAttack::State;
constexpr const char* kLevel = "s067_area6c";
constexpr float kLeft = -3225, kRight = -2075, kRail = 1930;   // the rail's ends and how high it is
constexpr Vector3 kOutside[]{{-1950, 1930, 0}, {-3400, 1930, 0}},   // beside the place where she is near enough, right and left
                  kUnder{-2648, 1340, 0}, kOver{-2648, 2150, 0};

CEntity* the_gunzoo() {
    for (CEntity* const one : game_entities().m_stepped.m_entities) {
        const Vector3 there = one->place.place();
        if (!one->is_going && dynamic_cast<const CGunzooAIComponent*>(one->way(Way::kAI)) && std::fabs(there.y - kRail) < 20 && there.x > kLeft - 200 && there.x < kRight + 200) return one;
    }
    return nullptr;
}
CGunzooAIComponent& ai() { return *dynamic_cast<CGunzooAIComponent*>(the_gunzoo()->way(Way::kAI)); }
GunzooSide side() { return dynamic_cast<const CGunzooMovement*>(the_gunzoo()->way(Way::kMovement))->m_side; }
bool attacks() { return static_cast<const CAIAttackComponent*>(the_gunzoo()->way(Way::kAIAttack))->m_attack == &ai().m_laser; }
bool is_lit(const char* effect) {
    HeldEffect* const its = static_cast<CFXComponent*>(the_gunzoo()->way(Way::kFX))->effect(StringId(effect));
    return its && its->m_object.m_on;
}
float muzzle_goes_up() {
    Matrix joint;
    return the_gunzoo()->way(Way::kModelUpdater)->drawn_model()->joint_place(StringId("DC_Shot"), joint) ? -joint.rows[1][2] : 0;
}
void full() { life().set_most(899), life().set_life(life().most(), false); }
void hold(const Vector3& there) { who().put_at(there); }

bool level(uint32_t since) {
    if (!since) g_game->ask_for_scenario(String("c10_samus"), String(kLevel), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
    return since >= 60 && !g_game->m_scenario_is_loading && std::string(kLevel) == g_game->m_scenario.c_str();
}

bool outside(uint32_t since) {
    static float least = 1e9f, most = -1e9f, before = 0, way = 0;
    static int turns = 0;
    static bool ever = false, level = true;
    hold(kOutside[since > 200]), full();             // it stands still while it is out of view
    if (since < 30 || !the_gunzoo()) return false;
    const Vector3 there = the_gunzoo()->place.place();
    if (since > 30 && there.x != before) {
        const float now = there.x < before ? -1.0f : 1.0f;
        turns += way != 0 && now != way, way = now;
    }
    before = there.x;
    least = std::min(least, there.x), most = std::max(most, there.x), ever |= attacks() || is_lit("laser"), level &= std::fabs(there.y - kRail) < 1;
    if (since % 100 == 0) save("outside" + std::to_string(since));
    if (since < 500) return false;
    std::printf("  it was from %.0f to %.0f, turned %d times, does %s\n", double(least), double(most), turns, actions_of(*the_gunzoo()).c_str());
    return check(!ever && level && turns > 0 && most - least > 300 && least >= kLeft - 1 && most <= kRight + 1, "while Samus isn't near it flies along its rail and back, and doesn't fire"), true;
}

bool under(uint32_t since) {
    static std::string states;
    static float lost = 0, before = 0;
    static std::set<std::string> does;
    static int fired = 0, wrong_way = 0, unlit = 0;
    static State last = State::kTurns;
    if (!since) put(kUnder), full(), before = life().m_life;
    if (life().m_life < before) lost = std::max(lost, before - life().m_life), save("hurt");
    full(), before = life().m_life;
    if (since < 5 || !attacks()) return since > 600;
    const CGunzooLaserAttack& laser = ai().m_laser;
    if (laser.m_state != last) last = laser.m_state, states += std::to_string(int(last)), save("state_" + states);
    does.insert(actions_of(*the_gunzoo()));
    if (laser.m_state == State::kFires) ++fired, wrong_way += side() != GunzooSide::kDown || muzzle_goes_up() > -0.9f || !is_lit("laser"), unlit += !is_lit("laserrailup");
    if (states != "0134" && since < 600) return false;
    std::printf("  its states were %s; it fired for %d steps, %d of them not down, %d with a dark rail; it took %.0f; it does", states.c_str(), fired, wrong_way, unlit, double(lost));
    for (const std::string& each : does) std::printf(" '%s'", each.c_str());
    std::puts("");
    check(states == "0134" && does.contains("attackopen") && does.contains("attackshooting") && does.contains("attackcooldown"), "as she is under it, it opens, fires, cools and closes");
    check(fired > 20 && !wrong_way && !unlit, "it fires down to her, and its rail is lit");
    return check(lost > 0, "its laser hurts her"), true;
}

bool over(uint32_t since) {
    static uint32_t since_over = 0, turned = 0;
    static bool stood = true;
    static float where = 0;
    full();
    if (!since) put(kUnder);
    if (!since_over && since > 5 && attacks() && ai().m_laser.m_state == State::kFires && side() == GunzooSide::kDown && !ai().m_laser.m_is_there) since_over = since;
    if (!since_over) return false;
    hold(kOver);
    const CGunzooLaserAttack& laser = ai().m_laser;
    const float x = the_gunzoo()->place.place().x;
    if (laser.m_state == State::kTurns) stood &= !turned || std::fabs(x - where) < 1 , turned = turned ? turned : since, where = x;
    if (since == since_over + 24) save("turns");
    if (!(turned && laser.m_state == State::kFires && muzzle_goes_up() > 0.9f && is_lit("laser")) && since < since_over + 200) return false;
    save("fires_up");
    std::printf("  she was over it, and it turned %u steps after, and fired up after %u\n", turned ? turned - since_over : 0, since - since_over);
    return check(turned && stood && side() == GunzooSide::kUp && muzzle_goes_up() > 0.9f && since < since_over + 200, "as she comes over it, it stops, turns and fires up to her"), true;
}

bool dies(uint32_t since) {
    static EntityHandle its;
    static uint32_t died = 0;
    if (!since) its = EntityHandle(the_gunzoo());
    if (died && !its.get()) return check(since > died + 3, "missiles kill it, and it is gone when its last action is over"), true;
    if (died || since % 10) return false;
    full();
    Hit one{};
    one.m_by = &who(), one.m_kinds = kMissile, one.m_damage = 100;
    CLifeComponent& of = *life_of(*its.get());
    of.hit(one);
    if (of.is_dead()) died = since, save("dies"), std::printf("  dead after %u steps\n", since);
    return false;
}

const std::vector<Part> kParts = {{"the level", 900, level}, {"outside", 800, outside}, {"under it", 700, under}, {"over it", 600, over}, {"its death", 600, dies}};
const std::vector<Part>& parts() { return kParts; }
void each_step() {                                   // nobody else is to come between them
    for (CEntity* const one : game_entities().m_stepped.m_entities)
        if (!one->is_going && one->way(Way::kAI) && one->way(Way::kEnemyMovement) && !dynamic_cast<const CGunzooAIComponent*>(one->way(Way::kAI))) game_entities().delete_later(*one);
}

}  // namespace

int main() { return play("gunzoo-in-play", 5000, 7); }
