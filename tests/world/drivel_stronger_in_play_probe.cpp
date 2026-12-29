// The game itself, without a window, with a stronger drivel of Area 6 (s065_area6b): it flies along its path, and as Samus is under that it flies over her and drops bombs of acid, a stride apart. Each leaves a cloud on the ground that hurts
// who stands in it. Once she is gone from under its path it lets go of her. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include <algorithm>
#include <map>
#include <set>

#include "used_in_play.h"

#include "game/world/ai_attack_component.h"
#include "game/world/drivel_stronger.h"
#include "game/world/scenario.h"
#include "game/world/tsumuri_trail.h"

namespace {

constexpr const char *kLevel = "s065_area6b", *kBomb = "drivelstrongacidbomb", *kCloud = "drivelaciddrool";
constexpr float kFloor = -7073, kLeast = 2800, kMost = 4255;   // under its path, whose ends are there
constexpr Vector3 kUnder{3700, -7050, 0}, kBeside{4360, -7050, 0};

CEntity* the_drivel() {
    for (CEntity* const one : game_entities().m_stepped.m_entities) {
        const Vector3 there = one->place.place();
        if (!one->is_going && drivel_stronger_of(one) && there.x > kLeast - 200 && there.x < kMost + 200 && there.y > -7000 && there.y < -6300) return one;
    }
    return nullptr;
}
std::vector<CEntity*> all_of(const char* kind) {
    std::vector<CEntity*> all;
    for (CEntity* const one : game_entities().m_stepped.m_entities)
        if (!one->is_going && one->actor_class && one->actor_class->name == StringId(kind)) all.push_back(one);
    return all;
}
CDrivelStrongerAIComponent& ai() { return *drivel_stronger_of(the_drivel()); }
bool attacks() { return static_cast<const CAIAttackComponent*>(the_drivel()->way(Way::kAIAttack))->m_attack == &ai().m_bomb; }
// She stands as far above the ground as her model says.
bool lies_on_ground(const CEntity& cloud) {
    const Vector3 there = cloud.place.place();
    const auto& model = *static_cast<const CModelUpdaterComponent*>(who().way(Way::kModelUpdater));
    return std::fabs(ground_under(who(), {there.x, there.y + 60, 0}).y - model.m_floor - there.y) < 1;
}
void full() { life().set_most(899), life().set_life(life().most(), false); }

bool level(uint32_t since) {
    if (!since) g_game->ask_for_scenario(String("c10_samus"), String(kLevel), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
    return since >= 60 && !g_game->m_scenario_is_loading && std::string(kLevel) == g_game->m_scenario.c_str();
}

bool beside(uint32_t since) {
    static float least = 1e9f, most = -1e9f;
    static bool drops = false;
    if (!since) put(kBeside);
    if (since < 30 || !the_drivel()) return false;
    if (since == 30) ai().m_bomb.m_was_at = 0;
    const float x = the_drivel()->place.place().x;
    least = std::min(least, x), most = std::max(most, x), drops |= attacks() || !all_of(kBomb).empty();
    if (since < 400) return false;
    std::printf("  it was from %.0f to %.0f, does %s\n", double(least), double(most), actions_of(*the_drivel()).c_str());
    return check(!drops && most - least > 300, "while Samus isn't under its path it flies along it, and drops nothing"), true;
}

bool under(uint32_t since) {
    static std::map<const CEntity*, uint32_t> began;
    static std::vector<float> apart;
    static float flown = 0, before = 0;
    static size_t bombs = 0, clouds = 0, most = 0;
    static uint32_t longest = 0, wrong_count = 0;
    static bool on_ground = true, anew = false, strides = true;   // the second: since the last bomb it let go of her, or all of its bombs and clouds were gone. Then the next comes at once, however near
    if (!since) put(kUnder);
    full();
    const float x = the_drivel()->place.place().x;
    if (since) flown += std::fabs(x - before);
    before = x, anew |= !attacks() || ai().m_drops_at_once;
    for (const char* const kind : {kBomb, kCloud})
        for (const CEntity* const one : all_of(kind)) {
            if (began.contains(one)) continue;
            began[one] = since;
            if (kind == kCloud) ++clouds, on_ground &= lies_on_ground(*one), save("cloud_" + std::to_string(clouds));
            else {
                if (bombs) apart.push_back(flown), strides &= anew || flown >= 245;
                ++bombs, flown = 0, anew = false, save("bomb_" + std::to_string(bombs));
            }
        }
    std::set<const CEntity*> there;
    for (const char* const kind : {kBomb, kCloud}) for (const CEntity* const one : all_of(kind)) there.insert(one);
    for (auto each = began.begin(); each != began.end();) {
        if (there.contains(each->first)) { ++each; continue; }
        longest = std::max(longest, since - each->second), each = began.erase(each);
    }
    most = std::max(most, there.size()), wrong_count += uint32_t(ai().m_drools) != there.size();
    if (since < 600) return false;
    std::printf("  %zu bombs and %zu clouds, %zu of both at a time at most, which its count missed in %u steps; the longest was there for %u; it flew", bombs, clouds, most, wrong_count, longest);
    for (const float each : apart) std::printf(" %.0f", double(each));
    std::puts(" from one to the next");
    check(attacks() && bombs >= 5 && strides, "as she is under it, it drops bomb after bomb, none sooner than 250 after the one before while anything of that is left");
    return check(clouds >= 4 && on_ground && !wrong_count, "each that meets the ground leaves a cloud there, and its count has all of both"), true;
}

template <int kWhich> bool hurts(uint32_t since) {
    static float before = 0, lost = 0;
    static int32_t drools = 0;
    static uint32_t at_step = 0;
    constexpr uint32_t kStands = 90;                 // until then the bomb before may throw her off that ground, and for a moment nothing else hurts her: she waits beside the path
    if (since < kStands) return put(kBeside), full(), false;
    if (since == kStands) put(kUnder);
    if (!at_step) full();
    const auto all = all_of(kWhich ? kCloud : kBomb);
    // One that falls on her leaves no cloud: until there is one she keeps out of the way of each, and under the path.
    if (const auto bombs = all_of(kBomb); kWhich && !at_step && !bombs.empty())
        if (const float x = bombs[0]->place.place().x; std::fabs(x - who().place.place().x) < 150) put({x < 3900 ? x + 250 : x - 250, kUnder.y, 0});
    // A bomb beside the ground that she stands on, whose edge is near, falls past it.
    const auto is_over_floor = [](const CEntity& one) { return ground_under(who(), {one.place.place().x, kUnder.y, 0}).y > kFloor - 100; };
    if (!at_step && !all.empty() && (kWhich || (all[0]->place.place().y < kFloor + 320 && is_over_floor(*all[0])))) {
        at_step = since, full(), before = life().m_life, drools = ai().m_drools;
        const Vector3 there = all[0]->place.place();
        put({there.x, kWhich ? there.y + 60 : kFloor + 20, 0});
    }
    if (!at_step) return false;
    lost = std::max(lost, before - life().m_life);
    if (lost == 0 && since < at_step + 60) return false;
    save(kWhich ? "hurt_by_cloud" : "hurt_by_bomb");
    std::printf("  it takes %.0f after %u steps; counted are %d, before %d\n", double(lost), since - at_step, ai().m_drools, drools);
    return check(lost > 0, kWhich ? "a cloud hurts her" : "a bomb that falls on her hurts her"), true;
}

bool lets_go(uint32_t since) {
    constexpr uint32_t kGoes = 100;                  // until then she is under it, and what hurt her has thrown her no farther
    static uint32_t until = 0;
    static bool attacked = false;
    full();
    if (!since) put(kUnder);
    if (since == kGoes) attacked = attacks(), put(kBeside);
    if (since > kGoes && (attacks() || !all_of(kBomb).empty())) until = since - kGoes;
    if (since < kGoes + 200) return false;
    std::printf("  it attacked for %u steps more, does %s\n", until, actions_of(*the_drivel()).c_str());
    return check(attacked && until < 60, "as she goes from under its path it lets go of her"), true;
}

bool dies(uint32_t since) {
    static EntityHandle its;
    static uint32_t died = 0;
    static float least = 1e9f;
    if (!since) its = EntityHandle(the_drivel());
    if (died && !its.get()) return check(since > died + 3, "missiles kill it, and it is gone when its last action is over"), true;
    if (died || since % 10) return false;
    Hit one{};
    one.m_by = &who(), one.m_kinds = kMissile, one.m_damage = 100;
    CLifeComponent& of = *life_of(*its.get());
    of.hit(one), least = std::min(least, of.life());
    if (of.is_dead()) died = since, save("dies"), std::printf("  dead after %u steps\n", since);
    return false;
}

const std::vector<Part> kParts = {{"the level", 900, level}, {"beside it", 500, beside}, {"under it", 700, under}, {"a bomb on her", 900, hurts<0>}, {"in a cloud", 900, hurts<1>}, {"beside it again", 400, lets_go}, {"its death", 600, dies}};
const std::vector<Part>& parts() { return kParts; }
void each_step() {                                   // nobody else is to come between them
    for (CEntity* const one : game_entities().m_stepped.m_entities)
        if (!one->is_going && one->actor_class && one->actor_class->name == StringId("ramulkenstronger")) game_entities().delete_later(*one);
}

}  // namespace

int main() { return play("drivel-stronger-in-play", 5000, 8); }
